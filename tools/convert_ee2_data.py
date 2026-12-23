#!/usr/bin/env python3
"""Converts the game data of Exiled Exchange 2 (MIT) to our own data pack.

    python3 -I tools/convert_ee2_data.py <ee2 checkout> data/en --commit <sha>

The input is only read as text: nothing from the checkout is executed, not even
client_strings.js. Each output file holds one JSON array with a record per line,
so that updates give readable diffs. See data/README.md for the format.
"""
import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

FORMAT = 1
ICON_PREFIX = "https://web.poecdn.com/gen/image/"
STRATEGIES = {"select", "filter", "only-type", "with-ref", "trivial-merge"}

# Strings of the game client which our parser uses, by their name in EE2.
STRINGS = """
RARITY_NORMAL RARITY_MAGIC RARITY_RARE RARITY_UNIQUE RARITY_GEM RARITY_CURRENCY RARITY_QUEST
RARITY ITEM_CLASS ITEM_LEVEL GEM_LEVEL STACK_SIZE SOCKETS QUALITY PHYSICAL_DAMAGE ELEMENTAL_DAMAGE
LIGHTNING_DAMAGE COLD_DAMAGE FIRE_DAMAGE CRIT_CHANCE ATTACK_SPEED RELOAD_SPEED BASE_SPIRIT ARMOUR EVASION
ENERGY_SHIELD RUNIC_WARD BLOCK_CHANCE CORRUPTED DOUBLE_CORRUPTED UNMODIFIABLE MIRRORED SANCTIFIED
CANNOT_USE_ITEM VEILED_PREFIX VEILED_SUFFIX PREFIX_MODIFIER SUFFIX_MODIFIER IMPLICIT_MODIFIER ENCHANT_MODIFIER
CORRUPTED_MODIFIER CRAFTED_MODIFIER FRACTURED_MODIFIER DESECRATED_MODIFIER VAAL_UNIQUE_MODIFIER UNSCALABLE_VALUE
CHARM_SLOTS PRICE_NOTE TIMELESS_RADIUS REQUIRES GRANTS_SKILL AREA_LEVEL TRIAL_COUNT ULTIMATUM_VICTORIOUS
ULTIMATUM_COWARDLY ULTIMATUM_DEADLY WAYSTONE_REVIVES WAYSTONE_PACK_SIZE WAYSTONE_MAGIC_MONSTERS
WAYSTONE_RARE_MONSTERS WAYSTONE_DROP_CHANCE WAYSTONE_RARITY WAYSTONE_MONSTER_RARITY WAYSTONE_EFFECTIVENESS
ITEM_SUPERIOR ITEM_EXCEPTIONAL MODIFIER_LINE MODIFIER_INCREASED REQUIRES_LINE UNIDENTIFIED FLASK_CHARGES
""".split()


def read_ndjson(path):
    with path.open(encoding="utf-8") as lines:
        return [json.loads(line) for line in lines if line.strip()]


def read_strings(path):
    """Reads `KEY: 'text',` and `KEY: /regex/,` lines, the only forms we need."""
    entry = re.compile(r"^  ([A-Z0-9_]+): (?:'((?:[^'\\]|\\.)*)'|/(.*)/),$")
    found = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if match := entry.match(line):
            key, text, regex = match.groups()
            found[key] = regex if regex is not None else re.sub(r"\\(.)", r"\1", text)
    missing = [key for key in STRINGS if key not in found]
    if missing:
        sys.exit(f"client_strings.js: missing {', '.join(missing)}")
    return {key: found[key] for key in STRINGS}


