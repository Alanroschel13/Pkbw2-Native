"""The build generators on a small pokebw2-shaped checkout.

tools/gametree.py hands a pokebw2 checkout to tools/bw2_gametree.py,
tools/closure.py reads the declarations pokebw2 keeps in headers and
translates the port's func_ spellings (Black addresses) through
tools/bw2_addrmap.tsv, and tools/bootlink.py never matches a unit to a shim
by an address that only coincides.

    python3 -I -m unittest discover -s tests -p test_bw2_build.py
"""

import os
import re
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent.parent / "tools"
sys.path.insert(0, str(TOOLS))
os.environ["EIDOS_ALCACHE"] = "0"

import bootlink  # noqa: E402
import bw2_addrmap  # noqa: E402
import bw2_manifest  # noqa: E402
import closure  # noqa: E402
import gamespell  # noqa: E402
import gametree  # noqa: E402

FILES = {
    "config/b2_us/arm9/config.yaml": """\
main_module:
  name: main
  delinks: delinks.txt
  symbols: symbols.txt
""",
    "config/b2_us/arm9/delinks.txt": """\
    .text       start:0x02004000 end:0x02004200 kind:code align:32
    .bss        start:0x02005000 end:0x02005010 kind:bss align:32

src/a.c:
    .text       start:0x02004000 end:0x02004080

src/b.c:
    .text       start:0x02004080 end:0x02004100
    .bss        start:0x02005000 end:0x02005010

src/c.c:
    .text       start:0x02004100 end:0x02004200
""",
    "config/b2_us/arm9/symbols.txt": """\
FuncA kind:function(thumb,size=0x80) addr:0x02004000
FuncB kind:function(thumb,size=0x80) addr:0x02004080
Victim kind:function(thumb,size=0x80) addr:0x02004100
func_02005420 kind:function(thumb,size=0x80) addr:0x02004180
DataB kind:bss addr:0x02005000
SDK_AUTOLOAD_DTCM_START kind:data(any) addr:0x02fe0000
""",
    "config/linker_symbols.toml": "# stack sizes\nSDK_IRQ_STACKSIZE = 0x800\nSDK_SYS_STACKSIZE = 0x1800\n",
    "compile_flags.txt": "-Iinclude\n-std=c99\n",
    "include/b.h": "extern int DataB;\nvoid FuncB(void);\n",
    "src/a.c": ('#include "b.h"\n\nextern char SDK_IRQ_STACKSIZE[];\n\n'
                'void FuncA(void) {\n    DataB = (int)SDK_IRQ_STACKSIZE;\n}\n'),
    "src/b.c": '#include "b.h"\n\nint DataB;\n\nvoid FuncB(void) {\n}\n',
    "src/c.c": "void Victim(void) {\n}\n\nvoid func_02005420(void) {\n}\n",
}


