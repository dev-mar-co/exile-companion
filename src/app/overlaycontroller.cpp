#include "app/overlaycontroller.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QScreen>

#include <algorithm>
#include <utility>

Q_LOGGING_CATEGORY(lcOverlay, "ec.overlay")

namespace ec {
namespace {

const QString quickId = QStringLiteral("quickCheck");
const QString pinnedId = QStringLiteral("pinnedCheck");
constexpr qreal closeDistance = 40; // Logical pixels.

/// The screen showing a physical position. Qt keeps the origin of each screen
/// in physical pixels and scales only its size.
QScreen *screenAt(QPoint physical)
{
    for (QScreen *screen : QGuiApplication::screens()) {
        const QSizeF size = QSizeF(screen->size()) * screen->devicePixelRatio();
        if (QRectF(screen->geometry().topLeft(), size).contains(physical))
            return screen;
    }
    return QGuiApplication::primaryScreen();
}

} // namespace

OverlayController::OverlayController(Platform &platform, Clipboard &clipboard, Settings &settings,
                                     QObject *parent)
    : QObject(parent), m_platform(platform), m_settings(settings), m_capture(clipboard)
{
    GameWindowTracker &game = m_platform.gameWindow();
    connect(&game, &GameWindowTracker::attachedChanged, this, &OverlayController::gameChanged);
    connect(&game, &GameWindowTracker::activeChanged, this, &OverlayController::onGameActiveChanged);
    connect(&game, &GameWindowTracker::geometryChanged, this, [this] {
        if (isPanelOpen())
            close(); // Its place beside the item is no longer right.
        Q_EMIT gameChanged();
    });

    GlobalHotkeys &hotkeys = m_platform.hotkeys();
    connect(&hotkeys, &GlobalHotkeys::triggered, this, &OverlayController::onHotkey);
    connect(&hotkeys, &GlobalHotkeys::conflictsChanged, this, [this](const QStringList &ids) {
        if (m_conflicts == ids)
            return;
        m_conflicts = ids;
        Q_EMIT hotkeyConflictsChanged();
    });

    connect(&m_capture, &ItemCapture::captured, this, &OverlayController::onCaptured);
    connect(&m_capture, &ItemCapture::timedOut, this, [this] {
        m_lastResult = QStringLiteral("noItem");
        Q_EMIT itemChanged();
    });

    m_pointerTimer.setInterval(15);
    connect(&m_pointerTimer, &QTimer::timeout, this, &OverlayController::trackPointer);

    connect(&m_settings, &Settings::changed, this, &OverlayController::applySettings);
    applySettings();
}

OverlayController::~OverlayController() = default;

void OverlayController::setPanel(QWindow *panel, int contentWidth)
{
    m_contentWidth = contentWidth;
    if (m_panel == panel)
        return;
    m_panel = panel;
    m_platform.overlay().prepare(*panel);
    connect(panel, &QWindow::activeChanged, this, [this] {
        if (m_engaged && !m_panel->isActive())
            closeIfAbandoned();
    });
}

void OverlayController::applySettings()
{
    m_capture.setRestoreClipboard(m_settings.restoreClipboard());

    std::vector<GlobalHotkeys::Binding> bindings;
    if (const auto combo = KeyCombo::parse(m_settings.quickCheckHotkey()))
        bindings.push_back({quickId, *combo});
    if (const auto combo = KeyCombo::parse(m_settings.pinnedCheckHotkey()))
        bindings.push_back({pinnedId, *combo});
    m_platform.hotkeys().setBindings(std::move(bindings));
    m_platform.gameWindow().setWindowTitle(m_settings.gameWindowTitle());
}

void OverlayController::onGameActiveChanged(bool active)
{
    m_platform.hotkeys().setEnabled(active || m_engaged);
    if (!active && isPanelOpen()) {
        if (m_engaged)
            closeIfAbandoned();
        else
            close();
    }
    Q_EMIT gameChanged();
}

void OverlayController::closeIfAbandoned()
{
    // As the focus moves between the game and the panel, there is a moment when
    // neither has it. Only what remains after that counts.
    QTimer::singleShot(150, this, [this] {
        if (m_engaged && !m_panel->isActive() && !isGameActive())
            close();
    });
}

void OverlayController::onHotkey(const QString &id, const KeyCombo &combo)
{
    if (m_engaged) {
        // The panel has the keyboard, so the game could not answer the copy.
        close();
        return;
    }
    if (m_capture.isRunning())
        return;
    m_request = {id == pinnedId, m_platform.input().pointer().position, combo};
    m_capture.start([&] { m_platform.input().sendCopy(combo); });
}

void OverlayController::onCaptured(const QString &text)
{
    m_itemText = text;
    m_lastResult = QStringLiteral("captured");
    Q_EMIT itemChanged();
    if (!m_panel || !isGameActive())
        return;
    Q_EMIT checkStarted(text); // First, so that the panel opens with its contents.

    const QScreen *screen = screenAt(m_request.cursor);
    const qreal ratio = screen ? screen->devicePixelRatio() : 1.0;
    const QRect game = m_platform.gameWindow().geometry();
    m_area = panelArea(game, m_request.cursor, qRound(m_contentWidth * ratio));
    m_maxPanelHeight = m_area.height() / ratio;
    Q_EMIT maxPanelHeightChanged();
    m_rules = m_request.pinned
        ? PanelRules::pinned()
        : PanelRules::quick(m_request.cursor, m_request.combo, closeDistance * ratio);
    placePanel();
    m_panel->show();
    m_platform.overlay().raise(*m_panel);
    m_pointerTimer.start();
    Q_EMIT panelOpenChanged();
    if (m_request.pinned)
        setEngaged(true);
    qCInfo(lcOverlay) << "Panel opened," << (m_request.pinned ? "pinned" : "quick") << m_area;
}

void OverlayController::placePanel()
{
    const QRect rect = panelRect();
    QScreen *screen = screenAt(m_area.center());
    if (!screen)
        return;
    const QPoint origin = screen->geometry().topLeft();
    const qreal ratio = screen->devicePixelRatio();
    m_panel->setScreen(screen);
    m_panel->setGeometry(QRect(origin + (QPointF(rect.topLeft() - origin) / ratio).toPoint(),
                               (QSizeF(rect.size()) / ratio).toSize()));
}

void OverlayController::setContentHeight(qreal height)
{
    m_contentHeight = height;
    if (isPanelOpen())
        placePanel();
}

QRect OverlayController::panelRect() const
{
    const int height = qRound(m_contentHeight * m_panel->devicePixelRatio());
    return {m_area.topLeft(), QSize(m_area.width(), std::clamp(height, 1, m_area.height()))};
}

void OverlayController::trackPointer()
{
    if (!m_rules || !m_panel)
        return;
    if (m_closing) {
        close();
        return;
    }
    if (m_focusPending && !m_platform.input().anyKeyDown()) {
        m_focusPending = false;
        m_platform.overlay().focusPanel(*m_panel);
    }
    switch (m_rules->update(m_platform.input().pointer(), panelRect())) {
    case PanelRules::Action::None:
        break;
    case PanelRules::Action::Engage:
        setEngaged(true);
        break;
    case PanelRules::Action::Close:
        close();
        break;
    }
}

void OverlayController::keepOpen()
{
    if (!m_rules)
        return;
    m_rules = PanelRules::pinned();
    setEngaged(true);
}

void OverlayController::setEngaged(bool engaged)
{
    if (m_engaged == engaged)
        return;
    m_engaged = engaged;
    const bool hadFocus = !std::exchange(m_focusPending, engaged);
    if (!engaged && hadFocus && (isGameActive() || m_panel->isActive())) // Not if the user went elsewhere.
        m_platform.overlay().focusGame();
    Q_EMIT engagedChanged();
}

void OverlayController::close()
{
    if (!isPanelOpen())
        return;
    // trackPointer() tries again until the keys are up.
    m_closing = m_panel->isActive() && m_platform.input().anyKeyDown();
    if (m_closing)
        return;
    m_pointerTimer.stop();
    m_rules.reset();
    setEngaged(false);
    m_panel->hide();
    m_platform.hotkeys().setEnabled(isGameActive());
    Q_EMIT panelOpenChanged();
}

} // namespace ec
