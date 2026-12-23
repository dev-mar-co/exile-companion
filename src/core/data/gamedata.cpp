#include "core/data/gamedata.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace ec {
namespace {

using L1 = QLatin1StringView;

Error invalid(const QString &detail) { return {QStringLiteral("data.invalid"), detail}; }

Result<QByteArray> readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return Error{QStringLiteral("data.read"), path + QStringLiteral(": ") + file.errorString()};
    return file.readAll();
}

Result<QJsonDocument> parse(const QByteArray &json)
{
    QJsonParseError error;
    QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError)
        return invalid(error.errorString());
    return document;
}

QStringList toStrings(const QJsonValue &value)
{
    QStringList out;
    for (const QJsonValueConstRef entry : value.toArray())
        out << entry.toString(); // Null stays a null string.
    return out;
}

BaseItem::Namespace toNamespace(const QString &text)
{
    if (text == L1("ITEM"))
        return BaseItem::Namespace::Item;
    if (text == L1("GEM"))
        return BaseItem::Namespace::Gem;
    if (text == L1("UNIQUE"))
        return BaseItem::Namespace::Unique;
    return BaseItem::Namespace::Other;
}

std::optional<BaseItem::Range> toRange(const QJsonValue &value)
{
    const QJsonArray range = value.toArray();
    if (range.size() != 2)
        return std::nullopt;
    return BaseItem::Range{range.at(0).toDouble(), range.at(1).toDouble()};
}

StatPtr toStat(const QJsonObject &json)
{
    auto stat = std::make_shared<Stat>();
    stat->ref = json.value(L1("ref")).toString();
    stat->id = json.value(L1("id")).toString();
    stat->better = static_cast<Stat::Better>(json.value(L1("better")).toInt());
    stat->decimal = json.value(L1("decimal")).toBool();
    stat->inverted = json.value(L1("inverted")).toBool();
    stat->option = json.value(L1("option")).toBool();
    for (const QJsonValueConstRef value : json.value(L1("matchers")).toArray()) {
        const QJsonObject entry = value.toObject();
        StatMatcher matcher;
        matcher.text = entry.value(L1("text")).toString();
        matcher.advanced = entry.value(L1("advanced")).toString();
        matcher.negate = entry.value(L1("negate")).toBool();
        if (entry.contains(L1("value")))
            matcher.value = entry.value(L1("value")).toDouble();
        stat->matchers.append(matcher);
    }
    const QJsonObject trade = json.value(L1("trade")).toObject();
    for (auto it = trade.begin(); it != trade.end(); ++it)
        stat->tradeIds.insert(it.key(), toStrings(it.value()));
    return stat;
}

std::optional<StatGroup::Rule> toRule(const QString &text)
{
    if (text == L1("select"))
        return StatGroup::Rule::Select;
    if (text == L1("filter"))
        return StatGroup::Rule::Filter;
    if (text == L1("only-type"))
        return StatGroup::Rule::OnlyType;
    if (text == L1("with-ref"))
        return StatGroup::Rule::WithRef;
    if (text == L1("trivial-merge"))
        return StatGroup::Rule::Merge;
    return std::nullopt;
}

} // namespace

Result<std::shared_ptr<const GameData>> GameData::load(const QString &directory)
{
    const QDir dir(directory);
    const auto manifestText = readFile(dir.filePath(QStringLiteral("manifest.json")));
    if (!manifestText)
        return manifestText.error();
    const auto manifest = parse(manifestText.value());
    if (!manifest)
        return manifest.error();

    const QJsonObject root = manifest.value().object();
    if (root.value(L1("format")).toInt() != format)
        return Error{QStringLiteral("data.format"),
                     QStringLiteral("format %1").arg(root.value(L1("format")).toInt())};

    auto data = std::make_shared<GameData>();
    data->m_language = root.value(L1("language")).toString();
    data->m_sourceCommit = root.value(L1("source")).toObject().value(L1("commit")).toString();

    const QJsonObject files = root.value(L1("files")).toObject();
    const auto loadPart = [&](const QString &name, Status (GameData::*loader)(const QByteArray &)) -> Status {
        const auto content = readFile(dir.filePath(name));
        if (!content)
            return content.error();
        const QString expected = files.value(name).toObject().value(L1("sha256")).toString();
        const QByteArray actual =
            QCryptographicHash::hash(content.value(), QCryptographicHash::Sha256).toHex();
        if (expected != QLatin1StringView(actual))
            return Error{QStringLiteral("data.checksum"), name};
        return (data.get()->*loader)(content.value());
    };
    for (const auto &status : {loadPart(QStringLiteral("strings.json"), &GameData::loadStrings),
                               loadPart(QStringLiteral("items.json"), &GameData::loadItems),
                               loadPart(QStringLiteral("stats.json"), &GameData::loadStats)}) {
        if (!status)
            return status.error();
    }
    return std::shared_ptr<const GameData>(std::move(data));
}

