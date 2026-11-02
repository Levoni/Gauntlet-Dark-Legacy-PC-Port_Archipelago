"""The committed Archipelago location and item lists keep their old ids and gain the new ones."""
import json
import pathlib
import re
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools" / "archipelago"))

import gen_archipelago_locations as gen  # noqa: E402

EXPORTS = pathlib.Path(__file__).resolve().parents[2] / "assets" / "archipelago"
LOCATIONS = json.loads((EXPORTS / "archipelago_locations.json").read_text(encoding="utf-8"))["locations"]
ITEMS = json.loads((EXPORTS / "archipelago_items.json").read_text(encoding="utf-8"))["items"]

SRC = pathlib.Path(__file__).resolve().parents[2] / "src" / "engine" / "archipelago"
CLIENT_CPP = SRC / "ArchipelagoClient.cpp"
LEVELS_INC = SRC / "ArchipelagoLevels.inc"
# {"Gold Bar", {"Gold Bar", 1000, kTypePowerup, kSubGold, "TREAS_BAR1", kFiller}},
CLIENT_ROW = re.compile(r'\{"[^"]+", \{"([^"]+)", (\d+), \w+, \w+, "([^"]+)", (\w+)\}\}')
# {7, 0, "LEVELG1", "Town - Fields Unlock", 63, 1102},
LEVEL_ROW = re.compile(r'\{\d+, \d+, "[^"]+", "([^"]+)", \d+, (\d+)\}')

LEGACY_TYPES = (1, 2, 3, 4)  # chest, barrel, runestone, legend
BEAT = 5
CRYSTALS = 6
GARGOYLE = 7
CRYSTAL_REALMS = {2: "Town", 3: "Mountain", 4: "Castle", 5: "Sky", 6: "Forest", 7: "Desert",
                  8: "Ice"}
# The realm each crystal gate's door opens (TowerAccess::kWorldGates).
GATE_OPENS = {2: "Mountain", 3: "Castle", 4: "Sky", 5: "Forest", 6: "Desert", 7: "Ice",
              8: "Dream"}


def of_type(kind):
    return [entry for entry in LOCATIONS if entry["type"] == kind]


