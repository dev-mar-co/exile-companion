#pragma once

#include "core/item/item.h"

namespace ec {

/// One value of two items side by side.
struct ComparisonRow {
    enum class Better { Neither, Left, Right };

    /// With `#` for the number. In English, as the game writes it.
    QString text;
    bool inLeft = false;
    bool inRight = false;
    /// Absent if the item lacks it, or if it has no number.
    std::optional<double> left;
    std::optional<double> right;
    /// Only told where more, or less, is always better.
    Better better = Better::Neither;
};

/// Values first, with defences and damage at 20% quality, then the modifiers.
/// Equal modifiers are added up whatever their source, implicit or not.
[[nodiscard]] QList<ComparisonRow> compareItems(const Item &left, const Item &right, const GameData &data);

} // namespace ec
