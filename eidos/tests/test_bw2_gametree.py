"""tools/bw2_gametree.py on a small pokebw2-shaped layout.

    python3 -I -m unittest discover -s tests -p test_bw2_gametree.py
"""

import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent.parent / "tools"
sys.path.insert(0, str(TOOLS))
SPEC = importlib.util.spec_from_file_location("bw2_gametree", TOOLS / "bw2_gametree.py")
bw2_gametree = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(bw2_gametree)

CONFIG = """\
main_module:
  name: main
  delinks: delinks.txt
  symbols: symbols.txt
autoloads:
  - kind: Itcm
    name: itcm
    delinks: itcm/delinks.txt
    symbols: itcm/symbols.txt
  - kind:
      Ltd: 0
    name: ltd_autoload_0
    delinks: ltd/delinks.txt
    symbols: ltd/symbols.txt
overlays:
  - id: 7
    name: ov007
    delinks: overlays/ov007/delinks.txt
    symbols: overlays/ov007/symbols.txt
"""

MAIN_DELINKS = """\
    .text       start:0x02004000 end:0x02004200 kind:code align:32
    .data       start:0x02005000 end:0x02005020 kind:data align:32

src/a.c:
    complete
    .text       start:0x02004000 end:0x02004080
    .ltdmain    start:0x02700100 end:0x02700120

src/b.c:
    .text       start:0x02004080 end:0x02004100
    .data       start:0x02005000 end:0x02005010

src/data_only.c:
    .data       start:0x02005010 end:0x02005020

lib/secure.s:
    .text       start:0x02004100 end:0x02004200
"""

# Listed out of address order on purpose: a unit's functions come out sorted.
MAIN_SYMBOLS = """\
FuncA2 kind:function(thumb,size=0x40) addr:0x02004040
FuncA1 kind:function(arm,size=0x40) addr:0x02004000
FuncB kind:function(thumb,size=0x80) addr:0x02004080
DataB kind:data(any) addr:0x02005000
SVC_Thing kind:function(thumb,size=0x4) addr:0x02004100
"""

ITCM_DELINKS = """\
    .text       start:0x01ff8000 end:0x01ff8010 kind:code align:32

lib/irq_itcm.c:
    .text       start:0x01ff8000 end:0x01ff8010
"""

LTD_DELINKS = """\
    .text       start:0x02700000 end:0x02700100 kind:code align:32
    .ltdmain    start:0x02700100 end:0x02700120 kind:code align:32

lib/twl_unit.c:
    .text       start:0x02700000 end:0x02700100
"""

LTD_SYMBOLS = """\
TwlFunc kind:function(arm,size=0x100) addr:0x02700000
LtdMainFunc kind:function(arm,size=0x20) addr:0x02700100
"""

OV7_DELINKS = """\
    .text       start:0x021998c0 end:0x021998d0 kind:code align:32

src/ov.c:
    .text       start:0x021998c0 end:0x021998d0
"""


class GametreeTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        root = Path(self.tmp.name)
        arm9 = root / "config" / "b2_us" / "arm9"
        files = {
            "config.yaml": CONFIG,
            "delinks.txt": MAIN_DELINKS,
            "symbols.txt": MAIN_SYMBOLS,
            "itcm/delinks.txt": ITCM_DELINKS,
            "itcm/symbols.txt": "IrqHandler kind:function(arm,size=0x10) addr:0x01ff8000\n",
            "ltd/delinks.txt": LTD_DELINKS,
            "ltd/symbols.txt": LTD_SYMBOLS,
            "overlays/ov007/delinks.txt": OV7_DELINKS,
            "overlays/ov007/symbols.txt": "OvFunc kind:function(thumb,size=0x10) addr:0x021998c0\n",
        }
        for rel, text in files.items():
            path = arm9 / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
        self.units = {e["source"]: e for e in bw2_gametree.entries(root, "b2_us")}

    def tearDown(self):
        self.tmp.cleanup()

    def test_functions_by_range_in_address_order(self):
        a = self.units["src/a.c"]
        self.assertEqual(a["functions"][:2], ["FuncA1", "FuncA2"])
        self.assertEqual(a["addresses"][:2], [0x02004000, 0x02004040])
        self.assertEqual(a["address"], 0x02004000)
        self.assertEqual(self.units["src/b.c"]["functions"], ["FuncB"])

    def test_foreign_code_section(self):
        # .ltdmain belongs to the TWL autoload's layout; main's a.c owns a piece of it
        a = self.units["src/a.c"]
        self.assertEqual(a["functions"][2:], ["LtdMainFunc"])
        self.assertEqual(a["addresses"][2:], [0x02700100])
        self.assertEqual(self.units["lib/twl_unit.c"]["functions"], ["TwlFunc"])

    def test_regions_and_modules(self):
        self.assertEqual(self.units["src/a.c"]["region"], "arm9")
        self.assertEqual(self.units["lib/irq_itcm.c"]["region"], "arm9_autoload0_ITCM")
        self.assertEqual(self.units["lib/twl_unit.c"]["region"], "twl")
        self.assertEqual(self.units["src/ov.c"]["region"], "ov007")
        self.assertEqual(self.units["src/ov.c"]["module"], "ov007")

    def test_isa(self):
        a = self.units["src/a.c"]
        self.assertEqual(a["isa"], "arm")
        self.assertEqual(a["isas"], ["arm", "thumb", "arm"])
        self.assertEqual(self.units["src/b.c"]["isa"], "thumb")

    def test_data_only_and_assembly(self):
        data = self.units["src/data_only.c"]
        self.assertEqual(data["functions"], [])
        self.assertEqual(data["address"], 0)
        self.assertNotIn("lib/secure.s", self.units)

    def test_objects(self):
        self.assertEqual(self.units["src/b.c"]["objects"], ["DataB"])
        self.assertEqual(self.units["src/a.c"]["objects"], [])

    def test_entry_shape_matches_gametree(self):
        keys = {"name", "address", "source", "isa", "region", "status", "functions", "addresses",
                "compiler", "flags", "lang"}
        for entry in self.units.values():
            self.assertTrue(keys <= set(entry), entry["source"])
            self.assertEqual(len(entry["functions"]), len(entry["addresses"]))
        self.assertEqual(self.units["src/a.c"]["name"], "a")
        self.assertEqual(self.units["src/a.c"]["status"], "EXACT")


if __name__ == "__main__":
    unittest.main()
