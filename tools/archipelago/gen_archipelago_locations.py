#!/usr/bin/env python3
"""Bake the Archipelago location table, level table and progression item list.

Outputs:
  src/engine/archipelago/ArchipelagoLocations.inc   every location, as ArchipelagoClient.cpp reads it
  src/engine/archipelago/ArchipelagoLevels.inc      the randomizable levels in id-slot order
  assets/archipelago/archipelago_locations.json                          game-agnostic copy
  assets/archipelago/archipelago_items.json                              progression items appended

Every chest, barrel, runestone, legend item and gargoyle key of every level is one location. A chest is an
itemInstances record of assets/unpacked/LEVELS/LEVEL<name>/world.json whose itemInfos record has
type 2 (container) and subtype != 43 (barrel), exactly the rule Chests::bind uses; a barrel is the
same record type with subtype 43. A runestone is a type-1 (powerup) record with subtype 10 and a
legend item a type-1 record with subtype 13 (its value is the boss realm). A gargoyle key is a
type-1 record with subtype 16 (its value is the statue: 0 serpent, 1 eagle, 2 lion). Level titles
and order
come from assets/unpacked/wdata/<REALM>.json (the unpacked game data), not from any derived
inventory file.

Two more kinds are not world.json instances:
  beat level      one per randomizable level, id = the level's last existing id + 1 (or the
                  first id of its block when it has none).
  crystal type    one per crystal gate 2 to 8, placed in the realm that holds the most crystals
                  of that type across its levels (the tower and Test levels do not count), ids
                  starting LEVEL_STRIDE above the first id of the last randomizable level.
                  Gate 1 (the Town's 15 crystals, found only in the tower) has no location.
  mirror shard    one per tower order 1 to 10 (the vanilla boss shards), named "<Realm> - Mirror
                  Shard" after the boss's realm and tied to that realm's boss level (the one
                  level whose record names a boss). Ids follow the crystal-type block.

The Test, Secret and Tower realms are never randomized: they produce no rows, but their level
slots still count so no other id moves.

Row layout (matches ArchipelagoClient.h LocationInfo):
    name            "<realm name> - <level title> - <Chest n|Barrel n|Runestone|Legend|Beat
                    Level|Gargoyle Key n|Gargoyle n>" or "<unlocked realm> - Crystal Complete", named after
                    the realm the crystal gate opens (its "realm" is where those crystals are found).
    archipelagoId   level k (0-based, in REALM_ORDER) starts at k * 500 + 1. Within a level the ids
                    run in order: chests, barrels, the runestone, the legend, the beat level,
                    then the gargoyle keys, then the gargoyle mini-bosses (a placed gargoyle that carries no
                    pickup, so it leaves its own key; id = beat level + floor keys + n). Gargoyle keys were added after the beat-level ids
                    were fixed, so they follow the beat level; no earlier id moved.
    instanceId      the location's index in the level's itemInstances; -1 for beat level and
                    crystal type.
    level           the level's folder name, e.g. "LEVELG1"; empty for crystal locations (the
                    JSON copy holds the level title instead, and "None" for crystal locations).
    realm           the wdata file the level is listed in, without extension, e.g. "TOWN".
    minPlayers      the instance's minPlayers; 0 for beat level and crystal type.
    type            1 chest, 2 barrel, 3 runestone, 4 legend item, 5 beat level, 6 crystal type,
                    7 gargoyle key, 8 mirror shard, 9 gargoyle mini-boss.

The JSON copy of every location carries one uniform shape - name, id, realm, level, minPlayers,
type - so `type` alone tells chest (1) from barrel (2) and the rest; it never adds per-kind fields
such as "chest", "barrel", "gargoyleKey" or "gargoyle".

Usage: python tools/archipelago/gen_archipelago_locations.py
"""

from __future__ import annotations

