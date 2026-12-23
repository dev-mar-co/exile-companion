#include "core/item/itemparser.h"

#include "core/item/category.h"
#include "core/item/itemtext.h"
#include "core/item/statmatcher.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace ec {
namespace {

using Section = QStringList;

/// The text after a label, if the line starts with it.
std::optional<QString> after(const QString &line, const QString &label)
{
    if (!line.startsWith(label))
        return std::nullopt;
    return line.sliced(label.size()).trimmed();
}

/// The number at the start of a text, as in "+1,250% (augmented)".
std::optional<double> leadingNumber(const QString &text)
{
    static const QRegularExpression pattern(uR"(^\+?(-?\d[\d,]*(?:\.\d+)?))"_s);
    const auto match = pattern.match(text);
    if (!match.hasMatch())
        return std::nullopt;
    return match.captured(1).remove(u',').toDouble();
}

void readInt(const QString &line, const QString &label, std::optional<int> &target)
{
    if (const auto value = after(line, label)) {
        if (const auto number = leadingNumber(*value))
            target = int(*number);
    }
}

void readReal(const QString &line, const QString &label, std::optional<double> &target)
{
    if (const auto value = after(line, label)) {
        if (const auto number = leadingNumber(*value))
            target = *number;
    }
}

/// The average of a damage range such as "27-36 (fire)".
std::optional<double> averageDamage(const QString &text)
{
    static const QRegularExpression pattern(uR"(([\d,]+)(?:-([\d,]+))?)"_s);
    const auto match = pattern.match(text);
    if (!match.hasMatch())
        return std::nullopt;
    const double min = match.captured(1).remove(u',').toDouble();
    const double max = match.hasCaptured(2) ? match.captured(2).remove(u',').toDouble() : min;
    return (min + max) / 2;
}

/// Evaluates the markup the game leaves in some names: the first condition is
/// taken as true. "<<set:MS>><<set:M>>Name", "<if:MS>{A}<else>{B}".
QString withoutMarkup(QString text)
{
    static const QRegularExpression set(u"<<set:.+?>>"_s);
    static const QRegularExpression taken(uR"(<if:.+?>\{(.+?)\})"_s);
    static const QRegularExpression others(uR"(<(?:elif:.+?|else)>\{.+?\})"_s);
    return text.remove(set).replace(taken, u"\\1"_s).remove(others).trimmed();
}

int usualSockets(const Item &item) { return category::usualSockets(item.category, item.base->ref); }

/// One parse. Each step takes the sections it understands out of `m_sections`.
class Parse {
public:
    Parse(const GameData &data, const LiveTradeData *live, const QString &text)
        : m_data(data), m_strings(data.strings()), m_live(live), m_matching(data, live)
    {
        m_item.rawText = text;
        // Zero width spaces stand in for the icons of gems.
        m_sections = itemtext::sections(QString(text).remove(QChar(0x200b)));
    }

    Result<Item> run()
    {
        if (const Status status = readNamePlate(); !status)
            return status.error();
        take(&Parse::readUnidentified);
        if (const Status status = identifyBase(); !status)
            return status.error();

        // The order matters where one section could pass for another.
        take(&Parse::readItemLevel);
        take(&Parse::readRequirements);
        take(&Parse::readGem);
        take(&Parse::readProperties);
        take(&Parse::readWaystone);
        take(&Parse::readNote);
        take(&Parse::readJewelRadius);
        take(&Parse::readStackSize);
        take(&Parse::readState, All);
        take(&Parse::readSockets);
        take(&Parse::readArea);
        take(&Parse::readFlaskCharges);
        if (!m_item.sockets && m_item.isModifiable() && usualSockets(m_item) > 0)
            m_item.sockets = Item::Sockets{0, usualSockets(m_item)};

        readModifiers();
        m_item.stats = totalStats(m_item.modifiers);
        m_item.fractured = std::ranges::any_of(
            m_item.modifiers, [](const Modifier &m) { return m.type == ModifierType::Fractured; });
        return std::move(m_item);
    }

private:
    enum Amount { First, All };

    void take(bool (Parse::*reader)(const Section &), Amount amount = First)
    {
        for (qsizetype i = 0; i < m_sections.size();) {
            if (!(this->*reader)(m_sections.at(i))) {
                ++i;
                continue;
            }
            m_sections.removeAt(i);
            if (amount == First)
                return;
        }
    }

    // --- What the item is

