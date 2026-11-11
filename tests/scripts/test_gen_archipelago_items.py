import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "archipelago"))
import gen_archipelago_items


class GeneratorOutputTests(unittest.TestCase):
    def test_output_is_the_checked_in_table(self):
        self.assertEqual(gen_archipelago_items.OUTPUT,
                         ROOT / "src" / "game" / "level" / "ArchipelagoItemTable.cpp")
        self.assertTrue(gen_archipelago_items.OUTPUT.is_file())


if __name__ == "__main__":
    unittest.main()