import json
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
UNPACKED = ROOT / "assets" / "unpacked"
OUTPUT = ROOT / "src" / "engine" / "archipelago" / "ArchipelagoLocations.inc"
LEVELS_OUTPUT = ROOT / "src" / "engine" / "archipelago" / "ArchipelagoLevels.inc"
EXPORT_DIR = ROOT / "assets" / "archipelago"
# Game-agnostic copies for the Archipelago world: no instance ids and no level codes.
JSON_OUTPUT = EXPORT_DIR / "archipelago_locations.json"
ITEMS_JSON_OUTPUT = EXPORT_DIR / "archipelago_items.json"

# Realm order is part of the id scheme: never reorder, only append.
REALM_ORDER = ("TOWN", "MOUNT", "CASTLE", "SKY", "FOREST", "DESERT", "ICE", "DREAM", "TEMPLE",
               "HELL", "BATTLE", "SECRET", "TOWER", "TEST")
# Human-readable realm names (the game's own: HELL is the Underworld, BATTLE the Battlefield).
REALM_NAMES = {"TOWN": "Town", "MOUNT": "Mountain", "CASTLE": "Castle", "SKY": "Sky",
               "FOREST": "Forest", "DESERT": "Desert", "ICE": "Ice", "DREAM": "Dream",
               "TEMPLE": "Temple", "HELL": "Underworld", "BATTLE": "Battlefield",
               "SECRET": "Secret", "TOWER": "Tower", "TEST": "Test"}
EXCLUDED_REALMS = ("SECRET", "TOWER", "TEST")
LEVEL_STRIDE = 500
CONTAINER_TYPE = 2
BARREL_SUBTYPE = 43
POWERUP_TYPE = 1
RUNESTONE_SUBTYPE = 10
LEGEND_SUBTYPE = 13
CRYSTAL_SUBTYPE = 15
GARGOYLE_SUBTYPE = 16
TYPE_CHEST = 1
TYPE_BARREL = 2
TYPE_RUNESTONE = 3
TYPE_LEGEND = 4
TYPE_BEAT = 5
TYPE_CRYSTALS = 6
TYPE_GARGOYLE = 7
TYPE_SHARD = 8
TYPE_GARGOYLE_BOSS = 9
PLACED_ENEMY_TYPE = 4
GARGOYLE_ENEMY_NAME = "GAR"
# OpponentPlacements: a great one carries the nearest untaken pickup within two along the ground
# and under three up or down (kCarryReach, kCarryRise) whose minPlayers is at most one.
CARRY_REACH = 2.0
CARRY_RISE = 3.0
# A gargoyle key record's value -> the statue it counts toward (Relics::gargoylePieces order).
GARGOYLE_KINDS = ("Serpent", "Eagle", "Lion")
# Id order within a level, and the wording of each kind.
KIND_ORDER = (TYPE_CHEST, TYPE_BARREL, TYPE_RUNESTONE, TYPE_LEGEND)
KIND_WORDS = {TYPE_CHEST: "Chest", TYPE_BARREL: "Barrel", TYPE_RUNESTONE: "Runestone",
              TYPE_LEGEND: "Legend"}
KIND_PLURALS = {TYPE_CHEST: "chests", TYPE_BARREL: "barrels", TYPE_RUNESTONE: "runestone(s)",
                TYPE_LEGEND: "legend(s)"}
NUMBERED_KINDS = (TYPE_CHEST, TYPE_BARREL)
# PlacedItems::kCrystalRealms: a crystal record's value -> the crystal gate it counts toward.
CRYSTAL_GATE_BY_VALUE = (4, 2, 6, 5, 1, 7, 8, 3, 10, 5, 2, 5, 10, 15)
CRYSTAL_GATES = tuple(range(2, 9))
# Progression items (ids append after the chest items, which end at 1083).
FIRST_PROGRESSION_ITEM_ID = 1084
PROGRESSION_RECORD = "APPLE"
PROGRESSION_PRIORITY = 2  # progression
SHARD_REALMS = ("Town", "Mountain", "Castle", "Sky", "Forest", "Desert", "Ice", "Dream", "Temple",
                "Underworld")  # the tower's order, bit 1 to 10