    Status readNamePlate()
    {
        const Error notAnItem{u"item.notAnItem"_s, {}};
        if (m_sections.isEmpty())
            return notAnItem;
        // An item the character cannot use starts with a section of its own,
        // which takes the first two lines away from the name.
        if (m_sections.first().removeAll(m_strings.cannotUseItem) > 0 && m_sections.size() > 1) {
            const Section head = m_sections.takeFirst();
            m_sections.first() = head + m_sections.first();
        }
        if (m_sections.first().isEmpty())
            return notAnItem;

        Section lines = m_sections.takeFirst();
        const auto itemClass = after(lines.first(), m_strings.itemClass);
        if (itemClass) {
            m_itemClass = *itemClass;
            lines.removeFirst();
        }
        const auto rarity = lines.isEmpty() ? std::nullopt : after(lines.first(), m_strings.rarity);
        if (rarity)
            lines.removeFirst();
        if ((!itemClass && !rarity) || lines.isEmpty())
            return notAnItem;

        m_name = withoutMarkup(lines.first());
        if (lines.size() > 1)
            m_baseName = withoutMarkup(lines.at(1));

        const QString &r = rarity ? *rarity : QString();
        if (r == m_strings.rarityNormal || r == m_strings.rarityQuest)
            m_item.rarity = Rarity::Normal;
        else if (r == m_strings.rarityMagic)
            m_item.rarity = Rarity::Magic;
        else if (r == m_strings.rarityRare)
            m_item.rarity = Rarity::Rare;
        else if (r == m_strings.rarityUnique)
            m_item.rarity = Rarity::Unique;
        else if (r == m_strings.rarityCurrency)
            m_item.category = u"Currency"_s;
        else if (r == m_strings.rarityGem)
            m_item.category = u"Gem"_s;
        return success();
    }

    Status identifyBase()
    {
        const bool unique = m_item.isUnique() && !m_item.unidentified;
        if (m_item.rarity == Rarity::Normal || m_item.unidentified) {
            for (const QRegularExpression *prefix : {&m_strings.superior, &m_strings.exceptional}) {
                if (const auto match = prefix->match(m_name); match.hasMatch())
                    m_name = match.captured(1);
            }
        }

        if (m_item.category == "Gem"_L1)
            m_item.base = first(BaseItem::Namespace::Gem, m_name);
        else if (unique)
            m_item.base = findUnique();
        else if (m_item.rarity == Rarity::Magic && !m_item.unidentified)
            m_item.base = findMagicBase();
        else
            m_item.base = first(BaseItem::Namespace::Item, m_baseName.isEmpty() ? m_name : m_baseName);

        if ((unique || m_item.rarity == Rarity::Rare) && !m_baseName.isEmpty())
            m_item.title = m_name;

        if (!m_item.base)
            return useUnlistedBase(unique);
        // Currency keeps its broad category only if the base has nothing better.
        if (!m_item.base->category.isEmpty() && m_item.category != "Gem"_L1)
            m_item.category = m_item.base->category;
        else if (!m_item.base->uniqueBase.isEmpty()) {
            if (const auto base = first(BaseItem::Namespace::Item, m_item.base->uniqueBase))
                m_item.category = base->category;
        }
        if (m_item.category.isEmpty())
            m_item.category = category::fromItemClass(m_itemClass);
        return success();
    }

    /// An item newer than the data pack. The trade site may know it already.
    Status useUnlistedBase(bool unique)
    {
        const QString baseName = m_baseName.isEmpty() ? m_name : m_baseName;
        auto base = std::make_shared<BaseItem>();
        base->name = base->ref = unique || m_item.category == "Gem"_L1 ? m_name : baseName;
        if (unique) {
            base->ns = BaseItem::Namespace::Unique;
            base->uniqueBase = m_baseName;
            m_item.baseKnown = m_live && m_live->hasUnique(m_name, m_baseName);
        } else if (m_item.category == "Gem"_L1) {
            base->ns = BaseItem::Namespace::Gem;
            m_item.baseKnown = m_live && m_live->hasItemType(m_name);
        } else {
            m_item.baseKnown = m_live && m_live->hasItemType(baseName);
        }
        if (m_item.category.isEmpty())
            m_item.category = category::fromItemClass(m_itemClass);
        // Without either there is nothing to search by.
        if (!m_item.baseKnown && (m_item.category.isEmpty() || m_item.category == "Currency"_L1
                                  || m_item.category == "Gem"_L1))
            return Error{u"item.unknown"_s, base->ref};
        base->category = m_item.category;
        m_item.base = base;
        return success();
    }

