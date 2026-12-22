"""tools/bw2_boot.py: the boot's lists for a pokebw2 checkout.

    python3 -I -m unittest discover -s tests -p test_bw2_boot.py
"""

import sys
import tempfile
import unittest
from pathlib import Path

EIDOS = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(EIDOS / "tools"))

import bw2_boot  # noqa: E402
import bw2_manifest  # noqa: E402

UNITS = [
    {"source": "lib/nitro/src/init/crt0.c", "module": "main"},
    {"source": "src/system/game/game_dsi.c", "module": "main"},
    {"source": "lib/nitro/src/fs/fs_overlay_digest.c", "module": "main"},
    {"source": "src/system/main.c", "module": "main"},
    {"source": "lib/nitro/src/os/os_tcm.c", "module": "itcm"},
    {"source": "src/field/field.c", "module": "ov012"},
]


class ListsTest(unittest.TestCase):
    def test_seeds(self):
        self.assertEqual(bw2_boot.seeds(UNITS, all_game=False), ["main"])
        # every unit of main but the ones the port replaces; not ITCM, not overlays
        self.assertEqual(bw2_boot.seeds(UNITS), ["main", "src/system/main.c"])

    def test_replaced(self):
        self.assertEqual(bw2_boot.replaced(UNITS),
                         ["lib/nitro/src/fs/fs_overlay_digest.c", "lib/nitro/src/init/crt0.c",
                          "src/system/game/game_dsi.c"])
        with self.assertRaises(bw2_manifest.LayoutError):
            bw2_boot.replaced(UNITS[3:])

    def test_port_sources_exist(self):
        sources = bw2_boot.port_sources(EIDOS)
        self.assertIn(str(EIDOS / "stubs" / "game_dsi_bw2.c"), sources)
        self.assertIn(str(EIDOS / "stubs" / "game_crt0.c"), sources)
        self.assertTrue(any("/sdk/boot/" in s for s in sources))
        # the heap floor: both allocation walks and the free, together
        for name in ("reimpl_02060A08.c", "reimpl_02060ABC.c", "reimpl_02060E30.c"):
            self.assertIn(str(EIDOS / "stubs" / name), sources)
        # a unit left out with no stand-in adds no port source
        self.assertFalse(any("overlay_digest" in s for s in sources))
        # sdk/boot/ shims over aletheia splits or Black's addresses stay out:
        # pokebw2 has those units whole
        for name in bw2_boot.NOT_FOR_BLACK2:
            self.assertNotIn(str(EIDOS / "sdk" / "boot" / name), sources)
        self.assertIn(str(EIDOS / "sdk" / "boot" / "card_state.c"), sources)

    def test_write_lists(self):
        with tempfile.TemporaryDirectory() as tmp:
            counts = bw2_boot.write_lists(Path(tmp), UNITS, EIDOS)
            self.assertEqual(counts["boot_seeds.txt"], 2)
            self.assertEqual((Path(tmp) / "shim_replaced.txt").read_text(encoding="utf-8"),
                             "lib/nitro/src/fs/fs_overlay_digest.c\n"
                             "lib/nitro/src/init/crt0.c\nsrc/system/game/game_dsi.c\n")

    def test_stub_defines_black2_names(self):
        text = (EIDOS / "stubs" / "game_dsi_bw2.c").read_text(encoding="utf-8")
        for name in ("isRunningOnDSi", "canPlayerExchangePhotos", "isWirelessEnabled",
                     "hasLicenseBeenAccepted", "getBirthdayMonthDay"):
            self.assertIn(name + "(", text)


if __name__ == "__main__":
    unittest.main()