# The realm data file of each shard realm, in the same order as SHARD_REALMS.
SHARD_REALM_FILES = ("TOWN", "MOUNT", "CASTLE", "SKY", "FOREST", "DESERT", "ICE", "DREAM",
                     "TEMPLE", "HELL")
NO_BOSS = -1  # a level record's bossType when the level has no boss
GATE_REALMS = ("Town", "Mountain", "Castle", "Sky", "Forest", "Desert", "Ice", "Dream")  # gate 1 to 8
LEVEL_UNLOCK_BASE_ID = FIRST_PROGRESSION_ITEM_ID + len(SHARD_REALMS) + len(GATE_REALMS)
EXPECTED_LEVELS = 51
NO_LEVEL = "None"  # the exported "level" of a location that belongs to no level


def levels_in_order() -> list[tuple[str, int, int, str, str]]:
    """(realm file, realm id, place in realm, level name such as "G1", on-screen title) in id order."""
    result: list[tuple[str, int, int, str, str]] = []
    for realm in REALM_ORDER:
        data = json.loads((UNPACKED / "wdata" / f"{realm}.json").read_text(encoding="utf-8"))
        for index, lv in enumerate(data["levels"]):
            result.append((realm, int(data["realm"]), index, lv["name"], lv["title"]))
    return result


def is_kind(item_type: int, subtype: int, kind: int) -> bool:
    """Whether an itemInfos record (type, subtype) is a location of `kind` (TYPE_*)."""
    if kind == TYPE_CHEST:
        return item_type == CONTAINER_TYPE and subtype != BARREL_SUBTYPE
    if kind == TYPE_BARREL:
        return item_type == CONTAINER_TYPE and subtype == BARREL_SUBTYPE
    if kind == TYPE_RUNESTONE:
        return item_type == POWERUP_TYPE and subtype == RUNESTONE_SUBTYPE
    if kind == TYPE_LEGEND:
        return item_type == POWERUP_TYPE and subtype == LEGEND_SUBTYPE
    raise ValueError(f"unknown location kind {kind}")


def load_world(level: str) -> dict:
    return json.loads((UNPACKED / "LEVELS" / f"LEVEL{level}" / "world.json")
                      .read_text(encoding="utf-8"))


def instances_of(world: dict, kind: int) -> list[tuple[int, int]]:
    """(instance index, minPlayers) of every location of `kind` (TYPE_*) in a loaded world.json."""
    infos = world["itemInfos"]
    found = []
    for index, instance in enumerate(world["itemInstances"]):
        info = instance.get("info", -1)
        if not 0 <= info < len(infos):
            continue
        if is_kind(infos[info]["type"], infos[info]["subtype"], kind):
            found.append((index, int(instance.get("minPlayers", 0))))
    return found


def gargoyle_keys(world: dict) -> list[tuple[int, int, str]]:
    """(instance index, minPlayers, statue) of every gargoyle key a loaded world.json places."""
    infos = world["itemInfos"]
    found = []
    for index, instance in enumerate(world["itemInstances"]):
        info = instance.get("info", -1)
        if not 0 <= info < len(infos):
            continue
        record = infos[info]
        if record["type"] != POWERUP_TYPE or record["subtype"] != GARGOYLE_SUBTYPE:
            continue
        value = int(record.get("value", -1))
        if not 0 <= value < len(GARGOYLE_KINDS):
            sys.exit(f"gargoyle key {record['name']} has unknown statue value {value}")
        found.append((index, int(instance.get("minPlayers", 0)), GARGOYLE_KINDS[value]))
    return found


