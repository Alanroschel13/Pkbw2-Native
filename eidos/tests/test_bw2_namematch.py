"""tools/bw2_namematch.py: C bodies, call-site pairing and the name table.

    python3 -I -m unittest discover -s tests -p test_bw2_namematch.py
"""

import importlib.util
import tempfile
import unittest
from pathlib import Path

TOOL = Path(__file__).resolve().parent.parent / "tools" / "bw2_namematch.py"
SPEC = importlib.util.spec_from_file_location("bw2_namematch", TOOL)
bw2_namematch = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(bw2_namematch)

SOURCE = """\
/* a comment with a fake head(void) { */
static int helper(int x)
{
    if (x > 3) {
        return x * 2;
    }
    return 0;
}

int caller(void)
{
    int y = helper(4);
    OS_Sleep(y);
    return y;
}

int prototype_only(int x);
"""

HEAP_BODY = "{ if (heap == 0) { return 0; } return heap->size + 0x1C; }"


class FunctionsTest(unittest.TestCase):
    def test_bodies_and_calls(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "unit.c"
            path.write_text(SOURCE, encoding="utf-8")
            found = bw2_namematch.functions(path, with_calls=True)
        self.assertEqual(sorted(found), ["caller", "helper"])
        self.assertEqual(found["caller"][1], ["helper", "OS_Sleep"])
        self.assertIn("0", found["helper"][0])
        self.assertNotIn("x", found["helper"][0])  # identifiers become "I"

    def test_missing_file(self):
        self.assertEqual(bw2_namematch.functions(Path("/nonexistent/unit.c")), {})


class VerdictTest(unittest.TestCase):
    def test_thresholds(self):
        self.assertEqual(bw2_namematch.verdict(0.85, 0.70, "f"), "candidate")
        self.assertEqual(bw2_namematch.verdict(0.85, 0.80, "f"), "weak")   # margin too small
        self.assertEqual(bw2_namematch.verdict(0.79, 0.10, "f"), "weak")   # score too low
        self.assertEqual(bw2_namematch.verdict(0.0, 0.0, None), "none")


class PropagateTest(unittest.TestCase):
    def setUp(self):
        body = bw2_namematch.tokens(HEAP_BODY)
        other = bw2_namematch.tokens("{ for (;;) { a[i] = b[i] ^ c; i++; } }")
        # Black: Main calls Init, Shared, Step; Black 2: main calls SysInit, Shared, Update
        self.bw1 = {
            "Main": ([], ["Init", "Shared", "Step"], "a.c"),
            "Init": (body, [], "a.c"),
            "Step": (body, [], "a.c"),
            "Shared": (body, [], "a.c"),
        }
        self.bw2 = {
            "main": ([], ["SysInit", "Shared", "Update"], "b.c"),
            "SysInit": (body, [], "b.c"),
            "Update": (other, [], "b.c"),
            "Shared": (body, [], "b.c"),
        }

    def test_pairs_by_position(self):
        found = bw2_namematch.propagate({"Main": "main", "Shared": "Shared"}, self.bw1, self.bw2)
        self.assertEqual(found.get("Init"), "SysInit")

    def test_body_guard(self):
        # Step and Update sit in the same place, but their bodies differ
        found = bw2_namematch.propagate({"Main": "main", "Shared": "Shared"}, self.bw1, self.bw2)
        self.assertNotIn("Step", found)

    def test_static_name_in_callers_file(self):
        bw2 = dict(self.bw2)
        bw2["SysInit@b.c"] = bw2.pop("SysInit")
        found = bw2_namematch.propagate({"Main": "main", "Shared": "Shared"}, self.bw1, bw2)
        self.assertEqual(found.get("Init"), "SysInit@b.c")

    def test_known_pairs_not_changed(self):
        known = {"Main": "main", "Shared": "Shared", "Init": "Update"}
        found = bw2_namematch.propagate(known, self.bw1, self.bw2)
        self.assertNotIn("Init", found)
        self.assertEqual(known["Init"], "Update")


class SpellingTest(unittest.TestCase):
    def test_port_spellings_without_a_black2_name(self):
        layout = {("arm9", 0x02010000): {"name": "GAME_Old", "file": "src/game/arm9/y.c"},
                  ("arm9", 0x02010100): {"name": "OS_Same", "file": "src/game/arm9/x.c"},
                  ("ov010", 0x021D0000): {"name": "Ov", "file": "src/game/ov010/o.c"}}
        with tempfile.TemporaryDirectory() as tmp:
            sdk = Path(tmp) / "sdk"
            sdk.mkdir()
            (sdk / "a.c").write_text("void func_02010000(void);\nvoid sub_02010100(void);\n"
                                     "void func_021D0000(void);\n", encoding="utf-8")
            found = bw2_namematch.spelling_names(Path(tmp), layout, {"OS_Same": {}})
        # the overlay address is no static spelling; OS_Same keeps its name
        self.assertEqual(found, [("GAME_Old", "src/game/arm9/y.c")])


class TableTest(unittest.TestCase):
    def row(self, bw1, bw2, review="auto"):
        return {"bw1_name": bw1, "bw2_name": bw2, "score": "0.900", "runner_up": "0.100",
                "verdict": "candidate", "bw1_file": "a.c", "bw2_file": "b.c", "review": review}

    def test_round_trip_and_reviews(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "names.tsv"
            bw2_namematch.write_table(path, [self.row("A", "a", "ok"), self.row("B", "b", "wrong")])
            previous = bw2_namematch.read_table(path)
        rows = [self.row("A", "a"), self.row("B", "c")]
        bw2_namematch.keep_reviews(rows, previous)
        self.assertEqual(rows[0]["review"], "ok")     # same pair: kept
        self.assertEqual(rows[1]["review"], "auto")   # new partner: back to auto

    def test_manual_rows_kept(self):
        manual = self.row("C", "c_by_hand", "ok")
        manual["verdict"] = "manual"
        rows = [self.row("C", "something_else")]
        bw2_namematch.keep_reviews(rows, [manual])
        self.assertEqual(rows[0]["bw2_name"], "c_by_hand")
        self.assertEqual(rows[0]["verdict"], "manual")

    def test_manual_row_for_an_unsearched_name_kept(self):
        manual = self.row("A_Moved", "a_elsewhere", "ok")
        manual["verdict"] = "manual"
        rows = [self.row("B", "b")]
        bw2_namematch.keep_reviews(rows, [manual])
        self.assertEqual([r["bw1_name"] for r in rows], ["A_Moved", "B"])
        self.assertEqual(rows[0]["bw2_name"], "a_elsewhere")

    def test_bad_header(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "names.tsv"
            path.write_text("name\tother\n", encoding="utf-8")
            with self.assertRaises(bw2_namematch.bw2_manifest.LayoutError):
                bw2_namematch.read_table(path)


if __name__ == "__main__":
    unittest.main()
