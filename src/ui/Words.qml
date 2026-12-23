pragma Singleton

import QtQuick

// The words for the keys that come from the application, and for times.
QtObject {
    function preset(key: string): string {
        switch (key) {
        case "pseudo": return qsTr("By effect");
        case "baseItem": return qsTr("As a base");
        case "exact": return qsTr("Same item");
        }
        return key;
    }
    function itemState(key: string): string {
        switch (key) {
        case "unidentified": return qsTr("Unidentified");
        case "corrupted": return qsTr("Corrupted");
        case "twiceCorrupted": return qsTr("Twice corrupted");
        case "mirrored": return qsTr("Mirrored");
        case "sanctified": return qsTr("Sanctified");
        case "fractured": return qsTr("Fractured");
        }
        return key;
    }
    // `state` is yes, no or any.
    function flag(key: string, state: string): string {
        const no = state === "no";
        switch (key) {
        case "corrupted": return no ? qsTr("Not corrupted") : itemState(key);
        case "twiceCorrupted": return no ? qsTr("Not twice corrupted") : itemState(key);
        case "mirrored": return no ? qsTr("Not mirrored") : itemState(key);
        case "sanctified": return no ? qsTr("Not sanctified") : itemState(key);
        case "fractured": return no ? qsTr("Not fractured") : itemState(key);
        case "identified": return no ? qsTr("Unidentified") : qsTr("Identified");
        }
        return key;
    }
    function number(key: string): string {
        switch (key) {
        case "itemLevel": return qsTr("Item level");
        case "requiredLevel": return qsTr("Required level up to");
        case "mapTier": return qsTr("Tier");
        case "areaLevel": return qsTr("Area level");
        case "gemLevel": return qsTr("Gem level");
        case "gemSockets": return qsTr("Support sockets");
        case "quality": return qsTr("Quality");
        case "augmentSockets": return qsTr("Sockets");
        case "unidentifiedTier": return qsTr("Unidentified tier");
        case "unrevealedModifiers": return qsTr("Unrevealed");
        case "stackSize": return qsTr("Minimum stock");
        }
        return key;
    }
    function tag(key: string): string {
        switch (key) {
        case "pseudo": return qsTr("total");
        case "explicit": return qsTr("explicit");
        case "implicit": return qsTr("implicit");
        case "crafted": return qsTr("crafted");
        case "enchant": return qsTr("enchantment");
        case "corrupted": return qsTr("from corruption");
        case "fractured": return qsTr("fractured");
        case "augment": return qsTr("augment");
        case "sanctum": return qsTr("sanctum");
        case "desecrated": return qsTr("desecrated");
        case "skill": return qsTr("skill");
        case "variant": return qsTr("variant");
        case "mutated": return qsTr("mutated");
        }
        return key;
    }
    // Why a filter is usually of no use.
    function hidden(key: string): string {
        switch (key) {
        case "constantRoll": return qsTr("the same on every copy");
        case "emptyModifier": return qsTr("for items with one free modifier");
        case "crafting": return qsTr("only to sell it as a base");
        case "lowSkillLevel": return qsTr("rarely adds value at this level");
        case "minorDamage": return qsTr("not the main damage");
        case "lowItemLevel": return qsTr("the item level is low for crafting");
        case "waystone": return qsTr("rarely matters on a waystone");
        case "partOfTotal": return qsTr("part of a total");
        case "augmentOnly": return qsTr("only from augments");
        }
        return key;
    }
    function choice(key: string): string {
        switch (key) {
        case "any": return qsTr("Any");
        case "fire": return qsTr("Fire");
        case "cold": return qsTr("Cold");
        case "lightning": return qsTr("Lightning");
        case "prefix": return qsTr("Prefix");
        case "suffix": return qsTr("Suffix");
        }
        return key;
    }
    function affix(key: string): string {
        switch (key) {
        case "prefix": return qsTr("Prefix");
        case "suffix": return qsTr("Suffix");
        case "both": return qsTr("Pre+Suf");
        }
        return "";
    }
    // Short, for beside a modifier that is neither prefix nor suffix.
    function modifierGroup(key: string): string {
        switch (key) {
        case "implicit": return qsTr("Implicit");
        case "enchant": return qsTr("Enchant");
        case "rune": return qsTr("Augment");
        }
        return "";
    }
    function error(code: string): string {
        switch (code) {
        case "network.timeout": return qsTr("The trade site took too long to answer.");
        case "network.failed": return qsTr("No connection to the trade site.");
        case "trade.rateLimited": return qsTr("The trade site allows no more searches for a moment.");
        case "trade.blocked": return qsTr("The trade site wants to check that you are human. Open it in your browser.");
        case "trade.unavailable": return qsTr("The trade site is down, perhaps for maintenance.");
        case "trade.tooComplex": return qsTr("The search is too complex for the trade site. Turn off some filters.");
        case "trade.refused": return qsTr("The trade site refused the search.");
        case "trade.badAnswer": return qsTr("The trade site sent something unexpected. It may have changed.");
        case "item.notAnItem": return qsTr("This is no item text in English.");
        case "item.unknown": return qsTr("This item is not known yet.");
        case "data.missing": return qsTr("The item data is missing or damaged. Install the application again.");
        }
        return code;
    }
    function status(key: string): string {
        switch (key) {
        case "securable": return qsTr("Instant buyout");
        case "available": return qsTr("Instant or online");
        case "online": return qsTr("Online");
        case "any": return qsTr("Also offline");
        }
        return key;
    }
    function currency(key: string): string {
        switch (key) {
        case "": return qsTr("Any currency");
        case "exalted": return qsTr("Exalted");
        case "divine": return qsTr("Divine");
        case "chaos": return qsTr("Chaos");
        case "exalted_divine": return qsTr("Exalted or divine");
        }
        return key;
    }
    function listed(key: string): string {
        switch (key) {
        case "": return qsTr("Any time");
        case "1day": return qsTr("1 day");
        case "3days": return qsTr("3 days");
        case "1week": return qsTr("1 week");
        case "2weeks": return qsTr("2 weeks");
        case "1month": return qsTr("1 month");
        case "2months": return qsTr("2 months");
        }
        return key;
    }
    function ago(time: date): string {
        const minutes = (Date.now() - time.getTime()) / 60000;
        if (isNaN(minutes))
            return "";
        if (minutes < 1)
            return qsTr("now");
        if (minutes < 60)
            return qsTr("%1 min").arg(Math.floor(minutes));
        if (minutes < 60 * 24)
            return qsTr("%1 h").arg(Math.floor(minutes / 60));
        return qsTr("%1 d").arg(Math.floor(minutes / 60 / 24));
    }
}