Status GameData::loadItems(const QByteArray &json)
{
    const auto document = parse(json);
    if (!document)
        return document.error();
    const QJsonArray records = document.value().array();
    m_itemCount = records.size();
    m_itemsByRef.reserve(m_itemCount);
    for (const QJsonValueConstRef value : records) {
        const QJsonObject json_ = value.toObject();
        auto item = std::make_shared<BaseItem>();
        item->name = json_.value(L1("name")).toString();
        item->ref = json_.value(L1("ref")).toString();
        item->ns = toNamespace(json_.value(L1("ns")).toString());
        item->icon = json_.value(L1("icon")).toString();
        item->category = json_.value(L1("category")).toString();
        item->uniqueBase = json_.value(L1("base")).toString();
        item->fixedStats = toStrings(json_.value(L1("fixedStats")));
        item->tags = toStrings(json_.value(L1("tags")));
        item->tradeTag = json_.value(L1("tradeTag")).toString();
        item->tradeDisc = json_.value(L1("tradeDisc")).toString();
        item->mapTier = json_.value(L1("mapTier")).toInt();
        const QJsonObject armour = json_.value(L1("armour")).toObject();
        item->armour = toRange(armour.value(L1("ar")));
        item->evasion = toRange(armour.value(L1("ev")));
        item->energyShield = toRange(armour.value(L1("es")));
        if (item->ref.isEmpty())
            return invalid(QStringLiteral("item without a name"));

        const auto add = [&](auto &index, const QString &name) {
            auto &entries = index[{item->ns, name}];
            if (entries.isEmpty() || item->ns == BaseItem::Namespace::Unique)
                entries.append(item);
        };
        add(m_itemsByRef, item->ref);
        if (item->name != item->ref)
            add(m_itemsByName, item->name);
    }
    return success();
}

Status GameData::loadStats(const QByteArray &json)
{
    const auto document = parse(json);
    if (!document)
        return document.error();
    for (const QJsonValueConstRef value : document.value().array()) {
        const QJsonObject record = value.toObject();
        auto group = std::make_unique<StatGroup>();
        if (record.contains(L1("resolve"))) {
            const auto rule = toRule(record.value(L1("resolve")).toString());
            if (!rule)
                return invalid(QStringLiteral("unknown rule for a stat group"));
            group->rule = *rule;
            for (const QJsonValueConstRef stat : record.value(L1("stats")).toArray())
                group->stats.push_back(toStat(stat.toObject()));
            if (*rule == StatGroup::Rule::OnlyType) {
                for (const QJsonValueConstRef test : record.value(L1("test")).toArray()) {
                    QHash<QString, QString> categories;
                    const QJsonObject object = test.toObject();
                    for (auto it = object.begin(); it != object.end(); ++it)
                        categories.insert(it.key(), it.value().toString());
                    group->typeTests.append(categories);
                }
            } else {
                group->tests = toStrings(record.value(L1("test")));
            }
            const qsizetype tests = std::max(group->tests.size(), group->typeTests.size());
            if (*rule != StatGroup::Rule::Merge && tests != qsizetype(group->stats.size()))
                return invalid(QStringLiteral("a stat group has the wrong number of tests"));
        } else {
            group->stats.push_back(toStat(record));
        }
        for (const StatPtr &stat : group->stats) {
            m_statsByRef.tryEmplace(stat->ref, group.get());
            for (const StatMatcher &matcher : stat->matchers) {
                m_statsByText.tryEmplace(matcher.text, group.get());
                if (!matcher.advanced.isEmpty())
                    m_statsByText.tryEmplace(matcher.advanced, group.get());
            }
        }
        m_stats.push_back(std::move(group));
    }
    return success();
}

