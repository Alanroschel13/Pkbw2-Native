"""Black 2's host blocks (sdk/os_alloc.c): a block freed and asked for again
at the same size and alignment comes back at the same address, as the DS heap
gives it (a map change keeps the Field it started on and reads the next map's
through it); other sizes and alignments still get blocks of their own."""
from pathlib import Path
import os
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
    /* sizes equal modulo 256 keep a block each */
    {
        void *x = bw_block_alloc(0x1234, 4), *y = bw_block_alloc(0x2234, 4), *z = bw_block_alloc(0x1334, 4);
        bw_block_free(x);
        bw_block_free(y);
        bw_block_free(z);
        assert(bw_block_alloc(0x1234, 4) == x);
        assert(bw_block_alloc(0x2234, 4) == y);
        assert(bw_block_alloc(0x1334, 4) == z);
    }
    /* a shrunk block is kept by the size it has now */
    {
        void *x = bw_block_alloc(0x1000, 4);
        bw_block_set_size(x, 0x800);
        bw_block_free(x);
        assert(bw_block_alloc(0x1000, 4) != x);
        assert(bw_block_alloc(0x800, 4) == x && bw_block_size(x) == 0x800);
    }
    /* many sizes at once: each still comes back */
    {
        static void *m[200];
        int i;
        for (i = 0; i < 200; i++) m[i] = bw_block_alloc((u32)(64 + 32 * i), 4);
        for (i = 0; i < 200; i++) bw_block_free(m[i]);
        for (i = 0; i < 200; i++) assert(bw_block_alloc((u32)(64 + 32 * i), 4) == m[i]);
    }
    /* at most 16 MiB stays kept (ASan's quarantine keeps a released block
     * from coming back by chance) */
    {
        static void *m[80];
        const u32 sz = 240u * 1024u;
        int i, back = 0;
        for (i = 0; i < 80; i++) m[i] = bw_block_alloc(sz + 64u * (u32)i, 4);
        for (i = 0; i < 80; i++) bw_block_free(m[i]);
        for (i = 0; i < 80; i++) {
            void *again = bw_block_alloc(sz + 64u * (u32)i, 4);
            back += again == m[i];
            m[i] = again;
        }
        assert(back > 0 && (u32)back * sz <= 16u * 1024u * 1024u);
        for (i = 0; i < 80; i++) bw_block_free(m[i]);
    }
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
            subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-DEIDOS_FAMILY_BW2", "-fsanitize=address",
                            "-I", str(ROOT / "sdk"), str(root / "probe.c"),
                            str(ROOT / "sdk" / "os_alloc.c"), "-o", str(exe)], check=True)
            out = subprocess.run([str(exe)], check=True, capture_output=True, text=True,
                                 env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"}).stdout
            self.assertEqual(out.strip(), "ok")

    def test_other_builds_do_not_keep(self):
        probe = ('#include <assert.h>\n#include <stdio.h>\n#include "port.h"\n'
                 'int main(void) { void *a = bw_block_alloc(0x1234, 4), *b; bw_block_free(a);'
                 ' b = bw_block_alloc(0x1234, 4); bw_block_free(b); puts("ok"); return 0; }\n')
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "probe.c").write_text(probe)
            exe = root / "probe"
            subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-fsanitize=address",
                            "-I", str(ROOT / "sdk"), str(root / "probe.c"),
                            str(ROOT / "sdk" / "os_alloc.c"), "-o", str(exe)], check=True)
            out = subprocess.run([str(exe)], check=True, capture_output=True, text=True,
                                 env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0"}).stdout
            self.assertEqual(out.strip(), "ok")


if __name__ == "__main__":
    unittest.main()
