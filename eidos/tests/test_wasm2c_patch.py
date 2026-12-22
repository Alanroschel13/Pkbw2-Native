"""tools/wasm2c_patch.py: both rewrites, applied once, and a header of
another shape refused untouched."""
import os
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.join(ROOT, "tools", "wasm2c_patch.py")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import wasm2c_patch  # noqa: E402

HEADER = "/* head */\n" + wasm2c_patch.OLD + "\n/* mid */\n" + wasm2c_patch.OLD_LOAD + \
    "\n  DEF_MEM_CHECKS0(name, _, t1, return, t3)\n" + wasm2c_patch.OLD_STORE + \
    "\n  DEF_MEM_CHECKS1(name, _, t1, , void, t2)\n/* tail */\n"


class Wasm2cPatchTest(unittest.TestCase):
    def run_tool(self, text):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "game-impl.h")
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            rc = subprocess.run([sys.executable, TOOL, path], capture_output=True).returncode
            with open(path, encoding="utf-8") as f:
                return rc, f.read()

    def test_both_applied_once(self):
        rc, out = self.run_tool(HEADER)
        self.assertEqual(rc, 0)
        self.assertEqual(out.count("host_code_index(x)"), 1)
        self.assertEqual(out.count("HOST_IO(addr, 0u);"), 2)
        self.assertEqual(out.count("HOST_IO(addr, 1u);"), 1)
        rc2, again = self.run_tool(out)
        self.assertEqual((rc2, again), (0, out))

    def test_partial_header_completed(self):
        half = HEADER.replace(wasm2c_patch.OLD, wasm2c_patch.NEW)
        rc, out = self.run_tool(half)
        self.assertEqual(rc, 0)
        self.assertEqual(out.count("HOST_IO(addr, 0u);"), 2)
        self.assertEqual(out.count("HOST_IO(addr, 1u);"), 1)
        self.assertEqual(out.count("host_code_index(x)"), 1)

    def test_other_shape_refused_untouched(self):
        odd = HEADER.replace("wasm_rt_memcpy", "memcpy")
        rc, out = self.run_tool(odd)
        self.assertNotEqual(rc, 0)
        self.assertEqual(out, odd)


if __name__ == "__main__":
    unittest.main()
