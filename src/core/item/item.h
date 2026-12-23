#pragma once

#include "core/data/gamedata.h"

namespace ec {

enum class Rarity { Normal, Magic, Rare, Unique };

enum class ModifierType {
    Explicit,
    Implicit,
    Crafted,
    Enchant,
    Fractured,
    Augment,
    Sanctum,
    Desecrated,
    Skill,
    Veiled,
    Pseudo,
};

/// The name the trade site uses, such as `explicit` or `rune`.
[[nodiscard]] QString tradeName(ModifierType type);
/// True for the types that share the prefixes and suffixes of an item.
[[nodiscard]] bool isExplicitLike(ModifierType type);

struct StatRoll {
    double value = 0;
    double min = 0;
    double max = 0;
    /// The value may have decimals, so it must not be rounded to a whole number.
    bool decimal = false;
    /// Effects that increase modifiers leave this one alone.
    bool unscalable = false;
    /// The value lies outside what the modifier can give today.
    bool legacy = false;
    std::optional<double> option = std::nullopt;
};

struct ItemStat {
    StatPtr stat;
    /// The text that matched, with `#` for the numbers in `roll`.
    StatMatcher matcher;
    std::optional<StatRoll> roll;
    /// Came from the trade site, as the data pack does not have it.
    bool live = false;
};

struct Modifier {
    enum class Generation { None, Prefix, Suffix, Corrupted, Mutated };

    ModifierType type = ModifierType::Explicit;
    Generation generation = Generation::None;
    QString name;
    std::optional<int> tier;
    std::optional<int> rank;
    QStringList tags;
    /// Percentage by which the item increases this modifier.
    std::optional<double> increase;
    QList<ItemStat> stats;
};

/// Equal stats of an item, added up.
struct StatTotal {
    struct Source {
        /// Index in Item::modifiers.
        qsizetype modifier = 0;
        ItemStat stat;
        /// The roll after the modifier's own increase.
        std::optional<StatRoll> roll;
    };
    StatPtr stat;
    ModifierType type = ModifierType::Explicit;
    QList<Source> sources;

    /// The sum over all sources. Stats without a number count as 1 each, unless
    /// there is only one source, which then gives nothing.
    [[nodiscard]] std::optional<StatRoll> total() const;
};

struct Item {
    struct Requirements {
        int level = 0, strength = 0, dexterity = 0, intelligence = 0;
    };
    struct Weapon {
        std::optional<double> physical, fire, cold, lightning, chaos;
        std::optional<double> critChance, attacksPerSecond, reloadTime;
        [[nodiscard]] double elemental() const
        {
            return fire.value_or(0) + cold.value_or(0) + lightning.value_or(0);
        }
    };
    struct Defences {
        std::optional<int> armour, evasion, energyShield, runicWard, block;
    };
    struct Waystone {
        int tier = 0;
        std::optional<int> revives, packSize, magicMonsters, rareMonsters, dropChance;
        std::optional<int> itemRarity, monsterRarity, effectiveness;
    };
    struct StackSize {
        int count = 1;
        int max = 1;
    };
    struct Sockets {
        int current = 0;
        int usual = 0;
    };
    struct UnknownLine {
        QString text;
        ModifierType type;
    };

    QString rawText;
    /// Absent for currency, gems and the like.
    std::optional<Rarity> rarity;
    /// The name given to a rare or a unique item. Empty for others.
    QString title;
    /// Never null. If `baseKnown` is false it only holds the name as written.
    BaseItemPtr base;
    bool baseKnown = true;
    QString category;

    std::optional<int> itemLevel;
    std::optional<Requirements> requirements;
    std::optional<int> quality;
    /// Which modifiers the quality of a jewel or accessory affects.
    QString qualityType;
    Weapon weapon;
    Defences defences;
    std::optional<int> spirit;
    std::optional<Sockets> sockets;
    std::optional<StackSize> stack;
    std::optional<int> gemLevel;
    std::optional<int> gemSockets;
    std::optional<int> areaLevel;
    std::optional<int> trialCount;
    QString ultimatumHint;
    std::optional<Waystone> waystone;
    QString note;

    bool unidentified = false;
    std::optional<int> unidentifiedTier;
    bool corrupted = false;
    bool twiceCorrupted = false;
    bool mirrored = false;
    bool sanctified = false;
    bool fractured = false;
    bool veiled = false;

    QList<Modifier> modifiers;
    QList<StatTotal> stats;
    /// Modifier lines that match nothing. They cannot take part in a search, so
    /// the user has to be told.
    QList<UnknownLine> unknownLines;

    [[nodiscard]] bool isUnique() const { return rarity == Rarity::Unique; }
    [[nodiscard]] bool isModifiable() const
    {
        return !category.isEmpty() && !corrupted && !mirrored && !sanctified;
    }
};

/// Adds up equal stats of compatible modifier types, in order of appearance.
[[nodiscard]] QList<StatTotal> totalStats(const QList<Modifier> &modifiers);

} // namespace ec
