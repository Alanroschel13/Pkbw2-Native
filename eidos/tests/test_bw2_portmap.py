"""tools/bw2_portmap.py on small eidos-, aletheia- and pokebw2-shaped trees.

    python3 -I -m unittest discover -s tests -p test_bw2_portmap.py
"""

import importlib.util
import tempfile
import unittest
from pathlib import Path

TOOL = Path(__file__).resolve().parent.parent / "tools" / "bw2_portmap.py"
SPEC = importlib.util.spec_from_file_location("bw2_portmap", TOOL)
bw2_portmap = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(bw2_portmap)

FUNCTION_ADDRS = (
    "region\taddress\tname\tisa\tsize\tfile\tstatic\n"
    "arm9\t0x02085264\tOS_InitThread\tarm\t64\tsrc/game/arm9/os_thread.c\tno\n"
    "arm9\t0x02030165\tGFL_HEAP_Free\tthumb\t32\tsrc/game/arm9/heap.c\tno\n"
    "arm9\t0x02005328\tfunc_02005328\tarm\t16\tsrc/game/arm9/main.c\tno\n"
    "arm9_autoload0_ITCM\t0x01FF8020\tMIi_DmaSetParameters\tarm\t32\tsrc/game/itcm/mi.c\tno\n"
    "twl\t0x0272FEF4\tMI_SendNDmaGXCommandAsync\tarm\t64\tsrc/game/twl/mi.c\tno\n"
)

CONFIG = """\
main_module:
  name: main
  delinks: delinks.txt
  symbols: symbols.txt
overlays:
  - id: 1
    name: ov001
    delinks: ov001/delinks.txt
    symbols: ov001/symbols.txt
"""

PATCH = """\
/*
 * patches: src/game/ov021/enceff.c ENCEFF_Start
 *
 * symbols:
 *   OS_InitThread  0x02085264  arm
 *   d_021DB4FC     0x021DB4FC  data  a4
 *
 * More text.
 *   NotASymbol  0x02000000  after the block ends
 */
"""


class PortmapTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        root = Path(self.tmp.name)
        self.eidos, self.aletheia, self.pokebw2 = root / "eidos", root / "aletheia", root / "pokebw2"
        files = {
            self.eidos / "CMakeLists.txt":
                "set(X src/matched/arm9_sdk/func_02085264.c)\n"
                "set(T ${CMAKE_CURRENT_SOURCE_DIR}/tests/ovl_synth/src/matched/arm9/func_02100000.c)\n"
                "set(I src/matched/itcm_sdk/func_01FF8020.c src/matched/twl/func_0272FEF4.c)\n",
            self.eidos / "cmake" / "boot.cmake":
                "arm9/func_02005328.c\narm9_sdk/func_02085264.c\narm9/sub_02099999.c\n",
            self.eidos / "stubs" / "reimpl_02030164.c": "",
            self.eidos / "stubs" / "ov" / "patch_ov021_enceff.c": PATCH,
            # the declared set: the ARM9 rows only (Black's overlays are not Black 2's)
            self.eidos / "mod" / "declared_set.txt":
                "# arm9\n0x02004010\tOS_InitThread\tarm9\tport\n0x02200000\tX\tov001\t\n",
            self.aletheia / "layout" / "function_addrs.tsv": FUNCTION_ADDRS,
        }
        arm9 = self.pokebw2 / "config" / "b2_us" / "arm9"
        files.update({
            arm9 / "config.yaml": CONFIG,
            arm9 / "delinks.txt":
                "    .text start:0x02004000 end:0x02008000 kind:code align:32\n\n"
                "src/os/os_thread.c:\n    .text start:0x02004000 end:0x02004100\n",
            arm9 / "symbols.txt": "OS_InitThread kind:function(arm,size=0x40) addr:0x02004010\n",
            arm9 / "ov001" / "delinks.txt":
                "    .text start:0x02200000 end:0x02200100 kind:code align:32\n",
            arm9 / "ov001" / "symbols.txt":
                "GFL_HeapFree kind:function(thumb,size=0x20) addr:0x02200000\n",
        })
        for path, text in files.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")

    def tearDown(self):
        self.tmp.cleanup()

    def resolved(self):
        bw1 = bw2_portmap.load_aletheia(self.aletheia)
        bw2 = bw2_portmap.load_pokebw2(self.pokebw2, "b2_us")
        return bw2_portmap.resolve(bw2_portmap.eidos_references(self.eidos), bw1, bw2)

    def test_references(self):
        refs = bw2_portmap.eidos_references(self.eidos)
        kinds = [(r["kind"], r.get("name") or hex(r["addr"])) for r in refs]
        self.assertEqual(kinds, [
            ("cmake", "0x2005328"), ("cmake", "0x2085264"), ("cmake", "0x2099999"),
            ("cmake", "0x1ff8020"), ("cmake", "0x272fef4"),
            ("reimpl", "0x2030164"),
            ("patch", "ENCEFF_Start"), ("symbol", "OS_InitThread"), ("symbol", "d_021DB4FC"),
            ("declared", "0x2004010"),
        ])

    def test_resolution(self):
        status = {(r["kind"], r.get("name")): r["status"] for r in self.resolved()}
        self.assertEqual(status[("cmake", "OS_InitThread")], "by_name")
        self.assertEqual(status[("cmake", "func_02005328")], "unnamed")
        self.assertEqual(status[("cmake", None)], "unknown_in_aletheia")
        # ITCM and TWL files are looked up in their own aletheia regions
        self.assertEqual(status[("cmake", "MIi_DmaSetParameters")], "not_in_pokebw2")
        self.assertEqual(status[("cmake", "MI_SendNDmaGXCommandAsync")], "not_in_pokebw2")
        # 0x02030164 is GFL_HEAP_Free's address without the Thumb bit
        self.assertEqual(status[("reimpl", "GFL_HEAP_Free")], "not_in_pokebw2")
        self.assertEqual(status[("patch", "ENCEFF_Start")], "not_in_pokebw2")
        self.assertEqual(status[("symbol", "d_021DB4FC")], "unnamed")

    def test_name_table(self):
        table = self.eidos / "names.tsv"
        table.write_text(
            "bw1_name\tbw2_name\tscore\trunner_up\tverdict\tbw1_file\tbw2_file\treview\n"
            "GFL_HEAP_Free\tGFL_HeapFree\t0.950\t0.500\tcandidate\ta.c\tb.c\tok\n"
            "ENCEFF_Start\tGFL_HeapFree\t0.950\t0.500\tcandidate\ta.c\tb.c\twrong\n",
            encoding="utf-8")
        bw1 = bw2_portmap.load_aletheia(self.aletheia)
        bw2 = bw2_portmap.load_pokebw2(self.pokebw2, "b2_us")
        names = bw2_portmap.load_names(table)
        resolved = bw2_portmap.resolve(bw2_portmap.eidos_references(self.eidos), bw1, bw2, names)
        status = {(r["kind"], r.get("name")): r for r in resolved}
        self.assertEqual(status[("reimpl", "GFL_HEAP_Free")]["status"], "by_table")
        self.assertEqual(status[("reimpl", "GFL_HEAP_Free")]["bw2"]["module"], "ov001")
        self.assertEqual(status[("patch", "ENCEFF_Start")]["status"], "not_in_pokebw2")

    def test_manual_row_over_the_same_name(self):
        # Black's NNSi_GfdAllocLnkVram is Black 2's NNSi_GfdAllocLnkVramAligned
        bw2 = {"Same": {"module": "main", "addr": 0x02000000, "file": "a.c"},
               "Moved": {"module": "main", "addr": 0x02000100, "file": "a.c"}}
        manual = {"bw1_name": "Same", "bw2_name": "Moved", "verdict": "manual", "review": "ok"}
        auto = dict(manual, verdict="candidate")
        ref = [{"kind": "reimpl", "name": "Same"}]
        self.assertEqual(bw2_portmap.resolve(ref, {}, bw2, {"Same": manual})[0]["bw2"]["addr"], 0x02000100)
        # only a reviewed manual row overrides; a body match never does
        self.assertEqual(bw2_portmap.resolve(ref, {}, bw2, {"Same": auto})[0]["status"], "by_name")
        unreviewed = dict(manual, review="auto")
        self.assertEqual(bw2_portmap.resolve(ref, {}, bw2, {"Same": unreviewed})[0]["status"], "by_name")

    def test_lookup_qualified_name(self):
        bw2 = {"Apply_": {"module": "main", "addr": 0x02000000, "file": "lib/cell.c"}}
        self.assertEqual(bw2_portmap.lookup(bw2, "Apply_@lib/cell.c")["addr"], 0x02000000)
        self.assertIsNone(bw2_portmap.lookup(bw2, "Apply_@lib/other.c"))
        self.assertIsNone(bw2_portmap.lookup(bw2, "Missing"))

    def test_bad_address(self):
        path = self.aletheia / "layout" / "function_addrs.tsv"
        path.write_text(FUNCTION_ADDRS + "arm9\tzz\tBroken\tarm\t4\tx.c\tno\n", encoding="utf-8")
        with self.assertRaisesRegex(bw2_portmap.bw2_manifest.LayoutError, "function_addrs.tsv:7"):
            bw2_portmap.load_aletheia(self.aletheia)

    def test_duplicate_static_names(self):
        arm9 = self.pokebw2 / "config" / "b2_us" / "arm9"
        (arm9 / "ov001" / "delinks.txt").write_text(
            "    .text start:0x02200000 end:0x02200100 kind:code align:32\n\n"
            "src/frameheap.c:\n    .text start:0x02200000 end:0x02200100\n", encoding="utf-8")
        (arm9 / "ov001" / "symbols.txt").write_text(
            "OS_InitThread kind:function(arm,size=0x10) addr:0x02200000\n", encoding="utf-8")
        names = bw2_portmap.load_pokebw2(self.pokebw2, "b2_us")
        self.assertEqual(names["OS_InitThread"]["module"], "main")
        self.assertEqual(names["OS_InitThread@src/frameheap.c"]["module"], "ov001")
        self.assertEqual(names["OS_InitThread@src/os/os_thread.c"]["module"], "main")

    def test_where_in_pokebw2(self):
        found = [r for r in self.resolved() if r["status"] == "by_name"]
        self.assertEqual(found[0]["bw2"], {"module": "main", "addr": 0x02004010,
                                           "file": "src/os/os_thread.c"})


if __name__ == "__main__":
    unittest.main()