class LocationListTests(unittest.TestCase):
    def test_existing_ids_never_change(self):
        legacy = [entry for entry in LOCATIONS if entry["type"] in LEGACY_TYPES]
        # Snapshots of the chest/barrel/runestone/legend ids: they must never change.
        self.assertEqual(len(legacy), 2936)
        self.assertEqual(sum(entry["id"] for entry in legacy), 36069899)
        self.assertEqual(max(entry["id"] for entry in legacy), 24588)
        fields = next(e for e in legacy if e["name"] == "Town - Fields - Chest 1")
        self.assertEqual(fields["id"], 1)

    def test_test_secret_and_tower_levels_are_not_locations(self):
        for entry in LOCATIONS:
            self.assertNotIn(entry["realm"], ("Test", "Secret", "Tower"), entry["name"])

    def test_every_randomizable_level_has_one_beat_location_after_its_last_id(self):
        beats = of_type(BEAT)
        self.assertEqual(len(beats), 51)
        by_name = {entry["name"]: entry["id"] for entry in beats}
        self.assertEqual(by_name["Town - Fields - Beat Level"], 63)
        self.assertEqual(by_name["Town - Lich - Beat Level"], 2001)  # boss level, no other entries
        self.assertEqual(by_name["Castle - Dungeon - Beat Level"], 6047)
        self.assertEqual(by_name["Battlefield - Fortress - Beat Level"], 24589)
        self.assertEqual(by_name["Battlefield - Citadel - Beat Level"], 25001)
        for entry in beats:
            block = (entry["id"] - 1) // 500
            others = [e["id"] for e in LOCATIONS
                      if e["type"] in LEGACY_TYPES and (e["id"] - 1) // 500 == block]
            self.assertEqual(entry["id"], max(others, default=block * 500) + 1, entry["name"])

    def test_crystal_locations_start_500_above_the_last_levels_first_id(self):
        crystals = sorted(of_type(CRYSTALS), key=lambda entry: entry["id"])
        self.assertEqual([entry["id"] for entry in crystals], list(range(25501, 25508)))
        for gate, entry in zip(range(2, 9), crystals):
            # Named after the realm the gate opens; "realm" is where those crystals are found.
            self.assertEqual(entry["name"], f"{GATE_OPENS[gate]} - Crystal Complete")
            self.assertEqual(entry["realm"], CRYSTAL_REALMS[gate])
            self.assertEqual(entry["level"], "None")
        # Gate 1 (the Town's door, opened by the tower's crystals) has no location.
        self.assertFalse([e for e in crystals if e["name"].startswith("Town - ")])

    def test_gargoyle_keys_follow_their_levels_beat_level(self):
        keys = of_type(GARGOYLE)
        # 23 floor keys in the randomizable levels (the test level's three are excluded).
        self.assertEqual(len(keys), 23)
        counts = {}
        for entry in keys:
            counts[entry["gargoyle"]] = counts.get(entry["gargoyle"], 0) + 1
        self.assertEqual(counts, {"Serpent": 5, "Eagle": 6, "Lion": 12})
        beats = {(e["realm"], e["level"]): e["id"] for e in of_type(BEAT)}
        for entry in keys:
            beat = beats[(entry["realm"], entry["level"])]
            self.assertEqual(entry["id"], beat + entry["gargoyleKey"], entry["name"])
            self.assertEqual(entry["name"],
                             f'{entry["realm"]} - {entry["level"]} - Gargoyle Key '
                             f'{entry["gargoyleKey"]}')
        by_name = {entry["name"]: entry["id"] for entry in keys}
        self.assertEqual(by_name["Town - Fields - Gargoyle Key 1"], 64)
        self.assertEqual(by_name["Dream - Illusion - Gargoyle Key 2"], 20569)

    def test_location_ids_are_unique(self):
        ids = [entry["id"] for entry in LOCATIONS]
        self.assertEqual(len(ids), len(set(ids)))

    def test_every_entry_has_the_required_keys(self):
        required = {"name", "id", "realm", "level", "minPlayers", "type"}
        for entry in LOCATIONS:
            self.assertTrue(required <= entry.keys(), entry["name"])


class GeneratorTests(unittest.TestCase):
    def test_randomizable_level_count(self):
        levels = [lv for lv in gen.levels_in_order() if lv[0] not in gen.EXCLUDED_REALMS]
        self.assertEqual(len(levels), gen.EXPECTED_LEVELS)
        self.assertEqual(gen.EXPECTED_LEVELS, 51)

    def test_is_kind_classification(self):
        self.assertTrue(gen.is_kind(2, 5, gen.TYPE_CHEST))
        self.assertTrue(gen.is_kind(2, 43, gen.TYPE_BARREL))
        self.assertFalse(gen.is_kind(2, 43, gen.TYPE_CHEST))
        self.assertTrue(gen.is_kind(1, 10, gen.TYPE_RUNESTONE))
        self.assertTrue(gen.is_kind(1, 13, gen.TYPE_LEGEND))
        with self.assertRaises(ValueError):
            gen.is_kind(2, 5, 99)

    def test_gargoyle_keys_are_read_with_their_statue(self):
        world = {"itemInfos": [{"type": 1, "subtype": 16, "name": "GARGLION", "value": 2},
                               {"type": 1, "subtype": 3, "name": "APPLE", "value": 25},
                               {"type": 1, "subtype": 16, "name": "GARGODD", "value": 7}],
                 "itemInstances": [{"info": 1}, {"info": 0, "minPlayers": 2}, {"info": 9}]}
        self.assertEqual(gen.gargoyle_keys(world), [(1, 2, "Lion")])
        world["itemInstances"].append({"info": 2})
        with self.assertRaises(SystemExit):  # an unknown statue value is refused, not guessed
            gen.gargoyle_keys(world)

    def test_crystal_realm_requires_a_unique_winner(self):
        with self.assertRaises(SystemExit):
            gen.crystal_realm(2, {"TOWN": 5, "MOUNT": 5})
        with self.assertRaises(SystemExit):
            gen.crystal_realm(2, {})
        self.assertEqual(gen.crystal_realm(2, {"TOWN": 6, "MOUNT": 5}), "TOWN")

    def test_level_unlock_base_id(self):
        self.assertEqual(gen.LEVEL_UNLOCK_BASE_ID, 1102)

    def test_crystal_gate_table_size(self):
        self.assertEqual(len(gen.CRYSTAL_GATE_BY_VALUE), 14)


class ItemListTests(unittest.TestCase):
    def test_progression_items_are_appended_after_1083(self):
        new = [item for item in ITEMS if item["id"] >= 1084]
        self.assertEqual([item["id"] for item in new], list(range(1084, 1153)))
        self.assertEqual({item["recordName"] for item in new}, {"APPLE"})
        self.assertEqual({item["priority"] for item in new}, {2})
        self.assertEqual(new[0]["name"], "Mirror Shard - Town")
        self.assertEqual(new[9]["name"], "Mirror Shard - Underworld")
        self.assertEqual(new[10]["name"], "Town Realm Unlock")
        self.assertEqual(new[17]["name"], "Dream Realm Unlock")
        self.assertEqual(new[18]["name"], "Town - Fields Unlock")
        self.assertEqual(new[-1]["name"], "Battlefield - Citadel Unlock")

    def test_the_original_items_are_untouched(self):
        old = [item for item in ITEMS if item["id"] < 1084]
        self.assertEqual([item["id"] for item in old], list(range(1000, 1084)))

    def test_chest_items_match_the_client_table(self):
        # The generator copies the chest items through unchanged, so check them against the
        # client's ITEM_NAME_TO_MAPPING to catch drift between the C++ table and the export.
        source = CLIENT_CPP.read_text(encoding="utf-8")
        start = source.index("ITEM_NAME_TO_MAPPING = {")
        block = source[start:source.index("\n};", start)]
        priorities = {"kFiller": 0, "kUseful": 1, "kProgression": 2, "kTrap": 3}
        table = {int(m[2]): (m[1], priorities[m[4]], m[3]) for m in CLIENT_ROW.finditer(block)}
        self.assertEqual(len(table), 84)
        exported = {item["id"]: (item["name"], item["priority"], item["recordName"])
                    for item in ITEMS if item["id"] < 1084}
        self.assertEqual(exported, table)

    def test_level_unlock_items_match_the_level_table(self):
        rows = LEVEL_ROW.findall(LEVELS_INC.read_text(encoding="utf-8"))
        self.assertEqual(len(rows), 51)
        by_id = {item["id"]: item["name"] for item in ITEMS}
        for name, item_id in rows:
            self.assertEqual(by_id[int(item_id)], name)


if __name__ == "__main__":
    unittest.main()
