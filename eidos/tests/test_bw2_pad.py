"""The on-screen buttons of the Black 2 / White 2 runner (engine/boot_bw2/pad.c):
where they show, and that every point of the picture presses at most one
button, or a direction (two for a diagonal) of the cross."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

PROBE = r"""
#include <assert.h>
#include <stdio.h>
#include "input.h"
#include "pad.h"
static u8 px[BW2_PAD_W * BW2_PAD_MAX_H * 4];
static const u32 cross = BW_KEY_UP | BW_KEY_DOWN | BW_KEY_LEFT | BW_KEY_RIGHT;
/* every point presses at most one button, or a direction (two for a
 * diagonal) of the cross; returns what the picture can press */
static u32 sweep(int part, int h) {
    int w = part == BW2_PAD_FULL ? BW2_PAD_W : BW2_PAD_SIDE_W, x, y;
    u32 all = 0;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            u32 m = bw2_pad_hit(part, h, (float)x + 0.5f, (float)y + 0.5f);
            u32 rest = m & ~cross;
            assert(!((m & cross) && rest));
            assert((rest & (rest - 1)) == 0);
            assert(!((m & BW_KEY_UP) && (m & BW_KEY_DOWN)));
            assert(!((m & BW_KEY_LEFT) && (m & BW_KEY_RIGHT)));
            all |= m;
        }
    }
    bw2_pad_draw(part, px, h, BW_KEY_A | BW_KEY_UP | BW2_PAD_LOG, "F12345", "30FPS");
    return all;
}
int main(void) {
    const u32 left = cross | BW_KEY_L | BW_KEY_SELECT;
    const u32 right = BW_KEY_A | BW_KEY_B | BW_KEY_X | BW_KEY_Y | BW_KEY_R | BW_KEY_START | BW2_PAD_LOG;
    int hs[4], k;
    /* portrait: a 20:9 and a 16:9 phone have buttons under the screens;
     * landscape and the desktop's 512 x 768 do not */
    hs[0] = bw2_pad_height(1080, 2400);
    hs[1] = bw2_pad_height(1080, 1920);
    hs[2] = BW2_PAD_MIN_H;
    hs[3] = BW2_PAD_MAX_H;
    assert(hs[0] >= BW2_PAD_MIN_H && hs[1] >= BW2_PAD_MIN_H);
    assert(bw2_pad_height(2400, 1080) == 0 && bw2_pad_height(512, 768) == 0);
    /* landscape: a 20:9 and a 16:9 phone have buttons either side; portrait
     * and the desktop do not */
    assert(bw2_pad_side(2400, 1080) == (2400 - 720) / 2 && bw2_pad_side(1920, 1080) > 0);
    assert(bw2_pad_side(1080, 2400) == 0 && bw2_pad_side(512, 768) == 0);
    assert(bw2_pad_side(1600, 1200) > 0 && bw2_pad_side_h(1600, 1200) >= BW2_PAD_MIN_H);
    assert(bw2_pad_side_h(2400, 1080) >= BW2_PAD_MIN_H && bw2_pad_side_h(1920, 1080) >= BW2_PAD_MIN_H);
    for (k = 0; k < 4; k++) {
        /* every button can be pressed, LOG too */
        assert(sweep(BW2_PAD_FULL, hs[k]) == (0x0FFFu | BW2_PAD_LOG));
    }
    hs[0] = bw2_pad_side_h(2400, 1080);
    hs[1] = bw2_pad_side_h(1920, 1080);
    for (k = 0; k < 4; k++) {
        assert(sweep(BW2_PAD_LEFT, hs[k]) == left);
        assert(sweep(BW2_PAD_RIGHT, hs[k]) == right);
    }
    puts("ok");
    return 0;
}
"""


@unittest.skipIf(shutil.which("cc") is None, "no C compiler")
class PadTest(unittest.TestCase):
    def test_pad(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "probe.c").write_text(PROBE)
            exe = root / "probe"
            subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "sdk"), "-I", str(ROOT / "engine" / "boot_bw2"),
                            str(root / "probe.c"), str(ROOT / "engine" / "boot_bw2" / "pad.c"),
                            "-o", str(exe)], check=True)
            out = subprocess.run([str(exe)], check=True, capture_output=True, text=True).stdout
            self.assertEqual(out.strip(), "ok")


if __name__ == "__main__":
    unittest.main()