def gargoyle_bosses(world: dict) -> list[tuple[int, int]]:
    """(instance index, minPlayers) of every placed gargoyle that carries no pickup.

    Such a gargoyle leaves the key of its own form when it dies, so it is a location. A gargoyle
    standing on a pickup carries that pickup instead (OpponentPlacements::load) and is not one.
    """
    infos = world["itemInfos"]
    instances = world["itemInstances"]

    def record(instance: dict) -> dict | None:
        info = instance.get("info", -1)
        return infos[info] if 0 <= info < len(infos) else None

    pickups = [instance for instance in instances
               if (record(instance) or {}).get("type") == POWERUP_TYPE
               and int(instance.get("minPlayers", 0)) <= 1]
    found = []
    for index, instance in enumerate(instances):
        info = record(instance)
        if (info is None or info["type"] != PLACED_ENEMY_TYPE
                or info["name"].upper() != GARGOYLE_ENEMY_NAME):
            continue
        x, y, z = instance["position"]
        carries = any(math.hypot(p["position"][0] - x, p["position"][2] - z) < CARRY_REACH
                      and abs(p["position"][1] - y) < CARRY_RISE for p in pickups)
        if not carries:
            found.append((index, int(instance.get("minPlayers", 0))))
    return found


def crystal_counts(world: dict) -> dict[int, int]:
    """How many crystals of each gate a loaded world.json places (PlacedItems::Item::realm's rule)."""
    infos = world["itemInfos"]
    counts: dict[int, int] = {}
    for instance in world["itemInstances"]:
        info = instance.get("info", -1)
        if not 0 <= info < len(infos):
            continue
        record = infos[info]
        value = int(record.get("value", -1))
        if (record["type"] == POWERUP_TYPE and record["subtype"] == CRYSTAL_SUBTYPE
                and 0 <= value < len(CRYSTAL_GATE_BY_VALUE)):
            gate = CRYSTAL_GATE_BY_VALUE[value]
            counts[gate] = counts.get(gate, 0) + 1
    return counts


def crystal_realm(gate: int, totals: dict[str, int]) -> str:
    """The realm holding the most crystals of `gate`; it must be unique."""
    if not totals:
        sys.exit(f"no realm holds crystals of gate {gate}")
    best = max(totals.values())
    winners = [realm for realm, count in totals.items() if count == best]
    if len(winners) != 1:
        sys.exit(f"gate {gate}: realms {winners} tie with {best} crystals")
    return winners[0]


def boss_level(realm: str, wdata: dict) -> tuple[str, str]:
    """(level name such as "G5", on-screen title) of the realm's one level whose record names a boss."""
    bosses = [(lv["name"], lv["title"]) for lv in wdata["levels"]
              if int(lv["bossType"]) != NO_BOSS]
    if len(bosses) != 1:
        sys.exit(f"realm {realm} has {len(bosses)} boss levels; expected exactly one")
    return bosses[0]


def add_location(rows: list[str], entries: list[dict], names: set[str], *, name: str,
                 location_id: int, instance: int, level_code: str, min_players: int, realm: str,
                 title: str, kind: int) -> None:
    """Appends one location to the .inc rows and the JSON entries, refusing duplicate names."""
    for text in (name, level_code, realm):
        if '"' in text or '\\' in text:
            sys.exit(f"cannot write {text!r} into a C string literal")
    if name in names:
        sys.exit(f"duplicate location name {name}")
    names.add(name)
    # The JSON copy carries one uniform shape for every location; `type` alone distinguishes
    # the kinds (1 chest, 2 barrel, ...), so the per-kind fields never reach the entry.
    entry = {"name": name, "id": location_id, "realm": REALM_NAMES[realm], "level": title,
             "minPlayers": min_players, "type": kind}
    entries.append(entry)
    rows.append(f'    {{"{name}", {{"{name}", {location_id}, {instance}, "{level_code}", '
                f'{min_players}, "{realm}", {kind}}}}},')


