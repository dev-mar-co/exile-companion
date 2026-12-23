#pragma once

#include "services/trade/listeditem.h"

#include <QtQml/qqmlregistration.h>

/// An item for sale as the game would show it, as plain values for QML.
namespace ec {

struct TextPart {
    Q_GADGET
    QML_VALUE_TYPE(textPart)
    Q_PROPERTY(QString text MEMBER text)
    Q_PROPERTY(QString kind MEMBER kind)
public:
    QString text;
    /// `label`, `value`, `augmented`, `fire`, `cold`, `lightning`, `chaos`,
    /// `modifier` or `range`.
    QString kind;
    bool operator==(const TextPart &) const = default;
};

struct CardLine {
    Q_GADGET
    QML_VALUE_TYPE(cardLine)
    Q_PROPERTY(QList<ec::TextPart> parts MEMBER parts)
public:
    QList<TextPart> parts;
    bool operator==(const CardLine &) const = default;
};

struct CardModifier {
    Q_GADGET
    QML_VALUE_TYPE(cardModifier)
    Q_PROPERTY(QList<ec::TextPart> parts MEMBER parts)
    Q_PROPERTY(QString group MEMBER group)
    Q_PROPERTY(QString affix MEMBER affix)
    Q_PROPERTY(QString tier MEMBER tier)
public:
    /// Empty for a modifier that is not revealed yet.
    QList<TextPart> parts;
    /// As in `ListedModifier`.
    QString group;
    /// `prefix`, `suffix`, `both` or empty.
    QString affix;
    /// Such as `T2`, or `T2+T5` for modifiers that add up. Can be empty.
    QString tier;
    bool operator==(const CardModifier &) const = default;
};

struct ItemCard {
    Q_GADGET
    QML_VALUE_TYPE(itemCard)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(QString base MEMBER base)
    Q_PROPERTY(QUrl icon MEMBER icon)
    Q_PROPERTY(QString rarity MEMBER rarity)
    Q_PROPERTY(QString itemClass MEMBER itemClass)
    Q_PROPERTY(int itemLevel MEMBER itemLevel)
    Q_PROPERTY(int stackSize MEMBER stackSize)
    Q_PROPERTY(int sockets MEMBER sockets)
    Q_PROPERTY(QStringList states MEMBER states)
    Q_PROPERTY(QList<ec::CardLine> properties MEMBER properties)
    Q_PROPERTY(QList<ec::CardLine> requirements MEMBER requirements)
    Q_PROPERTY(QList<ec::CardLine> skills MEMBER skills)
    Q_PROPERTY(QList<ec::CardModifier> fixedModifiers MEMBER fixedModifiers)
    Q_PROPERTY(QList<ec::CardModifier> modifiers MEMBER modifiers)
public:
    QString name;
    /// Empty if the name is that of the base.
    QString base;
    QUrl icon;
    /// In lower case, such as `rare`.
    QString rarity;
    QString itemClass;
    int itemLevel = 0;
    int stackSize = 1;
    int sockets = 0;
    /// `corrupted` and `unidentified`.
    QStringList states;
    QList<CardLine> properties;
    QList<CardLine> requirements;
    QList<CardLine> skills;
    /// Enchantments, augments and implicits, which the game sets apart.
    QList<CardModifier> fixedModifiers;
    /// Prefixes before suffixes.
    QList<CardModifier> modifiers;
    bool operator==(const ItemCard &) const = default;
};

[[nodiscard]] ItemCard itemCard(const ListedItem &item);

} // namespace ec