    BaseItemPtr first(BaseItem::Namespace ns, const QString &name) const
    {
        const auto found = m_data.findItem(ns, name);
        return found.isEmpty() ? nullptr : found.first();
    }

    BaseItemPtr findUnique() const
    {
        const auto found = m_data.findItem(BaseItem::Namespace::Unique, m_name);
        if (found.isEmpty())
            return nullptr;
        const auto base = first(BaseItem::Namespace::Item, m_baseName);
        for (const BaseItemPtr &item : found) {
            if (item->uniqueBase == m_baseName || (base && item->uniqueBase == base->ref))
                return item;
        }
        return found.first();
    }

    /// Magic items hide the base between their affix names: the longest run of
    /// words that names a base is taken.
    BaseItemPtr findMagicBase() const
    {
        const QStringList words = m_name.split(u' ');
        for (qsizetype length = words.size(); length > 0; --length) {
            for (qsizetype start = 0; start + length <= words.size(); ++start) {
                const QString name = words.sliced(start, length).join(u' ');
                const auto item = first(BaseItem::Namespace::Item, name);
                if (item && !item->category.isEmpty())
                    return item;
            }
        }
        if (!m_live)
            return nullptr;
        for (qsizetype length = words.size(); length > 0; --length) {
            for (qsizetype start = 0; start + length <= words.size(); ++start) {
                const QString name = words.sliced(start, length).join(u' ');
                if (!m_live->hasItemType(name))
                    continue;
                auto item = std::make_shared<BaseItem>();
                item->name = item->ref = name;
                item->category = category::fromItemClass(m_itemClass);
                return item;
            }
        }
        return nullptr;
    }

    // --- Sections

    bool readUnidentified(const Section &section)
    {
        const auto match = m_strings.unidentified.match(section.first());
        if (!match.hasMatch())
            return false;
        m_item.unidentified = true;
        if (match.hasCaptured("tier"_L1))
            m_item.unidentifiedTier = match.captured("tier"_L1).toInt();
        return true;
    }

    bool readItemLevel(const Section &section)
    {
        for (const QString &line : section)
            readInt(line, m_strings.itemLevel, m_item.itemLevel);
        return m_item.itemLevel.has_value();
    }

    bool readRequirements(const Section &section)
    {
        if (!section.first().startsWith(m_strings.requires_) || category::isGem(m_item.category))
            return false;
        const auto match = m_strings.requiresLine.match(section.first());
        if (match.hasMatch()) {
            m_item.requirements = Item::Requirements{
                match.captured("level"_L1).toInt(), match.captured("str"_L1).toInt(),
                match.captured("dex"_L1).toInt(), match.captured("int"_L1).toInt()};
        }
        return true;
    }

    bool readGem(const Section &section)
    {
        // The tags come first, so the level is on the second line.
        if (m_item.category != "Gem"_L1 || section.size() < 2
            || !section.at(1).startsWith(m_strings.gemLevel))
            return false;
        readInt(section.at(1), m_strings.gemLevel, m_item.gemLevel);
        for (const QString &line : section)
            readInt(line, m_strings.quality, m_item.quality);
        return true;
    }

    /// Quality, weapon and armour values. The quality of accessories is written
    /// as "Quality (Life Modifiers): +20%".
    bool readProperties(const Section &section)
    {
        if (section.first().startsWith(u'{'))
            return false;
        static const QRegularExpression typedQuality(uR"(^[^:(]+\(([^)]+)\): \+?(\d+)%)"_s);
        const QString qualityWord = m_strings.quality.section(u':', 0, 0);
        bool found = false;
        for (const QString &line : section) {
            if (line.startsWith(qualityWord)) {
                found = true;
                readInt(line, m_strings.quality, m_item.quality);
                if (const auto match = typedQuality.match(line); match.hasMatch()) {
                    m_item.qualityType = match.captured(1);
                    m_item.quality = match.captured(2).toInt();
                }
            }
            found |= readWeaponLine(line) | readDefenceLine(line) | line.startsWith(m_strings.charmSlots);
            if (line.startsWith(m_strings.spirit)) {
                readInt(line, m_strings.spirit, m_item.spirit);
                found = true;
            }
        }
        return found;
    }

