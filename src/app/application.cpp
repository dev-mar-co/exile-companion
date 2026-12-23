#include "app/application.h"

#include "services/data/datalocation.h"
#include "services/net/imageaccess.h"

#include <QCoreApplication>
#include <QDir>
#include <QIcon>
#include <QLocale>
#include <QLoggingCategory>
#include <QStandardPaths>

Q_LOGGING_CATEGORY(lcApp, "ec.app")

namespace ec {

Application::Paths Application::Paths::standard()
{
    const auto dir = [](QStandardPaths::StandardLocation location) {
        return QDir(QStandardPaths::writableLocation(location));
    };
    return {
        .settingsFile = dir(QStandardPaths::AppConfigLocation).filePath(QStringLiteral("settings.json")),
        .logFile = dir(QStandardPaths::AppLocalDataLocation)
                       .filePath(QStringLiteral("logs/exile-companion.log")),
        .dataPack = datalocation::find(QCoreApplication::applicationDirPath(), QStringLiteral("en")),
        .liveData = dir(QStandardPaths::CacheLocation).filePath(QStringLiteral("trade")),
        .historyFile = dir(QStandardPaths::AppLocalDataLocation).filePath(QStringLiteral("history.json")),
        .imageCache = dir(QStandardPaths::CacheLocation).filePath(QStringLiteral("images")),
    };
}

namespace {

std::shared_ptr<const GameData> loadData(const QString &directory)
{
    if (directory.isEmpty()) {
        qCCritical(lcApp) << "No data pack found";
        return nullptr;
    }
    const auto data = GameData::load(directory);
    if (!data) {
        qCCritical(lcApp).noquote() << "Data pack not usable:" << data.error().code << data.error().detail;
        return nullptr;
    }
    return data.value();
}

QString userAgent() { return QStringLiteral("ExileCompanion/") + QCoreApplication::applicationVersion(); }

/// Everything the interface loads from the web goes through this.
class ImageAccessFactory : public QQmlNetworkAccessManagerFactory {
public:
    ImageAccessFactory(const QUrl &server, const QString &cache) : m_server(server), m_cache(cache) {}
    /// Called in the thread that loads the pictures.
    QNetworkAccessManager *create(QObject *parent) override
    {
        return new ImageAccess(m_server, userAgent(), m_cache, parent);
    }

private:
    const QUrl m_server;
    const QString m_cache;
};

} // namespace

Application::Application(const Paths &paths, const Servers &servers, QObject *parent)
    : QObject(parent)
    , m_settings(paths.settingsFile)
    , m_http(userAgent())
    , m_tradeSite(m_http, servers.trade)
    , m_rates(m_http, servers.rates)
    , m_historyStore(paths.historyFile)
    , m_imageAccess(std::make_unique<ImageAccessFactory>(servers.images, paths.imageCache))
{
    m_engine.setNetworkAccessManagerFactory(m_imageAccess.get());
    (void)m_settings.load(); // Problems are logged, and the defaults are usable.

    m_platform = createPlatform();
    qCInfo(lcApp).noquote() << "Platform backend:" << m_platform->name();
    m_overlay = std::make_unique<OverlayController>(*m_platform, m_clipboard, m_settings);
    m_priceCheck = std::make_unique<PriceCheck>(loadData(paths.dataPack), m_tradeSite, m_rates, m_settings,
                                                paths.liveData);
    connect(m_overlay.get(), &OverlayController::checkStarted, m_priceCheck.get(), &PriceCheck::check);
    connect(m_overlay.get(), &OverlayController::panelOpenChanged, m_priceCheck.get(), [this] {
        if (!m_overlay->isPanelOpen())
            m_priceCheck->abandon();
    });
    (void)m_historyStore.load();
    m_history = std::make_unique<ItemHistory>(m_historyStore, *m_priceCheck, m_settings);
    m_context = std::make_unique<AppContext>(m_settings, *m_overlay, *m_priceCheck, *m_history, paths.logFile);

    applyLanguage();
    connect(&m_settings, &Settings::changed, this, [this] {
        applyLanguage();
        updatePanelWidth();
    });
}

Application::~Application() = default;

bool Application::start(bool show)
{
    m_engine.loadFromModule("ExileCompanion", "MainWindow");
    m_engine.loadFromModule("ExileCompanion", "PanelWindow");
    const QList<QObject *> roots = m_engine.rootObjects();
    if (roots.size() != 2)
        return false;
    m_mainWindow = qobject_cast<QQuickWindow *>(roots.at(0));
    m_panelWindow = qobject_cast<QQuickWindow *>(roots.at(1));
    if (!m_mainWindow || !m_panelWindow)
        return false;
    updatePanelWidth();
    createTray();
    if (show || !m_tray.isVisible())
        showMainWindow();
    m_priceCheck->prepare();
    return true;
}

void Application::showMainWindow()
{
    if (!m_mainWindow)
        return;
    m_mainWindow->show();
    m_mainWindow->raise();
    m_mainWindow->requestActivate();
}

void Application::updatePanelWidth()
{
    if (m_panelWindow)
        m_overlay->setPanel(m_panelWindow, m_panelWindow->property("contentWidth").toInt());
}

void Application::applyLanguage()
{
    if (m_activeLanguage == m_settings.language())
        return;
    m_activeLanguage = m_settings.language();
    const QLocale locale =
        m_activeLanguage == QLatin1StringView("auto") ? QLocale::system() : QLocale(m_activeLanguage);

    QCoreApplication::removeTranslator(&m_translator);
    if (m_translator.load(locale, QStringLiteral("exile-companion"), QStringLiteral("_"),
                          QStringLiteral(":/i18n")))
        QCoreApplication::installTranslator(&m_translator);
    m_engine.setUiLanguage(locale.bcp47Name());
    m_engine.retranslate();
    updateTrayTexts();
}

void Application::createTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        // Without a tray icon there would be no way back to a hidden window.
        qCInfo(lcApp) << "No system tray: closing the window quits";
        connect(m_mainWindow, &QWindow::visibleChanged, this, [](bool visible) {
            if (!visible)
                QCoreApplication::quit();
        });
        return;
    }
    m_openAction = m_trayMenu.addAction(QString());
    connect(m_openAction, &QAction::triggered, this, &Application::showMainWindow);
    m_trayMenu.addSeparator();
    m_quitAction = m_trayMenu.addAction(QString());
    connect(m_quitAction, &QAction::triggered, qApp, &QCoreApplication::quit);
    connect(&m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            showMainWindow();
    });
    updateTrayTexts();
    m_tray.setIcon(QIcon(QStringLiteral(":/icons/exile-companion.svg")));
    m_tray.setContextMenu(&m_trayMenu);
    m_tray.show();
}

void Application::updateTrayTexts()
{
    if (!m_openAction)
        return;
    m_openAction->setText(tr("Open Exile Companion"));
    m_quitAction->setText(tr("Quit"));
    m_tray.setToolTip(QStringLiteral("Exile Companion"));
}

} // namespace ec
