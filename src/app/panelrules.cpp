#include "app/panelrules.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ec {

QRect panelArea(const QRect &game, QPoint cursor, int panelWidth)
{
    // The inventory and the stash take this share of the game's height.
    const int sidebar = qRound(game.height() * 986.0 / 1600.0);
    const int width = std::min(panelWidth, game.width());
    const bool overInventory = cursor.x() > game.center().x();
    const int wanted = overInventory ? game.right() + 1 - sidebar - width : game.left() + sidebar;
    const int x = std::clamp(wanted, game.left(), game.right() + 1 - width);
    return {x, game.top(), width, game.height()};
}

PanelRules PanelRules::quick(QPoint origin, const KeyCombo &trigger, qreal closeDistance)
{
    PanelRules rules;
    rules.m_origin = origin;
    rules.m_trigger = trigger;
    rules.m_closeDistance = closeDistance;
    return rules;
}

PanelRules PanelRules::pinned()
{
    PanelRules rules;
    rules.m_pinned = true;
    rules.m_engaged = true;
    return rules;
}

PanelRules::Action PanelRules::update(const PointerState &pointer, const QRect &panel)
{
    const bool inside = panel.contains(pointer.position);
    const bool pressed = pointer.buttonDown && m_buttonsReleased;
    if (!pointer.buttonDown)
        m_buttonsReleased = true;

    if (m_pinned)
        return pressed && !inside ? Action::Close : Action::None;

    if (inside) {
        if (pressed)
            m_pinned = true;
        return std::exchange(m_engaged, true) ? Action::None : Action::Engage;
    }
    if (m_engaged)
        return Action::Close;

    const bool held = (m_trigger.ctrl && pointer.ctrl) || (m_trigger.alt && pointer.alt)
        || (m_trigger.shift && pointer.shift);
    if (held)
        return Action::None;
    const QPoint moved = pointer.position - m_origin;
    return std::hypot(moved.x(), moved.y()) > m_closeDistance ? Action::Close : Action::None;
}

} // namespace ec