def convert_item(item):
    out = {"name": item["name"], "ref": item["refName"], "ns": item["namespace"]}
    icon = item.get("icon", "")
    if icon.startswith(ICON_PREFIX):
        out["icon"] = icon[len(ICON_PREFIX):]
    craftable = item.get("craftable", {})
    if craftable:
        out["category"] = craftable["category"]
    for key in ("corrupted", "uniqueOnly"):
        if craftable.get(key):
            out[key] = True
    if unique := item.get("unique"):
        out["base"] = unique["base"]
        if unique.get("fixedStats"):
            out["fixedStats"] = unique["fixedStats"]
    if tier := item.get("map", {}).get("tier"):
        out["mapTier"] = tier
    for key in ("tradeTag", "exchangeable", "tradeDisc", "disc", "armour", "augment", "tags", "w", "h"):
        if item.get(key):
            out[key] = item[key]
    return out


def convert_stat(stat):
    out = {"ref": stat["ref"], "id": stat.get("id", ""), "better": stat["better"]}
    if stat.get("dp"):
        out["decimal"] = True
    out["matchers"] = [
        {("text" if key == "string" else key): value for key, value in matcher.items() if key != "oils"}
        for matcher in stat["matchers"]
    ]
    trade = stat["trade"]
    out["trade"] = trade.get("ids") or {}
    for key in ("inverted", "option"):
        if trade.get(key):
            out[key] = True
    return out


def convert_stat_or_group(record):
    if "stats" not in record:
        return convert_stat(record)
    resolve = record["resolve"]
    if resolve["strat"] not in STRATEGIES:
        sys.exit(f"Unknown strategy: {resolve['strat']}")
    out = {"resolve": resolve["strat"], "stats": [convert_stat(stat) for stat in record["stats"]]}
    if "test" in resolve:
        out["test"] = resolve["test"]
    return out


def write(path, content):
    path.write_text(content, encoding="utf-8", newline="\n")
    return hashlib.sha256(content.encode()).hexdigest()


def dump(value):
    return json.dumps(value, ensure_ascii=False, separators=(",", ":"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("target", type=Path)
    parser.add_argument("--language", default="en")
    parser.add_argument("--commit", required=True, help="commit of the checkout, for the record")
    parser.add_argument("--trade-stats", type=Path,
                        help="saved answer of /api/trade2/data/stats, to report coverage")
    args = parser.parse_args()

    base = args.source / "renderer/public/data" / args.language
    source_items = read_ndjson(base / "items.ndjson")
    # Some uniques have no name in the source. Nothing could ever match them.
    items = [convert_item(item) for item in source_items if item.get("name") and item.get("refName")]
    if skipped := len(source_items) - len(items):
        print(f"Skipped {skipped} items without a name")
    stats = [convert_stat_or_group(record) for record in read_ndjson(base / "stats.ndjson")]
    strings = read_strings(base / "client_strings.js")

    args.target.mkdir(parents=True, exist_ok=True)
    files = {}
    for name, records in (("items.json", items), ("stats.json", stats)):
        content = "[\n" + ",\n".join(map(dump, records)) + "\n]\n"
        files[name] = {"sha256": write(args.target / name, content), "records": len(records)}
    content = json.dumps(strings, ensure_ascii=False, indent=1) + "\n"
    files["strings.json"] = {"sha256": write(args.target / "strings.json", content), "records": len(strings)}
    write(args.target / "manifest.json", json.dumps({
        "format": FORMAT,
        "language": args.language,
        "source": {"project": "https://github.com/Kvan7/Exiled-Exchange-2", "commit": args.commit, "license": "MIT"},
        "files": files,
    }, indent=1) + "\n")
    print(f"{len(items)} items, {len(stats)} stats and groups, {len(strings)} strings")

    if args.trade_stats:
        ours = {i for r in stats for s in r.get("stats", [r]) for ids in s["trade"].values() for i in ids}
        live = {entry["id"].split("|")[0] for group in json.loads(args.trade_stats.read_text())["result"]
                for entry in group["entries"]}
        print(f"Trade stat ids: {len(live)} known to the site, {len(live - ours)} missing from the pack")


if __name__ == "__main__":
    main()
