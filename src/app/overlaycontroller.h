#pragma once

#include "app/itemcapture.h"
#include "app/panelrules.h"
#include "services/config/settings.h"

#include <QtQml/qqmlregistration.h>

#include <optional>

namespace ec {

/// Runs a check from the shortcut to the panel over the game, and offers its
/// state to the interface.
class OverlayController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App")
    Q_PROPERTY(bool supported READ isSupported CONSTANT)
    Q_PROPERTY(QString backend READ backend CONSTANT)
    Q_PROPERTY(bool gameFound READ isGameFound NOTIFY gameChanged)
    Q_PROPERTY(bool gameActive READ isGameActive NOTIFY gameChanged)
    Q_PROPERTY(QSize gameSize READ gameSize NOTIFY gameChanged)
    Q_PROPERTY(QStringList hotkeyConflicts READ hotkeyConflicts NOTIFY hotkeyConflictsChanged)
    Q_PROPERTY(bool panelOpen READ isPanelOpen NOTIFY panelOpenChanged)
    Q_PROPERTY(bool engaged READ isEngaged NOTIFY engagedChanged)
    Q_PROPERTY(qreal maxPanelHeight READ maxPanelHeight NOTIFY maxPanelHeightChanged)
    Q_PROPERTY(QString itemText READ itemText NOTIFY itemChanged)
    Q_PROPERTY(QString lastResult READ lastResult NOTIFY itemChanged)

public:
    OverlayController(Platform &platform, Clipboard &clipboard, Settings &settings,
                      QObject *parent = nullptr);
    ~OverlayController() override;

    /// The window to place over the game. `contentWidth` is in logical pixels.
    void setPanel(QWindow *panel, int contentWidth);

    [[nodiscard]] bool isSupported() const { return m_platform.isSupported(); }
    [[nodiscard]] QString backend() const { return m_platform.name(); }
    [[nodiscard]] bool isGameFound() const { return m_platform.gameWindow().isAttached(); }
    [[nodiscard]] bool isGameActive() const { return m_platform.gameWindow().isActive(); }
    [[nodiscard]] QSize gameSize() const { return m_platform.gameWindow().geometry().size(); }
    [[nodiscard]] QStringList hotkeyConflicts() const { return m_conflicts; }
    [[nodiscard]] bool isPanelOpen() const { return m_rules.has_value(); }
    [[nodiscard]] bool isEngaged() const { return m_engaged; }
    /// Height of the game in logical pixels. Taller content has to scroll.
    [[nodiscard]] qreal maxPanelHeight() const { return m_maxPanelHeight; }
    [[nodiscard]] QString itemText() const { return m_itemText; }
    /// `none`, `captured` or `noItem`.
    [[nodiscard]] QString lastResult() const { return m_lastResult; }

    Q_INVOKABLE void close();
    /// From now on, only Escape or a click elsewhere closes the panel.
    Q_INVOKABLE void keepOpen();
    /// The height the panel wants, in logical pixels. The window is kept exactly
    /// this tall: any empty part of it would catch clicks meant for the game.
    Q_INVOKABLE void setContentHeight(qreal height);

Q_SIGNALS:
    void gameChanged();
    void hotkeyConflictsChanged();
    void panelOpenChanged();
    void engagedChanged();
    void maxPanelHeightChanged();
    void itemChanged();
    /// The panel is about to open for this text.
    void checkStarted(const QString &text);

private:
    void applySettings();
    void onHotkey(const QString &id, const KeyCombo &combo);
    void onCaptured(const QString &text);
    void onGameActiveChanged(bool active);
    void trackPointer();
    void placePanel();
    void closeIfAbandoned();
    void setEngaged(bool engaged);
    [[nodiscard]] QRect panelRect() const;

    Platform &m_platform;
    Settings &m_settings;
    ItemCapture m_capture;
    QWindow *m_panel = nullptr;
    int m_contentWidth = 0;
    qreal m_contentHeight = 0;

    struct Request {
        bool pinned = false;
        QPoint cursor;
        KeyCombo combo;
    };
    Request m_request;
    std::optional<PanelRules> m_rules;
    QTimer m_pointerTimer;
    /// The space available to the panel, in physical pixels.
    QRect m_area;
    bool m_engaged = false;
    /// Engaged, but waiting for held keys before taking the keyboard.
    bool m_focusPending = false;
    /// Waiting for held keys before giving the keyboard back.
    bool m_closing = false;
    qreal m_maxPanelHeight = 0;
    QStringList m_conflicts;
    QString m_itemText;
    QString m_lastResult = QStringLiteral("none");
};

} // namespace ec
