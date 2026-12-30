import sys
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[2] / "tools"
sys.path.insert(0, str(TOOLS))

from gen_version import process_name  # noqa: E402


class ProcessName(unittest.TestCase):
    def test_fits_exactly(self):
        self.assertEqual(process_name("OpenLeonida"), "OpenLeonidaMenu.elf")
        self.assertEqual(len(process_name("OpenLeonida")), 19)

    def test_leaves_out_what_is_not_plain(self):
        self.assertEqual(process_name("Süd Küste 2.0"), "SdKste20Menu.elf")

    def test_says_menu_once(self):
        self.assertEqual(process_name("Night Menu"), "NightMenu.elf")

    def test_cuts_long_names(self):
        self.assertEqual(process_name("The Longest Name"), "TheLongestNMenu.elf")


if __name__ == "__main__":
    unittest.main()