    bool readWeaponLine(const QString &line)
    {
        Item::Weapon &weapon = m_item.weapon;
        if (const auto value = after(line, m_strings.physicalDamage)) {
            weapon.physical = averageDamage(*value);
            return true;
        }
        if (const auto value = after(line, m_strings.elementalDamage)) {
            // "27-36 (fire), 9-13 (cold), 5-82 (lightning)"
            for (const QString &part : value->split(", "_L1)) {
                const auto damage = averageDamage(part);
                if (part.endsWith("(fire)"_L1))
                    weapon.fire = damage;
                else if (part.endsWith("(cold)"_L1))
                    weapon.cold = damage;
                else if (part.endsWith("(lightning)"_L1))
                    weapon.lightning = damage;
            }
            return true;
        }
        const std::pair<const QString &, std::optional<double> &> elements[] = {
            {m_strings.fireDamage, weapon.fire},
            {m_strings.coldDamage, weapon.cold},
            {m_strings.lightningDamage, weapon.lightning},
        };
        for (const auto &[label, target] : elements) {
            if (const auto value = after(line, label)) {
                target = averageDamage(*value);
                return true;
            }
        }
        const std::pair<const QString &, std::optional<double> &> rates[] = {
            {m_strings.critChance, weapon.critChance},
            {m_strings.attackSpeed, weapon.attacksPerSecond},
            {m_strings.reloadSpeed, weapon.reloadTime},
        };
        for (const auto &[label, target] : rates) {
            if (line.startsWith(label)) {
                readReal(line, label, target);
                return true;
            }
        }
        return false;
    }

    bool readDefenceLine(const QString &line)
    {
        Item::Defences &defences = m_item.defences;
        const std::pair<const QString &, std::optional<int> &> values[] = {
            {m_strings.armour, defences.armour},
            {m_strings.evasion, defences.evasion},
            {m_strings.energyShield, defences.energyShield},
            {m_strings.runicWard, defences.runicWard},
            {m_strings.blockChance, defences.block},
        };
        for (const auto &[label, target] : values) {
            if (line.startsWith(label)) {
                readInt(line, label, target);
                return true;
            }
        }
        return false;
    }

    bool readWaystone(const Section &section)
    {
        if (m_item.category != "Map"_L1 || !section.first().startsWith(m_strings.waystoneRevives))
            return false;
        Item::Waystone waystone;
        waystone.tier = m_item.base->mapTier;
        const std::pair<const QString &, std::optional<int> &> values[] = {
            {m_strings.waystoneRevives, waystone.revives},
            {m_strings.waystonePackSize, waystone.packSize},
            {m_strings.waystoneMagicMonsters, waystone.magicMonsters},
            {m_strings.waystoneRareMonsters, waystone.rareMonsters},
            {m_strings.waystoneDropChance, waystone.dropChance},
            {m_strings.waystoneRarity, waystone.itemRarity},
            {m_strings.waystoneMonsterRarity, waystone.monsterRarity},
            {m_strings.waystoneEffectiveness, waystone.effectiveness},
        };
        for (const QString &line : section) {
            for (const auto &[label, target] : values)
                readInt(line, label, target);
        }
        m_item.waystone = waystone;
        return true;
    }

    bool readNote(const Section &section)
    {
        for (const QString &line : section) {
            if (const auto note = after(line, m_strings.priceNote)) {
                m_item.note = *note;
                return true;
            }
        }
        return false;
    }

    bool readJewelRadius(const Section &section)
    {
        return m_item.category == "Jewel"_L1 && std::ranges::any_of(section, [this](const QString &line) {
            return line.startsWith(m_strings.jewelRadius);
        });
    }

    bool readStackSize(const Section &section)
    {
        // "1,250/5,000". The separator follows the system's language.
        static const QRegularExpression noDigits(u"[^\\d/]"_s);
        auto value = after(section.first(), m_strings.stackSize);
        if (!value)
            return false;
        const QStringList parts = value->remove(noDigits).split(u'/');
        if (parts.size() == 2)
            m_item.stack = Item::StackSize{parts.at(0).toInt(), parts.at(1).toInt()};
        return true;
    }

    bool readState(const Section &section)
    {
        const QString line = section.first().trimmed();
        if (line == m_strings.corrupted || line == m_strings.unmodifiable)
            return m_item.corrupted = true;
        if (line == m_strings.twiceCorrupted)
            return m_item.corrupted = m_item.twiceCorrupted = true;
        if (line == m_strings.mirrored && section.size() == 1)
            return m_item.mirrored = true;
        if (line == m_strings.sanctified && section.size() == 1)
            return m_item.sanctified = true;
        return false;
    }

