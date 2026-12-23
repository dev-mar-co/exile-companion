#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace ec {

/// Such as "Quality" and "+20%".
struct ListedProperty {
    struct Value {
        QString text;
        /// A number of the site: 1 if a modifier changed it, 4 to 7 for elements.
        int colour = 0;
        bool operator==(const Value &) const = default;
    };
    enum class Layout {
        NameFirst,
        ValueFirst,
        /// The name has `{0}`, `{1}`, … where the values belong.
        Inserted,
    };
    QString name;
    QList<Value> values;
    Layout layout = Layout::NameFirst;
};

/// What a modifier of this tier can roll.
struct RollRange {
    QString min;
    QString max;
    bool operator==(const RollRange &) const = default;
};

struct ListedModifier {
    /// As the site groups them, such as `implicit`, `explicit` or `rune`.
    QString group;
    /// Empty for a modifier that is not revealed yet.
    QString text;
    /// Such as `P2` or `S1`. Several if modifiers add up in one line, none if
    /// the site did not say.
    QStringList tiers;
    /// One for each number of the text, or none if that is not certain.
    QList<RollRange> ranges;
};

/// What the site says about the item of a listing.
struct ListedItem {
    QString name;
    QString typeLine;
    QString rarity;
    /// Invalid if there is none on the web.
    QUrl icon;
    int itemLevel = 0;
    int stackSize = 1;
    bool identified = true;
    bool corrupted = false;
    int sockets = 0;
    QList<ListedProperty> properties;
    QList<ListedProperty> requirements;
    QList<ListedProperty> skills;
    QList<ListedModifier> modifiers;
};

[[nodiscard]] ListedItem listedItem(const QJsonObject &json);

/// Finds the ranges that belong to the numbers of a modifier. A modifier can
/// have ranges for other lines too, so a choice has to be the only one that fits.
[[nodiscard]] QList<RollRange> rangesFor(const QString &text, const QList<RollRange> &ranges);

/// The numbers of a modifier text, without their signs: position and length.
[[nodiscard]] QList<std::pair<qsizetype, qsizetype>> numbersIn(const QString &text);

} // namespace ec