def add_shard_locations(rows: list[str], entries: list[dict], names: set[str],
                        first_id: int) -> None:
    """One mirror shard location per tower order 1 to 10, ids from `first_id` in tower order."""
    for order, realm in enumerate(SHARD_REALM_FILES, start=1):
        path = UNPACKED / "wdata" / f"{realm}.json"
        level, title = boss_level(realm, json.loads(path.read_text(encoding="utf-8")))
        add_location(rows, entries, names, name=f"{REALM_NAMES[realm]} - Mirror Shard",
                     location_id=first_id + order - 1, instance=-1,
                     level_code=f"LEVEL{level}", min_players=0, realm=realm, title=title,
                     kind=TYPE_SHARD)


def progression_items(level_rows: list[dict]) -> list[dict]:
    """One item per shard realm, per gate realm and per randomizable level, in id order."""
    names = [(f"Mirror Shard - {realm}", "Mirror Shard") for realm in SHARD_REALMS]
    names += [(f"{realm} Realm Unlock", "Realm Unlock") for realm in GATE_REALMS]
    names += [(row["unlockName"], "Level Unlock") for row in level_rows]
    return [{"name": name, "id": FIRST_PROGRESSION_ITEM_ID + offset,
             "priority": PROGRESSION_PRIORITY, "category": category,
             "recordName": PROGRESSION_RECORD}
            for offset, (name, category) in enumerate(names)]


def write_items_json(level_rows: list[dict]) -> None:
    """Keeps the chest items and replaces everything from id 1084 with the progression items."""
    data = json.loads(ITEMS_JSON_OUTPUT.read_text(encoding="utf-8"))
    kept = [item for item in data["items"] if item["id"] < FIRST_PROGRESSION_ITEM_ID]
    data["items"] = kept + progression_items(level_rows)
    ITEMS_JSON_OUTPUT.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8",
                                 newline="\n")