    bool readSockets(const Section &section)
    {
        const auto value = after(section.first(), m_strings.sockets);
        if (!value)
            return false;
        static const QRegularExpression socket(u"[^\\s-]"_s);
        const int count = int(value->count(socket));
        if (category::isGem(m_item.category))
            m_item.gemSockets = count;
        else
            m_item.sockets = Item::Sockets{count, usualSockets(m_item)};
        return true;
    }

    /// Trials and logbooks.
    bool readArea(const Section &section)
    {
        const bool hasLevel = std::ranges::any_of(
            section, [this](const QString &line) { return line.startsWith(m_strings.areaLevel); });
        if (!hasLevel || section.first().startsWith(u'{'))
            return false;
        const std::pair<const QString &, QString> hints[] = {
            {m_strings.ultimatumVictorious, u"Victorious"_s},
            {m_strings.ultimatumCowardly, u"Cowardly"_s},
            {m_strings.ultimatumDeadly, u"Deadly"_s},
        };
        for (const QString &line : section) {
            readInt(line, m_strings.areaLevel, m_item.areaLevel);
            readInt(line, m_strings.trialCount, m_item.trialCount);
            for (const auto &[text, hint] : hints) {
                if (line.startsWith(text))
                    m_item.ultimatumHint = hint;
            }
        }
        return true;
    }

    bool readFlaskCharges(const Section &section)
    {
        return std::ranges::any_of(section, [this](const QString &line) {
            return m_strings.flaskCharges.match(line).hasMatch();
        });
    }

    // --- Modifiers

    struct Suffix {
        QLatin1StringView text;
        ModifierType type;
    };
    static constexpr Suffix suffixes[] = {
        {" (enchant)"_L1, ModifierType::Enchant},       {" (implicit)"_L1, ModifierType::Implicit},
        {" (fractured)"_L1, ModifierType::Fractured},   {" (crafted)"_L1, ModifierType::Crafted},
        {" (rune)"_L1, ModifierType::Augment},          {" (added rune)"_L1, ModifierType::Augment},
        {" (desecrated)"_L1, ModifierType::Desecrated},
    };

    static bool isHeader(const QString &line) { return line.startsWith(u'{') && line.endsWith(u'}'); }

    /// Removes the markers at the end of the lines and gives the type they state.
    static std::optional<ModifierType> takeSuffix(QStringList &lines)
    {
        for (const Suffix &suffix : suffixes) {
            bool found = false;
            for (QString &line : lines) {
                if (line.endsWith(suffix.text)) {
                    line.chop(suffix.text.size());
                    found = true;
                }
            }
            if (found)
                return suffix.type;
        }
        return std::nullopt;
    }

    void readModifiers()
    {
        if (!m_item.rarity)
            return;
        bool anyHeader = false;
        for (qsizetype i = 0; i < m_sections.size();) {
            const Section &section = m_sections.at(i);
            const bool header = std::ranges::any_of(section, &Parse::isHeader);
            if (header)
                readDetailedSection(section);
            else if (!readMarkedSection(section)) {
                ++i;
                continue;
            }
            anyHeader |= header;
            m_sections.removeAt(i);
        }
        // Detailed descriptions may be off. Explicit modifiers then have neither
        // headers nor markers, and look like any other text.
        if (!anyHeader && m_item.rarity != Rarity::Normal && !m_item.unidentified) {
            for (const Section &section : std::as_const(m_sections))
                readPlainSection(section);
        }
    }

    void readDetailedSection(const Section &section)
    {
        std::optional<Modifier> modifier;
        QStringList lines;
        const auto finish = [&] {
            if (modifier)
                addModifier(*std::move(modifier), std::exchange(lines, {}));
            lines.clear();
        };
        for (const QString &line : section) {
            if (isHeader(line)) {
                finish();
                modifier = readHeader(line);
            } else {
                lines << line;
            }
        }
        finish();
    }

    /// Runes, enchantments and granted skills, which have no header.
    bool readMarkedSection(const Section &section)
    {
        QStringList lines = section;
        Modifier modifier;
        if (const auto type = takeSuffix(lines))
            modifier.type = *type;
        else if (section.first().startsWith(m_strings.grantsSkill))
            modifier.type = ModifierType::Skill;
        else
            return false;
        addModifier(modifier, lines);
        return true;
    }

