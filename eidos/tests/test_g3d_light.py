"""engine/g3d/light.c with a normal far from unit length (BW2's opening
sends one): the specular square overflows, and the shininess table must
still be read inside its 128 entries. Built with -O2 and no -fwrapv under
UBSan, which stops on a signed overflow or an index past the array."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

PROBE = r"""
#include <stdio.h>
#include "g3d.h"
int main(void) {
    G3dLight l;
    G3dMtx m = { { 0 } };
    int i;
    g3d_light_init(&l);
    l.use_table = 1;
    for (i = 0; i < 128; i++) l.shine[i] = (u8)i;
    l.color[0] = 0x7FFF;
    l.specular = 0x7FFF;
    l.half[0][0] = -(1 << 30);
    m.m[0] = 1 << 20; m.m[5] = 1 << 12; m.m[10] = 1 << 12;
    printf("%04x\n", (unsigned)g3d_light_normal(&l, &m, 0x1FFu, 1u));
    return 0;
}
"""


@unittest.skipIf(shutil.which("cc") is None, "no C compiler")
class LightTest(unittest.TestCase):
    def test_overflowing_specular(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "probe.c").write_text(PROBE)
            exe = root / "probe"
            flags = ["-fsanitize=undefined", "-fno-sanitize-recover=all"]
            try:
                subprocess.run(["cc", "-std=c11", "-O2", *flags, "-I", str(ROOT / "sdk"),
                                "-I", str(ROOT / "engine" / "g3d"), str(root / "probe.c"),
                                str(ROOT / "engine" / "g3d" / "light.c"), "-o", str(exe)],
                               check=True, capture_output=True, text=True)
            except subprocess.CalledProcessError as e:
                if "sanitize" in e.stderr:
                    self.skipTest("no UBSan here")
                raise
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stderr)


if __name__ == "__main__":
    unittest.main()
