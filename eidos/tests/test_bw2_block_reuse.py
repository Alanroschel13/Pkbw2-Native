"""Black 2's host blocks (sdk/os_alloc.c): a block freed and asked for again
at the same size and alignment comes back at the same address, as the DS heap
gives it (a map change keeps the Field it started on and reads the next map's
through it); other sizes and alignments still get blocks of their own."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

PROBE = r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "port.h"
int main(void) {
    void *a = bw_block_alloc(0x1234, 4), *b, *c, *d;
    memset(a, 0x5a, 0x1234);
    bw_block_free(a);
    /* another size, another alignment: not the kept block */
    b = bw_block_alloc(0x1238, 4);
    c = bw_block_alloc(0x1234, 32);
    assert(b != a && c != a);
    /* the same request: the same block, its size kept */
    d = bw_block_alloc(0x1234, 4);
    assert(d == a && bw_block_size(d) == 0x1234);
    /* freed twice: kept once, handed out once */
    bw_block_free(d);
    bw_block_free(d);
    assert(bw_block_alloc(0x1234, 4) == d);
    assert(bw_block_alloc(0x1234, 4) != d);
    /* a large block goes back to the host */
    a = bw_block_alloc(1024u * 1024u, 4);
    bw_block_free(a);
    bw_block_free(b);
    bw_block_free(c);
    puts("ok");
    return 0;
}
"""


@unittest.skipIf(shutil.which("cc") is None, "no C compiler")
class BlockReuseTest(unittest.TestCase):
    def test_reuse(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "probe.c").write_text(PROBE)
            exe = root / "probe"
            subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-DEIDOS_FAMILY_BW2",
                            "-I", str(ROOT / "sdk"), str(root / "probe.c"),
                            str(ROOT / "sdk" / "os_alloc.c"), "-o", str(exe)], check=True)
            out = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
            self.assertEqual(out.strip(), "ok")


if __name__ == "__main__":
    unittest.main()