class BuildOnPokebw2Test(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        for rel, text in FILES.items():
            path = self.root / rel
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
        self.saved = (closure.ROOT, closure.SOURCE_TREE)
        closure.ROOT = str(self.root)
        closure.SOURCE_TREE = "game"
        self.idx = closure.Index()
        # a Black address the port might spell (func_02099999) -> Victim's
        self.idx.addr_map = {0x02099999: 0x02004100}

    def tearDown(self):
        closure.ROOT, closure.SOURCE_TREE = self.saved
        self.tmp.cleanup()

    def test_gametree_hands_pokebw2_over(self):
        self.assertTrue(gametree.is_pokebw2(str(self.root)))
        sources = {e["source"]: e for e in gametree.entries(str(self.root))}
        self.assertEqual(sorted(sources), ["src/a.c", "src/b.c", "src/c.c"])
        self.assertEqual(sources["src/b.c"]["objects"], ["DataB"])

    def test_global_declared_in_a_header_is_a_reference(self):
        refs = {name: (klass, detail) for name, klass, detail in self.idx.refs("src/a.c")}
        self.assertEqual(refs["DataB"], ("matched", "src/b.c"))
        sources, open_refs = self.idx.closure(["src/a.c"])
        self.assertEqual(sorted(sources), ["src/a.c", "src/b.c"])
        # a link constant is reported, with its value, as it is for Black
        self.assertEqual(open_refs, {("SDK_IRQ_STACKSIZE", "const", "0x00000800"): ["src/a.c"]})

    def test_link_constants(self):
        lcs = closure.pokebw2_link_constants(str(self.root), "b2_us")
        # the SDK's names; the rest are the modules' section bounds (delinks.txt)
        self.assertEqual({k: v for k, v in lcs.items() if k.startswith("SDK_")},
                         {"SDK_IRQ_STACKSIZE": 0x800, "SDK_SYS_STACKSIZE": 0x1800,
                          "SDK_AUTOLOAD_DTCM_START": 0x02FE0000})
        self.assertTrue(all(re.match(r"(ARM9|ITCM|DTCM|LTD_AUTOLOAD_\d+|OV\d+)_[A-Z]+_(START|END)$", k)
                            for k in lcs if not k.startswith("SDK_")))
        refs = {name: (klass, detail) for name, klass, detail in self.idx.refs("src/a.c")}
        self.assertEqual(refs["SDK_IRQ_STACKSIZE"], ("const", "0x00000800"))
        # a pokebw2 object under an SDK_ name is still the link constant
        self.idx.defines["SDK_AUTOLOAD_DTCM_START"] = "src/b.c"
        self.assertEqual(self.idx.classify("src/a.c", "SDK_AUTOLOAD_DTCM_START"),
                         ("const", "0x02FE0000"))

    def test_gamespell_reads_black_spellings(self):
        addr_of, old = gamespell.black2_readers(str(self.root), "b2_us")
        # pokebw2 keeps func_02005420: a Black 2 address, read as it is
        self.assertEqual(addr_of("func_02005420"), 0x02005420)
        # a Black address the committed table knows: its Black 2 address
        table = bw2_addrmap.read_table(TOOLS / "bw2_addrmap.tsv")
        self.assertEqual(addr_of("func_02030F04"), table[0x02030F04])
        self.assertIsNone(addr_of("func_0DEADBEE"))
        self.assertIsNone(addr_of("FuncA"))
        # no pair of the name table is defined in this small checkout ...
        self.assertNotIn("TCBL_PopFreeTask", old)
        # ... until Black 2's name for it is: the pair gives its address
        sym = self.root / "config/b2_us/arm9/symbols.txt"
        sym.write_text(sym.read_text(encoding="utf-8")
                       + "GFL_TCBExManagerGetReadyTask kind:function(thumb,size=0x10) addr:0x02004190\n",
                       encoding="utf-8")
        _addr_of, old = gamespell.black2_readers(str(self.root), "b2_us")
        self.assertEqual(old["TCBL_PopFreeTask"], 0x02004190)
        with self.assertRaises(SystemExit):
            gamespell.black2_readers(str(self.root), "b2_jp")

    def test_gamespell_port_copy_takes_the_black2_name(self):
        # the port's copy of Black's func_02099999 is Victim's, Black 2's name
        path = str(Path(gamespell.PORT_ROOT) / "stubs" / "reimpl_02099999.c")
        sources = {path: "void func_02099999(void) {\n}\n"}
        definer = {"func_02099999": path}
        game_at = {0x02004100: "Victim"}
        addr_of = {"func_02099999": 0x02004100}.get
        out = gamespell.port_copies(sources, definer, {}, game_at, {"Victim"}, {},
                                    {"stubs/reimpl_02099999.c"}, set(), addr_of)
        self.assertEqual(out, {"func_02099999": "Victim"})
        # read raw, the spelling would name no Black 2 function
        self.assertEqual(gamespell.port_copies(sources, definer, {}, game_at, {"Victim"}, {},
                                               {"stubs/reimpl_02099999.c"}, set()), {})

    def test_func_spellings_are_black_addresses(self):
        self.assertEqual(self.idx._name_addr("func_02099999"), 0x02004100)
        # Victim's own Black 2 address is not a Black address the table knows
        self.assertIsNone(self.idx._name_addr("func_02004100"))

    def test_pokebw2_func_names_are_black2_addresses(self):
        # pokebw2 keeps func_02005420 (a Black 2 function); a shim spells
        # func_02005420 for an unrelated Black function.
        self.assertIn("func_02005420", self.idx.native_addr_names)
        # read raw, as pokebw2 spells it (a Black 2 address), never translated
        self.assertEqual(self.idx._name_addr("func_02005420"), 0x02005420)
        self.assertTrue(bootlink.native_addr_name(self.idx, "func_02005420"))
        self.assertFalse(bootlink.port_defines(self.idx, "func_02005420", 0x02004180,
                                               {"func_02005420"}, set(), set()))

    def test_cut_only_by_a_translated_address(self):
        shims = {"func_02004100", "func_02099999"}
        # Victim is at Black 2 0x02004100: the shim's func_02004100 is a Black
        # address, so only the translated address set cuts it.
        self.assertFalse(bootlink.port_defines(self.idx, "Victim", 0x02004100, shims, set(), set()))
        self.assertTrue(bootlink.port_defines(self.idx, "Victim", 0x02004100, shims,
                                              {0x02004100}, set()))
        self.idx.addr_map = None    # the aletheia reading spells the address
        self.assertTrue(bootlink.port_defines(self.idx, "Victim", 0x02004100, shims, set(), set()))

    def test_whole_unit_exclusions(self):
        rows = ["src/c.c", "lib/x.c", "src/matched/arm9/func_02005124.c"]
        # pokebw2: every row is a unit the port replaces whole
        self.assertEqual(bootlink.game_exclusions(self.idx, rows), set(rows))
        # aletheia: only the src/game rows (the src/matched ones are cut by name)
        self.idx.addr_map = None
        self.assertEqual(bootlink.game_exclusions(self.idx, rows + ["src/game/arm9/crt0.c"]),
                         {"src/game/arm9/crt0.c"})

    def test_table_version(self):
        # a version with no committed address table is refused; each version
        # has its own (bw2_addrmap.table_path)
        os.environ["EIDOS_BW2_VERSION"] = "b2_jp"
        try:
            with self.assertRaises(SystemExit):
                closure.Index()
        finally:
            del os.environ["EIDOS_BW2_VERSION"]
        self.assertEqual(bw2_addrmap.table_path("b2_us").name, "bw2_addrmap.tsv")
        self.assertEqual(bw2_addrmap.table_path("w2_us").name, "bw2_addrmap_w2_us.tsv")

    def test_no_match_by_a_coinciding_address(self):
        self.assertEqual(bootlink.defined_addr(self.idx, "src/c.c", "Victim"), 0x02004100)
        self.assertNotIn("func_02004100", bootlink.defined_names(self.idx, "src/c.c"))


    def test_declared_rows_take_black2_addresses(self):
        path = self.root / "declared_set.txt"
        path.write_text("# address\tname\tregion\tevents\n"
                        "0x02099999\tVICTIM_Hook\tarm9\tsave.begin\n"
                        "0x02088888\tNOT_Mapped\tarm9\n"
                        "0x021D0000\tOV_Hook\tov010\n", encoding="utf-8")
        saved = bootlink.DECLARED_SET
        bootlink.DECLARED_SET = str(path)
        try:
            kept, dropped = bootlink.declared_rows(self.idx)
            self.assertEqual(kept, [(0x02004100, "VICTIM_Hook", "arm9", ["save.begin"])])
            self.assertEqual([row[1] for row in dropped], ["NOT_Mapped", "OV_Hook"])
            # Black: the file's own rows, nothing left out
            self.idx.addr_map = None
            kept, dropped = bootlink.declared_rows(self.idx, "arm9")
            self.assertEqual([row[0] for row in kept], [0x02099999, 0x02088888])
            self.assertEqual(dropped, [])
        finally:
            bootlink.DECLARED_SET = saved


    def test_prototype_reads_types_from_include_dirs(self):
        import ovlink
        (self.root / "include" / "gfl").mkdir(parents=True)
        (self.root / "include" / "gfl" / "heap.h").write_text(
            "typedef unsigned short u16;\ntypedef u16 HeapID;\n", encoding="utf-8")
        unit = self.root / "src" / "setup.c"
        unit.write_text('#include "gfl/heap.h"\n\nvoid *Setup_Create(HeapID heapId) {\n    return 0;\n}\n',
                        encoding="utf-8")
        saved = list(ovlink.INCLUDE_DIRS)
        try:
            ovlink.INCLUDE_DIRS[:] = []
            ovlink._INC_TYPEDEFS.clear()
            self.assertIsNone(bootlink.definition_signature(str(unit), "Setup_Create"))
            ovlink.INCLUDE_DIRS[:] = [str(self.root / "include")]
            ovlink._INC_TYPEDEFS.clear()
            self.assertEqual(bootlink.definition_signature(str(unit), "Setup_Create"),
                             ("void *", ("unsigned short",)))
        finally:
            ovlink.INCLUDE_DIRS[:] = saved
            ovlink._INC_TYPEDEFS.clear()


class InlineAsmTest(unittest.TestCase):
    """sdk/inline/: an asm body kept in its unit as C (gamecut.inline_definition)."""
    POKEBW2 = ("static u16 rtcInitialized;\nstatic RTCWork rtcWork;\nstatic void RtcWaitBusy(void);\n\n"
               "void RTC_Wait(void) {\n    RtcWaitBusy();\n}\n\n"
               "static asm void RtcWaitBusy(void) {\n    ldr ip, =rtcWork.lock\n@loop:\n    ldr r0, [ip]\n"
               "    cmp r0, #1\n    beq @loop\n    bx lr\n}\n\nint After(void) {\n    return 1;\n}\n")
    BLACK = ("asm void RtcWaitBusy(void)\n{\n    ldr ip, =g_0215142C\nloc_02088ED8:\n    ldr\tr0, [ip]\n"
             "    cmp\tr0, #1\n    beq loc_02088ED8\n    bx\tlr\n}\n")

    def test_pokebw2_body_stays_in_the_unit(self):
        import gamecut
        out, cut = gamecut.cut(self.POKEBW2, set(), True)
        self.assertEqual(cut, [])
        self.assertIn("static void RtcWaitBusy(void) {\n    while (*(volatile u32 *)&rtcWork.lock == 1u)", out)
        self.assertNotIn("ldr ip", out)
        self.assertEqual(out.count("\n"), self.POKEBW2.count("\n"))
        self.assertIn("static void RtcWaitBusy(void);", out)

    def test_other_bodies_are_cut(self):
        import gamecut
        # Black's asm reads g_0215142C: not the body sdk/inline/ names
        self.assertEqual(gamecut.cut(self.BLACK, set(), True)[1], ["RtcWaitBusy"])
        # a name the port defines is cut whatever its body
        self.assertEqual(gamecut.cut(self.POKEBW2, {"RtcWaitBusy"}, True)[1], ["RtcWaitBusy"])

    def test_kept_files_load(self):
        import gamecut
        gamecut._INLINE = None
        loaded = gamecut._load_inline()
        self.assertIn("RtcWaitBusy", loaded)
        for name, rows in loaded.items():
            for norm, definition, _path in rows:
                self.assertTrue(norm)
                self.assertIn(name + "(", definition)

    def test_static_asm_prototype_loses_asm(self):
        import gamecut
        text = ("static asm void Handler(void *arg);\n\nvoid Use(void) {\n    Handler(0);\n}\n\n"
                "static asm void Handler(void *arg) {\n    bx lr\n}\n")
        out, cut = gamecut.cut(text, set(), True)
        self.assertEqual(cut, ["Handler"])
        self.assertNotIn("asm", out)
        self.assertIn("void Handler(void *arg);", out)
        self.assertEqual(out.count("\n"), text.count("\n"))


class Bw2OnlySourcesTest(unittest.TestCase):
    """Black's generators read sdk/*.c with both branches of every #ifdef: a
    definition there under pokebw2's names would stop Black's units binding
    them to the image (tools/armdata.py).  Black 2's own storage lives in
    sdk/bw2/, which Black never reads."""

    BW2_NAMES = ("OS_IRQTable", "OSi_IrqCallbackInfo")

    def test_bw2_names_are_not_defined_in_shared_sources(self):
        import re
        sdk = TOOLS.parent / "sdk"
        for path in sorted(sdk.glob("*.c")):
            text = path.read_text(encoding="latin-1")
            for name in self.BW2_NAMES:
                self.assertIsNone(
                    re.search(r"^[A-Za-z_][\w \t*]*\b%s\s*\[" % name, text, re.M),
                    "%s defines %s: move it to sdk/bw2/" % (path.name, name))

    def test_bw2_storage_defines_them(self):
        text = (TOOLS.parent / "sdk" / "bw2" / "os_irq_tables.c").read_text(encoding="utf-8")
        for name in self.BW2_NAMES:
            self.assertIn(name + "[", text)


class IncludedDeclarationsTest(unittest.TestCase):
    """closure.included_declarations: `#include <...>` is followed only
    through the build's include directories (pokebw2's own libc headers)."""

    def test_angle_includes(self):
        with tempfile.TemporaryDirectory() as d:
            inc = os.path.join(d, "include")
            os.makedirs(inc)
            Path(inc, "string.h").write_text("void *memcpy(void *d, const void *s, unsigned n);\n")
            Path(inc, "game.h").write_text("int Game(void);\n")
            unit = Path(d, "unit.c")
            unit.write_text('#include <string.h>\n#include "game.h"\nvoid F(void) { }\n')
            with_dirs = closure.included_declarations(str(unit), [inc])
            self.assertIn("memcpy", with_dirs)
            self.assertIn("Game", with_dirs)
            # no include directories (aletheia): the angle include is the host's
            self.assertEqual(closure.included_declarations(str(unit)), set())


class DataCutTest(unittest.TestCase):
    """An object a shim defines: the unit's copy declares it (gamecut.extern_data)."""
    UNIT = ("#include \"os.h\"\n\nOSThreadInfo OSi_ThreadInfo;\nstatic OSThread OSi_Idle;\n"
            "extern int Other;\nint Table[4] = {\n    1, 2,\n    3, 4,\n};\nint a, b;\n"
            "void (*Hook)(void);\ntypedef int Word;\n\n"
            "OSThread *OS_GetCurrentThread(void) {\n    int local = 1;\n    return OSi_ThreadInfo.current;\n}\n")

    def test_data_definitions(self):
        import gamecut
        self.assertEqual(sorted(gamecut.data_definitions(self.UNIT)), ["OSi_ThreadInfo", "Table"])

    def test_cut_declares_the_object(self):
        import gamecut
        out, cut = gamecut.cut(self.UNIT, {"OSi_ThreadInfo", "Table", "OS_GetCurrentThread"}, True)
        self.assertEqual(cut, ["OS_GetCurrentThread"])
        self.assertIn("extern OSThreadInfo OSi_ThreadInfo;\n", out)
        self.assertIn("extern int Table[4];\n", out)
        self.assertNotIn("3, 4", out)
        self.assertIn("static OSThread OSi_Idle;", out)
        # a static with a trailing attribute macro, asked for by name
        unit = "static SNDCommand sCommandArray[256] ATTRIBUTE_ALIGN(32);\nstatic int other;\n"
        out2, _ = gamecut.cut(unit, {"sCommandArray"}, True)
        self.assertIn("extern SNDCommand sCommandArray[256] ATTRIBUTE_ALIGN(32);", out2)
        self.assertIn("static int other;", out2)
        self.assertEqual(out.count("\n"), self.UNIT.count("\n"))

    def test_awkward_definitions(self):
        import gamecut
        text = ("int tent;\nint tent = 3;\n#if A\nint arm = 1;\n#else\nint arm = 2;\n#endif\n"
                "int imp[] = {1, 2};\nint cm // note\n = 3;\nconst static int cs = 1;\n"
                "u8 al[32] __attribute__((aligned(32)));\n")
        out, _ = gamecut.cut(text, {"tent", "arm", "cm", "al", "imp", "cs"}, True)
        self.assertEqual(out.count("extern int tent;"), 2)
        self.assertEqual(out.count("extern int arm;"), 2)
        self.assertIn("extern int cm;", out)
        self.assertIn("extern u8 al[32] __attribute__((aligned(32)));", out)
        # an implicit size stays as it is; a static a shim defines too is
        # the shim's (pokebw2's sCommandArray, sdk/bw2/snd_bw2.c)
        self.assertIn("int imp[] = {1, 2};", out)
        self.assertIn("extern const int cs;", out)
        self.assertNotIn("static", out)
        self.assertEqual(out.count("\n"), text.count("\n"))

    def test_no_drop_no_change(self):
        import gamecut
        self.assertEqual(gamecut.cut(self.UNIT, set(), True)[0], self.UNIT)

    def test_longer_inline_definition_is_refused(self):
        import gamecut
        saved = gamecut._INLINE
        try:
            gamecut._INLINE = {"Spin": [(gamecut._norm_asm("bx lr"),
                                         "void Spin(void) {\n\n\n\n}", "sdk/inline/Spin.c")]}
            with self.assertRaises(SystemExit):
                gamecut.cut("asm void Spin(void) {\n    bx lr\n}\n", set(), True)
        finally:
            gamecut._INLINE = saved


class AddrmapTest(unittest.TestCase):
    BW1 = {("arm9", 0x02010000): {"region": "arm9", "addr": 0x02010000, "name": "OS_Same", "file": "x.c"},
           ("arm9", 0x02010100): {"region": "arm9", "addr": 0x02010100, "name": "GAME_Old", "file": "y.c"},
           ("arm9", 0x02010200): {"region": "arm9", "addr": 0x02010200, "name": "GAME_Gone", "file": "y.c"},
           ("ov010", 0x021D0000): {"region": "ov010", "addr": 0x021D0000, "name": "Ov", "file": "o.c"}}
    BW2 = {"OS_Same": {"module": "main", "addr": 0x02020000, "file": "a.c"},
           "Game_New": {"module": "main", "addr": 0x02020100, "file": "b.c"}}
    NAMES = {"GAME_Old": {"bw1_name": "GAME_Old", "bw2_name": "Game_New", "review": "ok"}}

    def test_build_and_read(self):
        addrs = [0x02010000, 0x02010100, 0x02010200, 0x021D0000, 0x02030000]
        rows = bw2_addrmap.build(addrs, self.BW1, self.BW2, self.NAMES)
        status = {row["bw1_addr"]: row["status"] for row in rows}
        self.assertEqual(status, {0x02010000: "by_name", 0x02010100: "by_table",
                                  0x02010200: "not_in_pokebw2", 0x02030000: "unknown_in_aletheia"})
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "map.tsv"
            bw2_addrmap.write_table(path, rows)
            self.assertEqual(bw2_addrmap.read_table(path),
                             {0x02010000: 0x02020000, 0x02010100: 0x02020100})

    def test_bad_header(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "map.tsv"
            path.write_text("a\tb\n", encoding="utf-8")
            with self.assertRaises(bw2_manifest.LayoutError):
                bw2_addrmap.read_table(path)

    def test_kept_table_reads(self):
        table = bw2_addrmap.read_table(TOOLS / "bw2_addrmap.tsv")
        self.assertGreater(len(table), 300)
        # sdk/asm/func_0207ADC4.c is MTX_Identity33_; it moved on Black 2
        self.assertIn(0x0207ADC4, table)
        self.assertNotEqual(table[0x0207ADC4], 0x0207ADC4)


    def test_kept_table_covers_the_declared_set(self):
        table = bw2_addrmap.read_table(TOOLS / "bw2_addrmap.tsv")
        declared = bw2_addrmap.declared_addresses(TOOLS.parent)
        self.assertGreater(len(declared), 50)
        self.assertEqual([hex(a) for a in declared if a not in table], [])


class PortSpellingScanTest(unittest.TestCase):
    """bootlink.scan_file with the gamespell.h pairs: a Black 2 port source is
    scanned as the compiler sees it (the wrapper forces the header in), so its
    func_02060A08 defines AllocFromHead and the link stubs nothing for it."""

    def test_dict_rename_defines_the_spelled_name(self):
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "reimpl.c"
            src.write_text("void *func_02060A08(void *h, int n, int a)\n"
                           "{ return func_020606A8(h); }\n", encoding="utf-8")
            scan = bootlink.scan_file(str(src), rename={
                "func_02060A08": "AllocFromHead", "func_020606A8": "FindContainHeap",
                "func_0206": "never"})
            self.assertIn("AllocFromHead", scan.defined)
            self.assertNotIn("func_02060A08", scan.defined)
            self.assertIn("FindContainHeap", scan.references(lambda n: True)[0])
            # no pairs: the file as written
            self.assertIn("func_02060A08", bootlink.scan_file(str(src), rename={}).defined)
            self.assertIn("func_02060A08", bootlink.scan_file(str(src)).defined)


class Bw2LinkConstantsTest(unittest.TestCase):
    """closure.pokebw2_link_constants reads the section bounds from each
    module's delinks.txt, and bootlink keeps only the names a source reads."""

    def test_section_bounds_from_delinks(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "config").mkdir()
            (root / "config" / "linker_symbols.toml").write_text(
                "# stacks\nSDK_IRQ_STACKSIZE = 0x800\n", encoding="utf-8")
            for mod, rows in (("arm9", "    .ctor       start:0x0209907c end:0x0209907c kind:rodata\n"),
                              ("arm9/itcm", "    .bss        start:0x01ff93a0 end:0x01ff93a0 kind:bss\n"),
                              ("arm9/overlays/ov290",
                               "    .bss        start:0x021fd080 end:0x021fd080 kind:bss\n")):
                d = root / "config" / "b2_us" / mod
                d.mkdir(parents=True)
                (d / "delinks.txt").write_text(rows + "\nsrc/x.c:\n    .text start:0x1 end:0x2\n",
                                               encoding="utf-8")
            lcs = closure.pokebw2_link_constants(str(root), "b2_us")
            self.assertEqual(lcs["SDK_IRQ_STACKSIZE"], 0x800)
            self.assertEqual(lcs["ARM9_CTOR_START"], 0x0209907C)
            self.assertEqual(lcs["ITCM_BSS_END"], 0x01FF93A0)
            self.assertEqual(lcs["OV290_BSS_END"], 0x021FD080)
            # the per-file rows after the section list are not sections
            self.assertNotIn("ARM9_TEXT_START", lcs)
            (root / "lib").mkdir()
            (root / "lib" / "a.c").write_text("return OV290_BSS_END;\n", encoding="utf-8")
            used = bootlink.used_link_constants(lcs, str(root))
            # SDK_IRQ_STACKSIZE: no source of this checkout names it
            self.assertEqual(set(used), {"OV290_BSS_END"})


class ShimSpellingsTest(unittest.TestCase):
    """bootlink.Shims with gamespell.h's pairs (Black 2's generate) and
    without them (Black's, and Black 2's plan)."""

    def test_shim_defines_the_spelled_name(self):
        class Idx:
            sources = {}
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "os_arena.c"
            src.write_text("void *sub_02086788(unsigned id) { return 0; }\n", encoding="utf-8")
            spelled = bootlink.Shims(Idx(), [str(src)], spellings={"sub_02086788": "OS_AllocFromArenaLo"})
            self.assertIn("OS_AllocFromArenaLo", spelled.defines)
            self.assertNotIn("sub_02086788", spelled.defines)
            plain = bootlink.Shims(Idx(), [str(src)])
            self.assertIn("sub_02086788", plain.defines)


class OvlinkPokebw2Test(unittest.TestCase):
    """tools/ovlink.py's Pokebw2 index: the overlay row from the module's
    sections, the linker's veneers from symbols and relocs, the image's
    pointer words outside the C units, and the scan without BUGFIX."""

    def setUp(self):
        import ovlink
        self.ovlink = ovlink

    def test_overlay_row(self):
        row = self.ovlink.Pokebw2._overlay_row(7, {
            ".text": {"start": 0x100, "end": 0x180},
            ".ctor": {"start": 0x180, "end": 0x188},
            ".data": {"start": 0x188, "end": 0x1a0},
            ".bss": {"start": 0x1a0, "end": 0x1c0}})
        self.assertEqual((row["ram_start"], row["code_size"]), (0x100, 0xa0))
        self.assertEqual((row["bss_start"], row["bss_size"]), (0x1a0, 0x20))
        # two initialisers and the zero word dsd leaves out of .ctor
        self.assertEqual(row["static_init_count"], 3)

    def _index(self, root, functions, relocs, units=()):
        al = object.__new__(self.ovlink.Pokebw2)
        al.root, al.version = str(root), "b2_us"
        al._manifest = {"modules": [{"kind": "overlay", "id": 5, "functions": functions,
                                     "units": list(units)}]}
        al._c_ranges = {5: sorted((r["start"], r["end"]) for u in units
                                  if u["path"].endswith(".c") for r in u["sections"].values())}
        d = root / "config" / "b2_us" / "arm9" / "overlays" / "ov005"
        d.mkdir(parents=True)
        (d / "relocs.txt").write_text("".join(
            "from:0x%08x kind:load to:0x%08x module:overlay(5)\n" % kv for kv in relocs)
            + "from:0x00000010 kind:thumb_call to:0x00000070 module:overlay(5)\n",
            encoding="utf-8")
        return al

    def test_veneers(self):
        with tempfile.TemporaryDirectory() as tmp:
            al = self._index(Path(tmp), [
                {"name": "func_ov005_00000070", "addr": 0x70, "mode": "thumb", "size": 2},
                {"name": "func_ov005_00000074", "addr": 0x74, "mode": "arm", "size": 12},
                # a named function of the same shape is the C's, not a veneer
                {"name": "Real_Function", "addr": 0x80, "mode": "arm", "size": 12},
            ], [(0x7c, 0x021BC71D), (0x88, 0x02000001)])
            self.assertEqual(al.veneers(), {0x74: 0x021BC71D, 0x70: 0x021BC71D})

    def test_short_arm_veneer(self):
        with tempfile.TemporaryDirectory() as tmp:
            al = self._index(Path(tmp), [
                {"name": "func_ov005_00000068", "addr": 0x68, "mode": "arm", "size": 8},
            ], [(0x6c, 0x02700938)])
            self.assertEqual(al.veneers(), {0x68: 0x02700938})

    def test_index_class(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "config").mkdir()
            self.assertIs(self.ovlink.index_class(str(root)), self.ovlink.Pokebw2)
            (root / "layout").mkdir()
            self.assertIs(self.ovlink.index_class(str(root)), self.ovlink.Aletheia)

    def test_summary_keeps_every_overlay_row(self):
        rep = ["ovlink: 3 overlays", "ovlink: header two",
               "ov001  0x00000000..0x00000010  units 1  statics 2  named from outside their unit 0",
               "ov002  0x00000010..0x00000020  units 1",
               "ov003  0x00000020..0x00000030  units 1",
               "  ov001 excluded x.c: mwcc asm body"]
        self.assertEqual(self.ovlink.summary_lines(rep), rep[:5])

    def test_sinits_from_the_ctor_words(self):
        with tempfile.TemporaryDirectory() as tmp:
            al = self._index(Path(tmp), [], [(0x180, 0x111), (0x184, 0x221), (0x200, 0x999)])
            al._sections = {5: {".ctor": {"start": 0x180, "end": 0x188}}}
            # the .ctor words in table order, Thumb bit kept; other words are not initialisers
            self.assertEqual(al.sinits(5), [0x111, 0x221])
            al._sections = {5: {}}
            self.assertEqual(al.sinits(5), [])

    def test_other_overlay_name_resolves(self):
        al = object.__new__(self.ovlink.Pokebw2)
        al.sdk_by_name = {"FieldActor_AddWPosition": [(0x0215E9FC, "ov012")]}
        link = object.__new__(self.ovlink.Link)
        link.al = al

        class Sc:
            symbols = {}
        # an ov036 unit naming ov012's function: its address there (a trampoline)
        st = type("St", (), {"defs": {}, "ov": type("Ov", (), {"tag": "ov036"})()})()
        self.assertEqual(link.address("FieldActor_AddWPosition", Sc(), st), 0x0215E9FC)

    def test_header_declared_names_are_references(self):
        # pokebw2 declares in headers: a function in a table and another
        # overlay's data, used but never called, are still references,
        # and the index says which of them is code
        with tempfile.TemporaryDirectory() as tmp:
            inc = Path(tmp) / "include"
            inc.mkdir()
            (inc / "g.h").write_text(
                "void AspertiaCity_Init(void *m);\n"
                "extern const int BAG_PROC_FUNCTIONS[3];\n", encoding="utf-8")
            src = Path(tmp) / "src" / "gimmick.c"
            src.parent.mkdir()
            text = ('#include "g.h"\n'
                    "static void *const t[] = { AspertiaCity_Init };\n"
                    "const void *bag(void) { return BAG_PROC_FUNCTIONS; }\n")
            src.write_text(text, encoding="utf-8")
            sc = self.ovlink.Scan(str(src), text)
            al = object.__new__(self.ovlink.Pokebw2)
            al.sdk_by_name = {"AspertiaCity_Init": [(0x021EEC80, "ov112")],
                              "BAG_PROC_FUNCTIONS": [(0x021A0000, "ov142")]}
            al.sdk_at = {("ov112", 0x021EEC80): "AspertiaCity_Init"}
            link = object.__new__(self.ovlink.Link)
            link.al = al
            link.link_defs = {}
            link.link_heads = {}
            link.state = {}
            saved = list(self.ovlink.INCLUDE_DIRS)
            self.ovlink.INCLUDE_DIRS[:] = [str(inc)]
            try:
                names = link.header_refs(sc, set())
            finally:
                self.ovlink.INCLUDE_DIRS[:] = saved
            self.assertEqual(names, {"AspertiaCity_Init", "BAG_PROC_FUNCTIONS"})
            self.assertTrue(link.index_is_code("AspertiaCity_Init"))
            self.assertFalse(link.index_is_code("BAG_PROC_FUNCTIONS"))

    def test_overlapping_window_is_not_the_owner(self):
        # ov170's TrainerAI_Think sits inside ov036's window: ov036 neither
        # owns the name nor gets a stub at its address
        al = object.__new__(self.ovlink.Pokebw2)
        al.sdk_by_name = {"TrainerAI_Think": [(0x0217F6B0, "ov170")],
                          "Own": [(0x0217F700, "ov036")]}
        link = object.__new__(self.ovlink.Link)
        link.al = al
        st = type("St", (), {"ov": type("Ov", (), {"tag": "ov036"})()})()
        self.assertTrue(link.foreign("TrainerAI_Think", st))
        self.assertFalse(link.foreign("Own", st))
        self.assertFalse(link.foreign("Unknown", st))

    def test_dsaddr_rebattle_count(self):
        import dsaddr
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "src" / "field" / "script" / "script_trainer_script.c"
            src.parent.mkdir(parents=True)
            src.write_text("const int REBATTLE_TRAINER_COUNT = 12;\n"
                           "static const u16 s[REBATTLE_TRAINER_COUNT] = { 0 };\n", encoding="utf-8")
            out = Path(tmp) / "copy.c"
            dsaddr.main([str(src), "-o", str(out)])
            text = out.read_text(encoding="utf-8")
            self.assertIn("enum { REBATTLE_TRAINER_COUNT = 12 };", text)
            self.assertNotIn("const int REBATTLE_TRAINER_COUNT", text)
            # the text gone from pokebw2 stops the build
            src.write_text("const int REBATTLE_TRAINER_COUNT = 13;\n", encoding="utf-8")
            with self.assertRaises(SystemExit):
                dsaddr.main([str(src), "-o", str(out)])

    def test_default_exclusions_for_pokebw2(self):
        self.assertTrue(os.path.exists(self.ovlink.DEFAULT_OV_EXCLUSIONS_BW2))
        names = self.ovlink.read_list(self.ovlink.DEFAULT_OV_EXCLUSIONS_BW2)
        self.assertTrue(any(n.startswith("lib/dsprot/src/dsprot_cipher_entry.c") for n in names))

    def test_image_relocs_skip_the_c_units(self):
        with tempfile.TemporaryDirectory() as tmp:
            al = self._index(Path(tmp), [], [(0x104, 0x200), (0x204, 0x300)], units=[
                {"path": "src/a.c", "sections": {".data": {"start": 0x100, "end": 0x110}}},
                {"path": "asm/b.s", "sections": {".data": {"start": 0x200, "end": 0x210}}}])
            # the C's table is compiled host data; the asm unit's word stays
            self.assertEqual(al._image_relocs(5), {0x204: 0x300})

    def test_header_static_inline_declares(self):
        with tempfile.TemporaryDirectory() as tmp:
            inc = Path(tmp) / "inc"
            inc.mkdir()
            (inc / "g3d.h").write_text(
                "void NNS_G3dGlbFlushP(void);\n"
                "static inline void NNS_G3dGlbFlush(void) {\n    NNS_G3dGlbFlushP();\n}\n",
                encoding="utf-8")
            unit = Path(tmp) / "u.c"
            unit.write_text('#include "g3d.h"\nvoid f(void) { NNS_G3dGlbFlush(); }\n',
                            encoding="utf-8")
            names = closure.included_declarations(str(unit), (str(inc),))
            # the unit gets no prototype of its own for either name
            self.assertIn("NNS_G3dGlbFlush", names)
            self.assertIn("NNS_G3dGlbFlushP", names)

    def test_scan_without_bugfix(self):
        text = ("static void A(int *p) {\n    int i;\n#ifdef BUGFIX\n"
                "    for (i = 0; i < 4; i++) {\n#else\n    for (i = 0; i <= 4; i++) {\n"
                "#endif\n        p[i] = 0;\n    }\n}\n\nstatic void B(void) {\n}\n")
        old = self.ovlink.SCAN_WITHOUT_BUGFIX
        try:
            self.ovlink.SCAN_WITHOUT_BUGFIX = True
            sc = self.ovlink.Scan("x.c", text)
        finally:
            self.ovlink.SCAN_WITHOUT_BUGFIX = old
        self.assertEqual({"A", "B"} & sc.func_defs, {"A", "B"})
        self.assertEqual(sc.statics & {"A", "B"}, {"A", "B"})


if __name__ == "__main__":
    unittest.main()