    void readPlainSection(const Section &section)
    {
        Modifier modifier;
        modifier.type = plainType();
        const auto result = m_matching.match(section, context(modifier.type));
        // Flavour text and usage hints end up here too. They match nothing.
        if (result.stats.isEmpty())
            return;
        for (const ItemStat &stat : result.stats) {
            modifier.stats = {stat};
            m_item.modifiers << modifier;
        }
        for (const QString &line : result.unknownLines)
            m_item.unknownLines << Item::UnknownLine{line, modifier.type};
    }

    /// { Fractured Prefix Modifier "Robust" (Tier: 3) — Life, Attack — 20% Increased }
    Modifier readHeader(const QString &line) const
    {
        QStringList parts = line.sliced(1, line.size() - 2).split(QChar(0x2014));
        for (QString &part : parts)
            part = part.trimmed();

        Modifier modifier;
        modifier.type = plainType();
        for (const QString &part : parts.sliced(1)) {
            if (const auto match = m_strings.modifierIncreased.match(part); match.hasMatch())
                modifier.increase = match.captured(1).toDouble();
            else
                modifier.tags = part.split(", "_L1);
        }

        const auto match = m_strings.modifierLine.match(parts.first());
        if (!match.hasMatch())
            return modifier;
        modifier.name = match.captured("name"_L1);
        if (match.hasCaptured("tier"_L1))
            modifier.tier = match.captured("tier"_L1).toInt();
        if (match.hasCaptured("rank"_L1))
            modifier.rank = match.captured("rank"_L1).toInt();

        QString kind = match.captured("type"_L1).trimmed();
        const auto takePrefix = [&kind](const QString &prefix) {
            if (!kind.startsWith(prefix))
                return false;
            kind = kind.sliced(prefix.size()).trimmed();
            return true;
        };
        const bool fractured = takePrefix(m_strings.fracturedModifier);
        if (takePrefix(m_strings.desecratedModifier))
            modifier.type = ModifierType::Desecrated;
        else if (takePrefix(m_strings.craftedModifier))
            modifier.type = ModifierType::Crafted;
        if (fractured)
            modifier.type = ModifierType::Fractured;

        if (kind == m_strings.prefixModifier) {
            modifier.generation = Modifier::Generation::Prefix;
        } else if (kind == m_strings.suffixModifier) {
            modifier.generation = Modifier::Generation::Suffix;
        } else if (kind == m_strings.vaalUniqueModifier) {
            modifier.generation = Modifier::Generation::Mutated;
        } else if (kind == m_strings.implicitModifier) {
            modifier.type = ModifierType::Implicit;
        } else if (kind == m_strings.enchantModifier) {
            modifier.type = ModifierType::Enchant;
        } else if (kind == m_strings.corruptedModifier) {
            modifier.type = ModifierType::Enchant;
            modifier.generation = Modifier::Generation::Corrupted;
        }
        return modifier;
    }

    void addModifier(Modifier modifier, QStringList lines)
    {
        if (!lines.isEmpty()
            && (lines.first() == m_strings.veiledPrefix || lines.first() == m_strings.veiledSuffix)) {
            m_item.veiled = true;
            modifier.type = ModifierType::Veiled;
            m_item.modifiers << modifier;
            return;
        }
        if (const auto type = takeSuffix(lines); type && modifier.type == plainType())
            modifier.type = *type;

        const auto result = m_matching.match(lines, context(modifier.type));
        for (const ItemStat &stat : result.stats) {
            // Every weapon or shield of the kind grants these. They tell nothing.
            static const QStringList builtIn{u"Grants Skill: Parry"_s, u"Grants Skill: Raise Shield"_s,
                                             u"Grants Skill: Spear Throw"_s};
            if (!builtIn.contains(stat.stat->ref))
                modifier.stats << stat;
        }
        for (const QString &line : result.unknownLines)
            m_item.unknownLines << Item::UnknownLine{line, modifier.type};
        m_item.modifiers << modifier;
    }

    /// Explicit modifiers of relics are a type of their own on the trade site.
    ModifierType plainType() const
    {
        return m_item.category == "Relic"_L1 ? ModifierType::Sanctum : ModifierType::Explicit;
    }

    StatMatching::Context context(ModifierType type) const
    {
        return {type, m_item.category, m_item.rarity, m_item.base->ref};
    }

    const GameData &m_data;
    const ClientStrings &m_strings;
    const LiveTradeData *m_live;
    StatMatching m_matching;
    QList<Section> m_sections;
    QString m_itemClass;
    QString m_name;
    QString m_baseName;
    Item m_item;
};

} // namespace

Result<Item> ItemParser::parse(const QString &text) const { return Parse(m_data, m_live, text).run(); }

} // namespace ec