def main() -> None:
    rows: list[str] = []
    entries: list[dict] = []
    level_rows: list[dict] = []
    names: set[str] = set()
    totals: dict[int, dict[str, int]] = {gate: {} for gate in CRYSTAL_GATES}
    last_start = 0
    for slot, (realm, realm_id, index, level, title) in enumerate(levels_in_order()):
        if realm in EXCLUDED_REALMS:
            continue  # the slot still counts, so the ids of the levels after it never move
        world = load_world(level)
        groups = [(kind, instances_of(world, kind)) for kind in KIND_ORDER]
        total = sum(len(found) for _, found in groups)
        keys = gargoyle_keys(world)
        bosses = gargoyle_bosses(world)
        used = total + 1 + len(keys) + len(bosses)  # + 1: the beat level
        if used > LEVEL_STRIDE:
            sys.exit(f"{level} has {used} locations; the id stride is {LEVEL_STRIDE}")
        start = slot * LEVEL_STRIDE + 1
        last_start = start
        counts = ", ".join(f"{len(found)} {KIND_PLURALS[kind]}" for kind, found in groups)
        rows.append(f"    // {level} {title}: {counts}, beat level {start + total}, "
                    f"{len(keys)} gargoyle key(s), {len(bosses)} gargoyle boss(es), ids from {start}")
        offset = 0  # each group continues right after the previous one
        for kind, found in groups:
            word = KIND_WORDS[kind]
            for number, (instance, min_players) in enumerate(found, start=1):
                suffix = f" {number}" if kind in NUMBERED_KINDS else ""
                if not suffix and number > 1:
                    sys.exit(f"{level} has more than one {word.lower()}")
                add_location(rows, entries, names,
                             name=f"{REALM_NAMES[realm]} - {title} - {word}{suffix}",
                             location_id=start + offset + number - 1, instance=instance,
                             level_code=f"LEVEL{level}", min_players=min_players, realm=realm,
                             title=title, kind=kind)
            offset += len(found)
        beat_id = start + total
        add_location(rows, entries, names,
                     name=f"{REALM_NAMES[realm]} - {title} - Beat Level",
                     location_id=beat_id, instance=-1, level_code=f"LEVEL{level}",
                     min_players=0, realm=realm, title=title, kind=TYPE_BEAT)
        for number, (instance, min_players, _statue) in enumerate(keys, start=1):
            add_location(rows, entries, names,
                         name=f"{REALM_NAMES[realm]} - {title} - Gargoyle Key {number}",
                         location_id=beat_id + number, instance=instance,
                         level_code=f"LEVEL{level}", min_players=min_players, realm=realm,
                         title=title, kind=TYPE_GARGOYLE)
        for number, (instance, min_players) in enumerate(bosses, start=1):
            add_location(rows, entries, names,
                         name=f"{REALM_NAMES[realm]} - {title} - Gargoyle {number}",
                         location_id=beat_id + len(keys) + number, instance=instance,
                         level_code=f"LEVEL{level}", min_players=min_players, realm=realm,
                         title=title, kind=TYPE_GARGOYLE_BOSS)
        level_rows.append({"realmId": realm_id, "index": index, "level": f"LEVEL{level}",
                           "unlockName": f"{REALM_NAMES[realm]} - {title} Unlock",
                           "beatId": beat_id,
                           "unlockId": LEVEL_UNLOCK_BASE_ID + len(level_rows)})
        for gate, count in crystal_counts(world).items():
            if gate in totals:
                totals[gate][realm] = totals[gate].get(realm, 0) + count
    if len(level_rows) != EXPECTED_LEVELS:
        sys.exit(f"expected {EXPECTED_LEVELS} randomizable levels, found {len(level_rows)}")
    crystal_base = last_start + LEVEL_STRIDE
    for gate in CRYSTAL_GATES:
        realm = crystal_realm(gate, totals[gate])
        add_location(rows, entries, names,
                     name=f"{GATE_REALMS[gate - 1]} - Crystal Complete",
                     location_id=crystal_base + gate - CRYSTAL_GATES[0], instance=-1,
                     level_code="", min_players=0, realm=realm, title=NO_LEVEL,
                     kind=TYPE_CRYSTALS)
    add_shard_locations(rows, entries, names, crystal_base + len(CRYSTAL_GATES))
    OUTPUT.write_text(
        "// Generated by tools/archipelago/gen_archipelago_locations.py from assets/unpacked - do not edit "
        "by hand.\n// Row: {name, {name, archipelagoId, localGameInstanceId, level, minPlayers, "
        "realm, type}}; type 1 = chest, 2 = barrel, 3 = runestone, 4 = legend, 5 = beat level, "
        "6 = crystal type, 7 = gargoyle key, 8 = mirror shard, 9 = gargoyle mini-boss.\n"
        "// clang-format off\n" + "\n".join(rows) + "\n// clang-format on\n",
        encoding="utf-8", newline="\n")
    level_lines = [f'    {{{r["realmId"]}, {r["index"]}, "{r["level"]}", "{r["unlockName"]}", '
                   f'{r["beatId"]}, {r["unlockId"]}}},' for r in level_rows]
    LEVELS_OUTPUT.write_text(
        "// Generated by tools/archipelago/gen_archipelago_locations.py from assets/unpacked - do not edit "
        "by hand.\n// Row: {realmId, index in realm, level, unlock item name, beat-level "
        "location id, unlock item id}, in id-slot order.\n"
        "// clang-format off\n" + "\n".join(level_lines) + "\n// clang-format on\n",
        encoding="utf-8", newline="\n")
    JSON_OUTPUT.write_text(
        json.dumps({"game": "Gauntlet Dark Legacy",
                    "source": "tools/archipelago/gen_archipelago_locations.py",
                    "locations": entries}, indent=2) + "\n",
        encoding="utf-8", newline="\n")
    write_items_json(level_rows)
    print(f"wrote {len(names)} locations and {len(level_rows)} levels to "
          f"{OUTPUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
