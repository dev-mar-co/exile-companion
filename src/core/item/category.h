#pragma once

#include <QString>

/// Item categories, as the data pack names them. They are plain strings, so that
/// new data can bring new categories without a new version of the application.
namespace ec::category {

[[nodiscard]] bool isArmour(QStringView category);
[[nodiscard]] bool isShield(QStringView category);
[[nodiscard]] bool isWeapon(QStringView category);
/// Weapons whose own damage matters, unlike wands, staves and sceptres.
[[nodiscard]] bool isMartialWeapon(QStringView category);
[[nodiscard]] bool isCasterWeapon(QStringView category);
[[nodiscard]] bool isAccessory(QStringView category);
[[nodiscard]] bool isGem(QStringView category);

/// Augment sockets an item can normally have. A few bases and uniques differ from
/// the rest of their category.
[[nodiscard]] int usualSockets(QStringView category, const QString &itemRef);

/// Level above which an item drops nothing better, and 0 if its level is of no use.
[[nodiscard]] int maxUsefulItemLevel(QStringView category);

/// Category on the trade site, such as `accessory.ring`, or empty.
[[nodiscard]] QString tradeCategory(QStringView category);

/// Category for the "Item Class" line of the English client, or empty. Used for
/// bases that are newer than the data pack.
[[nodiscard]] QString fromItemClass(QStringView itemClass);

} // namespace ec::category
