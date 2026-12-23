#pragma once

#include "core/common/keycombo.h"
#include "core/common/result.h"

#include <QObject>
#include <QPoint>
#include <QRect>
#include <QStringList>
#include <QWindow>

#include <memory>
#include <vector>

namespace ec {

/// Follows the game window from the outside. Coordinates are physical pixels.
class GameWindowTracker : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual void setWindowTitle(const QString &title) = 0;
    /// The game window exists and has been focused at least once.
    [[nodiscard]] virtual bool isAttached() const = 0;
    /// The game is the active window.
    [[nodiscard]] virtual bool isActive() const = 0;
    [[nodiscard]] virtual QRect geometry() const = 0;

Q_SIGNALS:
    void attachedChanged(bool attached);
    void activeChanged(bool active);
    void geometryChanged(const QRect &geometry);
};

/// System wide shortcuts, which only exist while enabled.
class GlobalHotkeys : public QObject {
    Q_OBJECT
public:
    struct Binding {
        QString id;
        KeyCombo combo;
    };
    using QObject::QObject;
    virtual void setBindings(std::vector<Binding> bindings) = 0;
    virtual void setEnabled(bool enabled) = 0;

Q_SIGNALS:
    /// Emitted once the key of the shortcut is up again. Until then the key is
    /// kept from the game, where it may well do something, such as walking.
    void triggered(const QString &id, const ec::KeyCombo &combo);
    /// Ids which another application already owns. Empty if all succeeded.
    void conflictsChanged(const QStringList &ids);
};

struct PointerState {
    QPoint position;
    bool ctrl = false;
    bool alt = false;
    bool shift = false;
    bool buttonDown = false;
};

/// The only way the application acts on the game.
class GameInput {
public:
    virtual ~GameInput() = default;
    /// Sends one Ctrl+C to the focused game window, in response to the user
    /// having pressed `trigger`.
    virtual void sendCopy(const KeyCombo &trigger) = 0;
    [[nodiscard]] virtual PointerState pointer() const = 0;
    /// A window that loses the keyboard never learns that a held key went up.
    /// So the keyboard must only change hands while this is false.
    [[nodiscard]] virtual bool anyKeyDown() const = 0;
};

/// Keyboard focus and stacking of our panel above the game.
class OverlayHost {
public:
    virtual ~OverlayHost() = default;
    /// Must be called before the window is first shown.
    virtual void prepare(QWindow &panel) = 0;
    virtual void raise(QWindow &panel) = 0;
    virtual void focusPanel(QWindow &panel) = 0;
    virtual void focusGame() = 0;
};

/// Everything that differs between operating systems.
class Platform {
public:
    virtual ~Platform() = default;
    /// Short name for diagnostics, such as `x11`.
    [[nodiscard]] virtual QString name() const = 0;
    /// False if the overlay does not work on this system at all.
    [[nodiscard]] virtual bool isSupported() const = 0;
    virtual GameWindowTracker &gameWindow() = 0;
    virtual GlobalHotkeys &hotkeys() = 0;
    virtual GameInput &input() = 0;
    virtual OverlayHost &overlay() = 0;
};

/// Picks the backend for this system. Falls back to one that does nothing and
/// reports `isSupported() == false`, so the rest of the application still runs.
std::unique_ptr<Platform> createPlatform();

} // namespace ec