Status GameData::loadStrings(const QByteArray &json)
{
    const auto document = parse(json);
    if (!document)
        return document.error();
    const QJsonObject root = document.value().object();

    ClientStrings &s = m_strings;
    const std::pair<const char *, QString *> texts[] = {
        {"RARITY_NORMAL", &s.rarityNormal}, {"RARITY_MAGIC", &s.rarityMagic},
        {"RARITY_RARE", &s.rarityRare}, {"RARITY_UNIQUE", &s.rarityUnique},
        {"RARITY_GEM", &s.rarityGem}, {"RARITY_CURRENCY", &s.rarityCurrency},
        {"RARITY_QUEST", &s.rarityQuest}, {"RARITY", &s.rarity}, {"ITEM_CLASS", &s.itemClass},
        {"ITEM_LEVEL", &s.itemLevel}, {"GEM_LEVEL", &s.gemLevel}, {"STACK_SIZE", &s.stackSize},
        {"SOCKETS", &s.sockets}, {"QUALITY", &s.quality}, {"PHYSICAL_DAMAGE", &s.physicalDamage},
        {"ELEMENTAL_DAMAGE", &s.elementalDamage}, {"LIGHTNING_DAMAGE", &s.lightningDamage},
        {"COLD_DAMAGE", &s.coldDamage}, {"FIRE_DAMAGE", &s.fireDamage}, {"CRIT_CHANCE", &s.critChance},
        {"ATTACK_SPEED", &s.attackSpeed}, {"RELOAD_SPEED", &s.reloadSpeed}, {"BASE_SPIRIT", &s.spirit},
        {"ARMOUR", &s.armour}, {"EVASION", &s.evasion}, {"ENERGY_SHIELD", &s.energyShield},
        {"RUNIC_WARD", &s.runicWard}, {"BLOCK_CHANCE", &s.blockChance}, {"CORRUPTED", &s.corrupted},
        {"DOUBLE_CORRUPTED", &s.twiceCorrupted}, {"UNMODIFIABLE", &s.unmodifiable},
        {"MIRRORED", &s.mirrored}, {"SANCTIFIED", &s.sanctified}, {"CANNOT_USE_ITEM", &s.cannotUseItem},
        {"VEILED_PREFIX", &s.veiledPrefix}, {"VEILED_SUFFIX", &s.veiledSuffix},
        {"PREFIX_MODIFIER", &s.prefixModifier}, {"SUFFIX_MODIFIER", &s.suffixModifier},
        {"IMPLICIT_MODIFIER", &s.implicitModifier}, {"ENCHANT_MODIFIER", &s.enchantModifier},
        {"CORRUPTED_MODIFIER", &s.corruptedModifier}, {"CRAFTED_MODIFIER", &s.craftedModifier},
        {"FRACTURED_MODIFIER", &s.fracturedModifier}, {"DESECRATED_MODIFIER", &s.desecratedModifier},
        {"VAAL_UNIQUE_MODIFIER", &s.vaalUniqueModifier}, {"UNSCALABLE_VALUE", &s.unscalableValue},
        {"CHARM_SLOTS", &s.charmSlots}, {"PRICE_NOTE", &s.priceNote},
        {"TIMELESS_RADIUS", &s.jewelRadius}, {"REQUIRES", &s.requires_},
        {"GRANTS_SKILL", &s.grantsSkill}, {"AREA_LEVEL", &s.areaLevel}, {"TRIAL_COUNT", &s.trialCount},
        {"ULTIMATUM_VICTORIOUS", &s.ultimatumVictorious}, {"ULTIMATUM_COWARDLY", &s.ultimatumCowardly},
        {"ULTIMATUM_DEADLY", &s.ultimatumDeadly}, {"WAYSTONE_REVIVES", &s.waystoneRevives},
        {"WAYSTONE_PACK_SIZE", &s.waystonePackSize}, {"WAYSTONE_MAGIC_MONSTERS", &s.waystoneMagicMonsters},
        {"WAYSTONE_RARE_MONSTERS", &s.waystoneRareMonsters},
        {"WAYSTONE_DROP_CHANCE", &s.waystoneDropChance}, {"WAYSTONE_RARITY", &s.waystoneRarity},
        {"WAYSTONE_MONSTER_RARITY", &s.waystoneMonsterRarity},
        {"WAYSTONE_EFFECTIVENESS", &s.waystoneEffectiveness},
    };
    for (const auto &[key, target] : texts) {
        *target = root.value(QLatin1StringView(key)).toString();
        // An empty text would match the start of every line.
        if (target->isEmpty())
            return invalid(QStringLiteral("missing text %1").arg(QLatin1StringView(key)));
    }
    const std::pair<const char *, QRegularExpression *> patterns[] = {
        {"ITEM_SUPERIOR", &s.superior}, {"ITEM_EXCEPTIONAL", &s.exceptional},
        {"MODIFIER_LINE", &s.modifierLine}, {"MODIFIER_INCREASED", &s.modifierIncreased},
        {"REQUIRES_LINE", &s.requiresLine}, {"UNIDENTIFIED", &s.unidentified},
        {"FLASK_CHARGES", &s.flaskCharges},
    };
    for (const auto &[key, target] : patterns) {
        target->setPattern(root.value(QLatin1StringView(key)).toString());
        if (target->pattern().isEmpty() || !target->isValid())
            return invalid(QStringLiteral("bad pattern %1").arg(QLatin1StringView(key)));
        target->optimize();
    }
    return success();
}

QList<BaseItemPtr> GameData::findItem(BaseItem::Namespace ns, const QString &name) const
{
    const ItemKey key(ns, name);
    if (const auto it = m_itemsByRef.constFind(key); it != m_itemsByRef.cend())
        return *it;
    return m_itemsByName.value(key);
}

const StatGroup *GameData::findStat(const QString &matcherText) const
{
    return m_statsByText.value(matcherText);
}

const StatGroup *GameData::findStatByRef(const QString &ref) const { return m_statsByRef.value(ref); }

} // namespace ec
