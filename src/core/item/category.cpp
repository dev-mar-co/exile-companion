#include "core/item/category.h"

#include <QHash>
#include <QSet>

using namespace Qt::StringLiterals;

namespace ec::category {
namespace {

using Set = QSet<QStringView>;

const Set &shields()
{
    static const Set set{u"Shield", u"Focus", u"Buckler", u"Targe", u"CrestShield", u"Tower Shield"};
    return set;
}
const Set &casterWeapons()
{
    static const Set set{u"Wand", u"Staff", u"Sceptre"};
    return set;
}
const Set &oneHandedMelee()
{
    static const Set set{u"One Hand Axe", u"One Hand Mace", u"One Hand Sword", u"Claw",
                         u"Dagger",       u"Spear",         u"Flail"};
    return set;
}
const Set &twoHanded()
{
    static const Set set{u"Two Hand Axe", u"Two Hand Mace", u"Two Hand Sword", u"Warstaff",
                         u"Talisman",     u"Bow",           u"Crossbow"};
    return set;
}

} // namespace

bool isShield(QStringView category) { return shields().contains(category); }

bool isArmour(QStringView category)
{
    static const Set set{u"Body Armour", u"Boots", u"Gloves", u"Helmet"};
    return set.contains(category) || isShield(category);
}

bool isMartialWeapon(QStringView category)
{
    return oneHandedMelee().contains(category) || twoHanded().contains(category);
}

bool isCasterWeapon(QStringView category) { return casterWeapons().contains(category); }

bool isWeapon(QStringView category)
{
    return isMartialWeapon(category) || isCasterWeapon(category) || category == u"Trap"
        || category == u"Fishing Rod";
}

bool isAccessory(QStringView category)
{
    return category == u"Amulet" || category == u"Belt" || category == u"Ring";
}

bool isGem(QStringView category)
{
    static const Set set{u"Gem", u"Active Skill Gem", u"Support Skill Gem", u"MetaSkillGem"};
    return set.contains(category);
}

int usualSockets(QStringView category, const QString &itemRef)
{
    static const QHash<QString, int> exceptions{
        {u"Atziri's Splendour"_s, 6}, {u"Runeseeker's Call"_s, 5},      {u"Greymake"_s, 4},
        {u"Morior Invictus"_s, 4},    {u"The Bringer of Rain"_s, 4},    {u"Serle's Grit"_s, 3},
        {u"Darkness Enthroned"_s, 2}, {u"Mahuxotl's Machination"_s, 2}, {u"Grasping Ring"_s, 1},
        {u"Corona Amulet"_s, 1},      {u"Stalking Belt"_s, 1},
    };
    if (const auto it = exceptions.constFind(itemRef); it != exceptions.cend())
        return *it;
    if (category == u"Body Armour" || category == u"Staff" || twoHanded().contains(category))
        return 2;
    return isArmour(category) || isWeapon(category) ? 1 : 0;
}

int maxUsefulItemLevel(QStringView category)
{
    if (category == u"Jewel" || category == u"Map" || category == u"TowerAugment")
        return 0;
    if (category == u"Relic")
        return 80;
    return category == u"Wand" || category == u"Staff" ? 81 : 82;
}

QString tradeCategory(QStringView category)
{
    static const QHash<QStringView, QString> ids{
        {u"Map", u"map"_s},                       {u"MapFragment", u"map.fragment"_s},
        {u"TowerAugment", u"map.tablet"_s},       {u"Relic", u"sanctum.relic"_s},
        {u"Amulet", u"accessory.amulet"_s},       {u"Belt", u"accessory.belt"_s},
        {u"Ring", u"accessory.ring"_s},           {u"Body Armour", u"armour.chest"_s},
        {u"Boots", u"armour.boots"_s},            {u"Gloves", u"armour.gloves"_s},
        {u"Helmet", u"armour.helmet"_s},          {u"Quiver", u"armour.quiver"_s},
        {u"Shield", u"armour.shield"_s},          {u"Targe", u"armour.shield"_s},
        {u"Tower Shield", u"armour.shield"_s},    {u"CrestShield", u"armour.shield"_s},
        {u"Focus", u"armour.focus"_s},            {u"Buckler", u"armour.buckler"_s},
        {u"Bow", u"weapon.bow"_s},                {u"Crossbow", u"weapon.crossbow"_s},
        {u"Claw", u"weapon.claw"_s},              {u"Dagger", u"weapon.dagger"_s},
        {u"Spear", u"weapon.spear"_s},            {u"Flail", u"weapon.flail"_s},
        {u"Sceptre", u"weapon.sceptre"_s},        {u"Staff", u"weapon.staff"_s},
        {u"Wand", u"weapon.wand"_s},              {u"Warstaff", u"weapon.warstaff"_s},
        {u"Talisman", u"weapon.talisman"_s},      {u"Trap", u"weapon.trap"_s},
        {u"Fishing Rod", u"weapon.rod"_s},        {u"One Hand Axe", u"weapon.oneaxe"_s},
        {u"One Hand Mace", u"weapon.onemace"_s},  {u"One Hand Sword", u"weapon.onesword"_s},
        {u"Two Hand Axe", u"weapon.twoaxe"_s},    {u"Two Hand Mace", u"weapon.twomace"_s},
        {u"Two Hand Sword", u"weapon.twosword"_s}, {u"Jewel", u"jewel"_s},
        {u"Flask", u"flask"_s},                   {u"Charm", u"flask.charm"_s},
    };
    return ids.value(category);
}

QString fromItemClass(QStringView itemClass)
{
    static const QHash<QStringView, QString> classes{
        {u"Amulets", u"Amulet"_s},         {u"Belts", u"Belt"_s},
        {u"Rings", u"Ring"_s},             {u"Body Armours", u"Body Armour"_s},
        {u"Boots", u"Boots"_s},            {u"Gloves", u"Gloves"_s},
        {u"Helmets", u"Helmet"_s},         {u"Shields", u"Shield"_s},
        {u"Bucklers", u"Buckler"_s},       {u"Foci", u"Focus"_s},
        {u"Targes", u"Targe"_s},           {u"Crest Shields", u"CrestShield"_s},
        {u"Quivers", u"Quiver"_s},         {u"Bows", u"Bow"_s},
        {u"Crossbows", u"Crossbow"_s},     {u"Claws", u"Claw"_s},
        {u"Daggers", u"Dagger"_s},         {u"Flails", u"Flail"_s},
        {u"Spears", u"Spear"_s},           {u"Quarterstaves", u"Warstaff"_s},
        {u"Staves", u"Staff"_s},           {u"Wands", u"Wand"_s},
        {u"Sceptres", u"Sceptre"_s},       {u"Talismans", u"Talisman"_s},
        {u"One Hand Axes", u"One Hand Axe"_s},   {u"Two Hand Axes", u"Two Hand Axe"_s},
        {u"One Hand Maces", u"One Hand Mace"_s}, {u"Two Hand Maces", u"Two Hand Mace"_s},
        {u"One Hand Swords", u"One Hand Sword"_s}, {u"Two Hand Swords", u"Two Hand Sword"_s},
        {u"Jewels", u"Jewel"_s},           {u"Charms", u"Charm"_s},
        {u"Relics", u"Relic"_s},           {u"Tablet", u"TowerAugment"_s},
        {u"Waystones", u"Map"_s},
    };
    return classes.value(itemClass);
}

} // namespace ec::category
