"""tools/bw2_manifest.py on a small pokebw2-shaped layout.

    python3 -I -m unittest discover -s tests -p test_bw2_manifest.py
"""

import importlib.util
import tempfile
import unittest
from pathlib import Path

TOOL = Path(__file__).resolve().parent.parent / "tools" / "bw2_manifest.py"
SPEC = importlib.util.spec_from_file_location("bw2_manifest", TOOL)
bw2_manifest = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(bw2_manifest)

CONFIG = """\
rom_config: ../../../extract/b2_us/config.yaml
main_module:
  name: main
  object: ../../../build/b2_us/build/arm9.bin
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
    signed: true
    name: ov007
    delinks: overlays/ov007/delinks.txt
    symbols: overlays/ov007/symbols.txt
"""

MAIN_DELINKS = """\
    .text       start:0x02004000 end:0x02004100 kind:code align:32
    .data       start:0x02005000 end:0x02005010 kind:data align:32

src/a.c:
    complete
    .text       start:0x02004000 end:0x02004080
    .ltdmain    start:0x02700000 end:0x02700010

src/b.c:
    .text       start:0x02004080 end:0x02004100
    .data       start:0x02005000 end:0x02005010
"""

MAIN_SYMBOLS = """\
FuncA kind:function(arm,size=0x80) addr:0x02004000
FuncB kind:function(thumb,size=0x80,dsprot=(0x38,0x89ede4ea)) addr:0x02004080
DataB kind:data(any) addr:0x02005000
"""

SMALL_DELINKS = """\
    .text       start:0x01ff8000 end:0x01ff8010 kind:code align:32
"""


class ManifestTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        arm9 = self.root / "config" / "b2_us" / "arm9"
        files = {
            "config.yaml": CONFIG,
            "delinks.txt": MAIN_DELINKS,
            "symbols.txt": MAIN_SYMBOLS,
            "itcm/delinks.txt": SMALL_DELINKS,
            "itcm/symbols.txt": "",
            "ltd/delinks.txt": SMALL_DELINKS,
            "ltd/symbols.txt": "",
            "overlays/ov007/delinks.txt": SMALL_DELINKS,
            "overlays/ov007/symbols.txt": "Ov7 kind:function(arm,size=0x10) addr:0x01ff8000\n",
        }
        for name, text in files.items():
            path = arm9 / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
        self.arm9 = arm9

    def tearDown(self):
        self.tmp.cleanup()

    def test_modules(self):
        manifest = bw2_manifest.build_manifest(self.root, "b2_us")
        kinds = [(m["kind"], m["name"]) for m in manifest["modules"]]
        self.assertEqual(kinds, [("main", "main"), ("autoload", "itcm"),
                                 ("autoload", "ltd_autoload_0"), ("overlay", "ov007")])
        self.assertEqual(manifest["modules"][1]["autoload_kind"], "Itcm")
        self.assertEqual(manifest["modules"][2]["autoload_kind"], "Ltd:0")
        self.assertEqual(manifest["modules"][3]["id"], 7)

    def test_units_and_symbols(self):
        main = bw2_manifest.build_manifest(self.root, "b2_us")["modules"][0]
        self.assertEqual([u["path"] for u in main["units"]], ["src/a.c", "src/b.c"])
        self.assertEqual([u["complete"] for u in main["units"]], [True, False])
        self.assertEqual(main["sections"][".text"]["start"], 0x02004000)
        self.assertIn(".ltdmain", main["units"][0]["sections"])
        self.assertEqual(main["functions"][1],
                         {"name": "FuncB", "kind": "function", "addr": 0x02004080,
                          "mode": "thumb", "size": 0x80})
        self.assertEqual(main["objects"], 1)

    def test_range_outside_module(self):
        (self.arm9 / "delinks.txt").write_text(
            MAIN_DELINKS.replace("start:0x02004080 end:0x02004100",
                                 "start:0x02004080 end:0x02004200"),
            encoding="utf-8")
        with self.assertRaises(bw2_manifest.LayoutError):
            bw2_manifest.build_manifest(self.root, "b2_us")

    def assert_layout_error(self, name, text):
        path = self.arm9 / name
        if isinstance(text, bytes):
            path.write_bytes(text)
        else:
            path.write_text(text, encoding="utf-8")
        with self.assertRaises(bw2_manifest.LayoutError):
            bw2_manifest.build_manifest(self.root, "b2_us")

    def test_bad_overlay_id(self):
        self.assert_layout_error("config.yaml", CONFIG.replace("id: 7", "id: seven"))

    def test_bad_symbol_size(self):
        self.assert_layout_error("symbols.txt", MAIN_SYMBOLS.replace("size=0x80)", "size=zz)", 1))

    def test_not_utf8(self):
        self.assert_layout_error("symbols.txt", b"FuncA kind:function(arm) addr:0x02004000 \xff\n")

    def test_empty_autoload_kind(self):
        (self.arm9 / "config.yaml").write_text(
            CONFIG.replace("  - kind: Itcm\n", "  - kind:\n"), encoding="utf-8")
        with self.assertRaisesRegex(bw2_manifest.LayoutError, "kind has no value"):
            bw2_manifest.build_manifest(self.root, "b2_us")

    def test_not_a_checkout(self):
        with self.assertRaises(bw2_manifest.LayoutError):
            bw2_manifest.build_manifest(self.root / "missing", "b2_us")


if __name__ == "__main__":
    unittest.main()
