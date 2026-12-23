#pragma once

#include "core/common/result.h"

#include <QHash>
#include <QRegularExpression>
#include <QStringList>

#include <memory>
#include <optional>
#include <vector>

namespace ec {

/// One way the game writes a stat. Numbers are replaced with `#`.
struct StatMatcher {
    QString text;
    /// Longer form the game uses in detailed descriptions, if it differs.
    QString advanced = {};
    /// The text states the opposite, as "reduced" does for "increased".
    bool negate = false;
    /// The value the text stands for, when it is not written as a number.
    std::optional<double> value = std::nullopt;

    [[nodiscard]] bool matches(QStringView other) const
    {
        return text == other || (!advanced.isEmpty() && advanced == other);
    }
};

struct Stat {
    enum class Better { Lower = -1, NotComparable = 0, Higher = 1 };

    /// Canonical English text, our key for the stat.
    QString ref;
    QString id;
    Better better = Better::Higher;
    bool decimal = false;
    /// The trade site uses the opposite sign.
    bool inverted = false;
    /// The value selects an option and becomes part of the trade id.
    bool option = false;
    QList<StatMatcher> matchers;
    /// Trade ids by modifier type, such as `explicit`.
    QHash<QString, QStringList> tradeIds;
};
using StatPtr = std::shared_ptr<const Stat>;

/// Stats that share a text, with the rule that tells them apart.
struct StatGroup {
    enum class Rule { Single, Select, Filter, OnlyType, WithRef, Merge };

    Rule rule = Rule::Single;
    std::vector<StatPtr> stats;
    /// One per stat for Select, Filter and WithRef. Null strings match anything.
    QStringList tests;
    /// One per stat for OnlyType: category by modifier type.
    QList<QHash<QString, QString>> typeTests;
};

struct BaseItem {
    enum class Namespace { Item, Gem, Unique, Other };
    struct Range {
        double min = 0;
        double max = 0;
    };

    QString name;
    QString ref;
    Namespace ns = Namespace::Item;
    /// Path below the icon host. May be empty.
    QString icon;
    /// Empty if the item is not a craftable base.
    QString category;
    /// For uniques, the `ref` of the base.
    QString uniqueBase;
    /// For uniques that come in variants, the stats which all variants share.
    QStringList fixedStats;
    QStringList tags;
    /// Id for bulk exchange. Empty if the item is not traded in bulk.
    QString tradeTag;
    QString tradeDisc;
    int mapTier = 0;
    std::optional<Range> armour;
    std::optional<Range> evasion;
    std::optional<Range> energyShield;
};
using BaseItemPtr = std::shared_ptr<const BaseItem>;

/// Texts of the game client, in the language of the pack.
struct ClientStrings {
    QString rarityNormal, rarityMagic, rarityRare, rarityUnique, rarityGem, rarityCurrency, rarityQuest;
    QString rarity, itemClass, itemLevel, gemLevel, stackSize, sockets, quality;
    QString physicalDamage, elementalDamage, lightningDamage, coldDamage, fireDamage;
    QString critChance, attackSpeed, reloadSpeed, spirit;
    QString armour, evasion, energyShield, runicWard, blockChance;
    QString corrupted, twiceCorrupted, unmodifiable, mirrored, sanctified, cannotUseItem;
    QString veiledPrefix, veiledSuffix;
    QString prefixModifier, suffixModifier, implicitModifier, enchantModifier, corruptedModifier;
    QString craftedModifier, fracturedModifier, desecratedModifier, vaalUniqueModifier;
    QString unscalableValue, charmSlots, priceNote, jewelRadius, requires_, grantsSkill, areaLevel;
    QString trialCount, ultimatumVictorious, ultimatumCowardly, ultimatumDeadly;
    QString waystoneRevives, waystonePackSize, waystoneMagicMonsters, waystoneRareMonsters;
    QString waystoneDropChance, waystoneRarity, waystoneMonsterRarity, waystoneEffectiveness;
    QRegularExpression superior, exceptional, modifierLine, modifierIncreased, requiresLine;
    QRegularExpression unidentified, flaskCharges;
};

/// The data pack: items, stats and client texts. Immutable once loaded, so it
/// can be shared between threads.
class GameData {
public:
    static constexpr int format = 1;

    /// Loads a pack from a directory, which may be a resource such as
    /// `:/data/en`. Fails if a file is missing, altered or malformed.
    static Result<std::shared_ptr<const GameData>> load(const QString &directory);

    [[nodiscard]] QString language() const { return m_language; }
    [[nodiscard]] QString sourceCommit() const { return m_sourceCommit; }
    [[nodiscard]] const ClientStrings &strings() const { return m_strings; }
    [[nodiscard]] qsizetype itemCount() const { return m_itemCount; }

    /// Items by English name, or else by name in the pack's language. Only
    /// uniques, which may exist on several bases, give more than one.
    [[nodiscard]] QList<BaseItemPtr> findItem(BaseItem::Namespace ns, const QString &name) const;
    [[nodiscard]] const StatGroup *findStat(const QString &matcherText) const;
    [[nodiscard]] const StatGroup *findStatByRef(const QString &ref) const;
    [[nodiscard]] const std::vector<std::unique_ptr<const StatGroup>> &stats() const { return m_stats; }

private:
    Status loadItems(const QByteArray &json);
    Status loadStats(const QByteArray &json);
    Status loadStrings(const QByteArray &json);

    using ItemKey = std::pair<BaseItem::Namespace, QString>;

    QString m_language;
    QString m_sourceCommit;
    ClientStrings m_strings;
    qsizetype m_itemCount = 0;
    QHash<ItemKey, QList<BaseItemPtr>> m_itemsByRef;
    QHash<ItemKey, QList<BaseItemPtr>> m_itemsByName;
    std::vector<std::unique_ptr<const StatGroup>> m_stats;
    QHash<QString, const StatGroup *> m_statsByText;
    QHash<QString, const StatGroup *> m_statsByRef;
};

} // namespace ec
