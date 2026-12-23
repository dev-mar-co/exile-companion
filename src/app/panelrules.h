#pragma once

#include "platform/platform.h"

namespace ec {

/// Where the panel goes, in the coordinates of `game`: beside the inventory or
/// the stash, whichever the cursor is over, so that neither gets covered.
[[nodiscard]] QRect panelArea(const QRect &game, QPoint cursor, int panelWidth);

/// Decides when a panel opened over the game closes or takes the keyboard.
///
/// A quick panel stays while its modifier is held. After that it closes as the
/// cursor moves away, unless the cursor goes into the panel first. A pinned
/// panel only closes with a click elsewhere, as a menu does.
class PanelRules {
public:
    enum class Action { None, Close, Engage };

    static PanelRules quick(QPoint origin, const KeyCombo &trigger, qreal closeDistance);
    static PanelRules pinned();

    /// `panel` is the visible part of the panel.
    Action update(const PointerState &pointer, const QRect &panel);

private:
    bool m_pinned = false;
    bool m_engaged = false;
    /// The button state when opening is unknown, so a press only counts after
    /// the buttons were seen up.
    bool m_buttonsReleased = false;
    QPoint m_origin;
    KeyCombo m_trigger;
    qreal m_closeDistance = 0;
};

} // namespace ec
