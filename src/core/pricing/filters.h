#pragma once

#include "core/item/item.h"

/// What a search looks for. Everything here can be changed by the user before
/// it is sent, and a disabled filter does not restrict the search.
namespace ec {

struct FilterRange {
    double min = 0;
    double max = 0;
};

struct FilterRoll {
    enum class Precision {
        Whole,
        /// Fewer decimals for greater values.
        Automatic,
        Hundredths,
    };

    /// The value of the item.
    double value = 0;
    std::optional<double> min;
    std::optional<double> max;
    /// What `min` and `max` would be if both were used.
    FilterRange defaults;
    /// What the item could have rolled. Only known for uniques that vary.
    std::optional<FilterRange> bounds;
    Precision precision = Precision::Whole;
    /// The trade site uses the opposite sign of what is shown.
    bool inverted = false;
};

struct StatFilter {
    enum class Tag {
        Pseudo,
        Explicit,
        Implicit,
        Crafted,
        Enchant,
        Corrupted,
        Fractured,
        Augment,
        Sanctum,
        Desecrated,
        Skill,
        /// Tells variants of the same unique apart.
        Variant,
        Mutated,
        /// A value of the item itself, see `property`.
        Property,
    };
    enum class Property {
        None,
        Armour,
        Evasion,
        EnergyShield,
        RunicWard,
        Block,
        TotalDps,
        PhysicalDps,
        ElementalDps,
        CritChance,
        AttacksPerSecond,
        ReloadTime,
        Spirit,
        MapRevives,
        MapPackSize,
        MapMagicMonsters,
        MapRareMonsters,
        MapDropChance,
        MapItemRarity,
        MapMonsterRarity,
        MapEffectiveness,
        /// Free modifier slots. `affix` says of which kind.
        EmptyModifier,
        MagicRarity,
    };
    /// Why the filter is kept out of sight until the user asks for all.
    enum class Hidden {
        No,
        ConstantRoll,
        EmptyModifier,
        Crafting,
        LowSkillLevel,
        MinorDamage,
        LowItemLevel,
        Waystone,
        PartOfTotal,
        AugmentOnly,
    };
    enum class Element { Any, Fire, Cold, Lightning };
    enum class Affix { Any, Prefix, Suffix };

    /// Several ids mean that any of them will do. Empty for properties.
    QStringList tradeIds;
    QString ref;
    /// With `#` for the value. In English, as the game writes it.
    QString text;
    Tag tag = Tag::Explicit;
    Property property = Property::None;
    std::optional<FilterRoll> roll;
    std::optional<double> option;
    bool enabled = false;
    Hidden hidden = Hidden::No;
    /// Tiers of the modifiers behind this filter, for display.
    QList<int> tiers;

    /// For ElementalDps: the element to ask for, and the rolls of all there are.
    Element element = Element::Any;
    QList<std::pair<Element, FilterRoll>> elements;
    /// For EmptyModifier.
    Affix affix = Affix::Any;

    /// The user wants this in addition to what the item has.
    bool added = false;
    /// What the item has in place of this, if the user chose another modifier.
    QString replaced;
};

struct NumberFilter {
    double value = 0;
    std::optional<double> max;
    bool enabled = false;
};

struct ItemFilters {
    /// Only for uniques.
    QString name;
    QString type;
    /// Tells items of the same name apart on the trade site.
    QString discriminator;
    /// Our category. If `useCategory` is set it takes the place of `type`.
    QString category;
    bool useCategory = false;
    /// `normal`, `magic`, `unique`, `nonunique`, or empty for any.
    QString rarity;

    std::optional<NumberFilter> itemLevel;
    std::optional<NumberFilter> requiredLevel;
    std::optional<NumberFilter> quality;
    std::optional<NumberFilter> augmentSockets;
    std::optional<NumberFilter> gemLevel;
    std::optional<NumberFilter> gemSockets;
    std::optional<NumberFilter> mapTier;
    std::optional<NumberFilter> areaLevel;
    std::optional<NumberFilter> unidentifiedTier;
    std::optional<NumberFilter> unrevealedModifiers;
    std::optional<NumberFilter> stackSize;
    /// For Inscribed Ultimatum.
    QString ultimatumHint;
    bool useUltimatumHint = false;

    /// Without a value, both kinds of item are accepted.
    std::optional<bool> corrupted;
    std::optional<bool> twiceCorrupted;
    std::optional<bool> mirrored;
    std::optional<bool> sanctified;
    std::optional<bool> fractured;
    std::optional<bool> identified;
};

struct Preset {
    enum class Kind {
        /// The same base, with its best modifiers.
        Exact,
        /// Any item that does as much in total.
        Pseudo,
        /// The same base, to craft on.
        BaseItem,
    };
    Kind kind = Kind::Exact;
    ItemFilters item;
    QList<StatFilter> stats;
};

struct FilterOptions {
    /// By how many percent a value may be worse than that of the item.
    double tolerance = 10;
    bool enableAll = false;
};

} // namespace ec
