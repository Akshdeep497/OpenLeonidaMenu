import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
TOOL = ROOT / os.environ.get("GEN_THEMES", "build/tools/gen_themes")
DEFAULT = ROOT / "menu" / "themes"


@unittest.skipUnless(TOOL.exists(), "make test-base builds the tool")
class GenThemes(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        whole = next(DEFAULT.glob("*/theme.toml")).parent
        self.add("Whole", (whole / "theme.toml").read_text(), (whole / "header.png").read_bytes())

    def add(self, name, text, picture=None):
        theme = self.root / "themes" / name
        theme.mkdir(parents=True)
        (theme / "theme.toml").write_text(text)
        if picture:
            (theme / "header.png").write_bytes(picture)

    def run_tool(self, default="Whole"):
        arguments = [TOOL, self.root / "themes", default, self.root / "themes.cpp", self.root / "headers"]
        return subprocess.run(arguments, capture_output=True, text=True)

    def test_puts_the_default_theme_first_and_the_others_by_name(self):
        self.add("Beach", 'border = "#123456"\n')
        self.add("alley", "corner_radius = 7\n")
        self.assertEqual(self.run_tool().returncode, 0)
        source = (self.root / "themes.cpp").read_text()
        places = [source.index(f'.name = "{name}"') for name in ("Whole", "alley", "Beach")]
        self.assertEqual(places, sorted(places))
        self.assertIn("0x123456", source)
        self.assertIn(".radius = 7,", source)
        self.assertEqual([path.name for path in (self.root / "headers").iterdir()], ["Whole.ppm"])

    def test_tells_the_line_that_is_wrong(self):
        self.add("Beach", "# mine\nborder = red\n")
        result = self.run_tool()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Beach/theme.toml, line 2:", result.stderr)

    def test_needs_everything_from_the_default_theme(self):
        self.add("Beach", 'title_bar = "#123456"\n')
        self.assertIn("so it needs title", self.run_tool("Beach").stderr)
        self.assertIn("DEFAULT_THEME", self.run_tool("Gone").stderr)


if __name__ == "__main__":
    unittest.main()
