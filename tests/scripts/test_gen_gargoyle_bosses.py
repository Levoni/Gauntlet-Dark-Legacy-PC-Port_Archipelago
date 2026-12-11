"""Gargoyle mini-boss locations: one per placed gargoyle that leaves its own key."""
import json
import pathlib
import re
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools" / "archipelago"))
import gen_archipelago_locations as gen  # noqa: E402

EXPORTS = pathlib.Path(__file__).resolve().parents[2] / "assets" / "archipelago"
SRC = pathlib.Path(__file__).resolve().parents[2] / "src" / "engine" / "archipelago"
LOCATIONS = json.loads((EXPORTS / "archipelago_locations.json").read_text(encoding="utf-8"))["locations"]
LOCATIONS_INC = (SRC / "ArchipelagoLocations.inc").read_text(encoding="utf-8")
BOSS = 9
FLOOR_KEY = 7
BEAT = 5


def of_type(kind):
    return [entry for entry in LOCATIONS if entry["type"] == kind]


def world(instances):
    infos = [{"type": 4, "subtype": 0, "name": "GAR"},
             {"type": 4, "subtype": 0, "name": "GRU"},
             {"type": 1, "subtype": 3, "name": "APPLE", "value": 25}]
    return {"itemInfos": infos, "itemInstances": instances}


def at(info, x, y, z, **extra):
    return {"info": info, "position": [x, y, z], **extra}


class GargoyleBossGeneratorTests(unittest.TestCase):
    def test_the_type_is_nine(self):
        self.assertEqual(gen.TYPE_GARGOYLE_BOSS, 9)

    def test_only_placed_gargoyles_count_and_names_are_case_blind(self):
        found = gen.gargoyle_bosses(world([at(0, 0, 0, 0), at(1, 10, 0, 0),
                                           at(0, 50, 0, 0, minPlayers=2)]))
        self.assertEqual(found, [(0, 0), (2, 2)])
        lower = world([at(0, 0, 0, 0)])
        lower["itemInfos"][0]["name"] = "gar"
        self.assertEqual(gen.gargoyle_bosses(lower), [(0, 0)])

    def test_a_gargoyle_standing_on_a_pickup_carries_it_and_leaves_no_key(self):
        near = world([at(0, 0, 0, 0), at(2, 1, 0, 1)])
        self.assertEqual(gen.gargoyle_bosses(near), [])

    def test_a_pickup_too_high_or_for_a_larger_party_is_not_carried(self):
        high = world([at(0, 0, 0, 0), at(2, 1, 5, 1)])
        self.assertEqual(gen.gargoyle_bosses(high), [(0, 0)])
        big = world([at(0, 0, 0, 0), at(2, 1, 0, 1, minPlayers=2)])
        self.assertEqual(gen.gargoyle_bosses(big), [(0, 0)])


class GargoyleBossLocationTests(unittest.TestCase):
    def test_there_are_thirty_seven_and_they_are_named_by_number(self):
        bosses = of_type(BOSS)
        self.assertEqual(len(bosses), 37)
        for entry in bosses:
            self.assertRegex(entry["name"], r"^[A-Za-z]+ - .+ - Gargoyle [1-9]$")
            self.assertEqual(entry["minPlayers"], 1)

    def test_reference_rows(self):
        by_name = {entry["name"]: entry["id"] for entry in of_type(BOSS)}
        self.assertEqual(by_name["Town - Town - Gargoyle 1"], 601)
        self.assertEqual(by_name["Mountain - Valley - Gargoyle 1"], 2522)
        self.assertEqual(by_name["Castle - Courtyard - Gargoyle 1"], 5575)
        self.assertEqual(by_name["Sky - Docks - Gargoyle 2"], 9093)
        self.assertEqual(by_name["Ice - Mine - Gargoyle 2"], 17099)

    def test_ids_follow_the_floor_keys_of_their_level(self):
        beats = {(e["realm"], e["level"]): e["id"] for e in of_type(BEAT)}
        floor_keys = {}
        for entry in of_type(FLOOR_KEY):
            level = (entry["realm"], entry["level"])
            floor_keys[level] = floor_keys.get(level, 0) + 1
        for entry in of_type(BOSS):
            level = (entry["realm"], entry["level"])
            number = int(entry["name"].rsplit(" ", 1)[1])
            self.assertEqual(entry["id"], beats[level] + floor_keys.get(level, 0) + number,
                             entry["name"])

    def test_no_id_or_name_is_reused(self):
        self.assertEqual(len({e["id"] for e in LOCATIONS}), len(LOCATIONS))
        self.assertEqual(len({e["name"] for e in LOCATIONS}), len(LOCATIONS))

    def test_server_export_entries_keep_the_uniform_shape(self):
        for entry in of_type(BOSS):
            self.assertEqual(set(entry), {"name", "id", "realm", "level", "minPlayers", "type"})

    def test_the_table_rows_carry_the_layout_instance(self):
        rows = (
            '{"Town - Town - Gargoyle 1", {"Town - Town - Gargoyle 1", 601, 74, "LEVELG2", 1, "TOWN", 9}},',
            '{"Castle - Courtyard - Gargoyle 1", {"Castle - Courtyard - Gargoyle 1", 5575, 134, "LEVELA1", 1, "CASTLE", 9}},',
            '{"Ice - Mine - Gargoyle 2", {"Ice - Mine - Gargoyle 2", 17099, 128, "LEVELI3", 1, "ICE", 9}},',
        )
        for row in rows:
            self.assertIn(row, LOCATIONS_INC)
        self.assertEqual(len(re.findall(r", 9\}\},", LOCATIONS_INC)), 37)
        self.assertIn("9 = gargoyle mini-boss", LOCATIONS_INC.splitlines()[1])


if __name__ == "__main__":
    unittest.main()
