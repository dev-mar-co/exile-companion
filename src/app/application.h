#pragma once

#include "app/appcontext.h"
#include "services/trade/tradesite.h"

#include <QMenu>
#include <QQmlApplicationEngine>
#include <QQmlNetworkAccessManagerFactory>
#include <QQuickWindow>
#include <QSystemTrayIcon>
#include <QTranslator>

#include <memory>

namespace ec {

/// Puts the modules together and owns them. Needs a QApplication.
class Application : public QObject {
    Q_OBJECT
public:
    struct Paths {
        QString settingsFile;
        QString logFile;
        /// Empty if there is no data pack.
        QString dataPack;
        /// Where the lists of the trade site are kept.
        QString liveData;
        QString historyFile;
        /// Where the pictures of items are kept.
        QString imageCache;
        static Paths standard();
    };

    struct Servers {
        QUrl trade{QStringLiteral("https://www.pathofexile.com")};
        QUrl rates{QStringLiteral("https://poe.ninja")};
        QUrl images{QStringLiteral("https://web.poecdn.com")};
    };

    Application(const Paths &paths, const Servers &servers, QObject *parent = nullptr);
    ~Application() override;

    /// Loads the interface. False if it could not be loaded.
    [[nodiscard]] bool start(bool showMainWindow);
    void showMainWindow();

    [[nodiscard]] Settings &settings() { return m_settings; }
    [[nodiscard]] OverlayController &overlay() { return *m_overlay; }
    [[nodiscard]] PriceCheck &priceCheck() { return *m_priceCheck; }
    [[nodiscard]] ItemHistory &history() { return *m_history; }
    [[nodiscard]] QQuickWindow *mainWindow() const { return m_mainWindow; }
    [[nodiscard]] QQuickWindow *panelWindow() const { return m_panelWindow; }

private:
    void applyLanguage();
    void createTray();
    void updateTrayTexts();
    void updatePanelWidth();

    Settings m_settings;
    QTranslator m_translator;
    QString m_activeLanguage;
    SystemClipboard m_clipboard;
    std::unique_ptr<Platform> m_platform;
    std::unique_ptr<OverlayController> m_overlay;
    HttpClient m_http;
    TradeSite m_tradeSite;
    NinjaRates m_rates;
    std::unique_ptr<PriceCheck> m_priceCheck;
    HistoryStore m_historyStore;
    std::unique_ptr<ItemHistory> m_history;
    std::unique_ptr<AppContext> m_context;
    QMenu m_trayMenu;
    QAction *m_openAction = nullptr;
    QAction *m_quitAction = nullptr;
    QSystemTrayIcon m_tray;
    std::unique_ptr<QQmlNetworkAccessManagerFactory> m_imageAccess;
    // Last, so that the interface goes before what it uses.
    QQmlApplicationEngine m_engine;
    QQuickWindow *m_mainWindow = nullptr;
    QQuickWindow *m_panelWindow = nullptr;
};

} // namespace ec
