#!/usr/bin/env python3
"""The boot's lists for a pokebw2 checkout: seeds, units replaced whole, port sources.

cmake/boot.cmake keeps the lists tools/bootlink.py plan reads for Black, in
aletheia's paths. With EIDOS_SOURCE_TREE=game most of them are documentation:
the plan cuts a function the port defines from its unit by name
(bootlink.py, plan_game), so a `src/matched/` row of EIDOS_BOOT_SHIM_REPLACED
changes nothing. What the plan does read is

  seeds         NitroMain, and with EIDOS_BOOT_ALL_GAME every unit of the
                ARM9's static module (src/game/arm9/*.c);
  replaced      the src/game units the port replaces whole: crt0.c (the port
                starts the game itself) and app_env.c (the port has no
                wireless, stubs/game_app_env.c);
  port sources  the port's own code compiled into the boot, whose calls into
                the game seed the walk too.

This module writes the same three lists for Black 2, in pokebw2's paths:

  seeds         `main` (Black 2's NitroMain), and with all_game every C unit
                of pokebw2's `main` module;
  replaced      lib/nitro/src/init/crt0.c; src/system/game/game_dsi.c,
                Black 2's app_env.c (stubs/game_dsi_bw2.c, under Black 2's
                names); and lib/nitro/src/fs/fs_overlay_digest.c, which only
                holds the room for the overlays' digests (SDK_OVERLAY_DIGEST):
                left out, the name is a link constant again, as it is for
                Black, and reads the table in the player's own ARM9 image
                beside SDK_OVERLAY_DIGEST_END;
  port sources  sdk/boot/*.c, stubs/game_crt0.c, stubs/game_dsi_bw2.c and
                the heap floor (HEAP_FLOOR): the expanded heap's two
                allocation walks and its free on host blocks, as Black's
                boot takes them where EIDOS_HEAP_MATCHED is off.

The rest of Black's lists is not carried over yet: the stubs/reimpl_ files
stand in for Black functions under Black's names, the heap and TCBL switches
pick Black's files, and the state API's accessors live in Black's overlays.

    python3 tools/bw2_boot.py --pokebw2 ../pokebw2 --out-dir build/bw2boot
    EIDOS_SOURCE_TREE=game python3 tools/bootlink.py plan --aletheia-root ../pokebw2 \\
        --seed-file build/bw2boot/boot_seeds.txt \\
        --exclude-file build/bw2boot/shim_replaced.txt \\
        --port-sources build/bw2boot/port_sources.txt ...
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import bw2_gametree  # noqa: E402
import bw2_manifest  # noqa: E402

# Black 2's NitroMain
SEEDS = ["main"]
# pokebw2 unit -> the port source that stands in for it (paths in eidos), or
# None for a unit left out with no stand-in
REPLACED = {
    "lib/nitro/src/init/crt0.c": "stubs/game_crt0.c",
    "src/system/game/game_dsi.c": "stubs/game_dsi_bw2.c",
    # SDK_OVERLAY_DIGEST[]: fs_overlay.c measures it against the linker label
    # SDK_OVERLAY_DIGEST_END, so both must be link constants (closure.py)
    "lib/nitro/src/fs/fs_overlay_digest.c": None,
}
# The expanded heap on host blocks (EIDOS_HEAP_MATCHED=0, the plan's define):
# pokebw2's own NNS_FndAllocFromExpHeapEx rounds the request and calls
# AllocFromHead / AllocFromTail, which these give (func_02060A08 and
# func_02060ABC, spelled so by gamespell.h) from bw_block_alloc;
# NNS_FndFreeToExpHeap hands the block back to bw_block_free.  The three go
# together: a block from one allocator must go back to the same one.
HEAP_FLOOR = [
    "stubs/reimpl_02060A08.c",
    "stubs/reimpl_02060ABC.c",
    "stubs/reimpl_02060E30.c",
]
# the module whose units EIDOS_BOOT_ALL_GAME seeds (Black's src/game/arm9)
ALL_GAME_MODULE = "main"


def seeds(units: list[dict], all_game: bool = True) -> list[str]:
    out = list(SEEDS)
    if all_game:
        out += sorted(u["source"] for u in units
                      if u["module"] == ALL_GAME_MODULE and u["source"] not in REPLACED)
    return out


def replaced(units: list[dict]) -> list[str]:
    """The units the port replaces whole; each must be one of the checkout's units."""
    known = {u["source"] for u in units}
    missing = sorted(set(REPLACED) - known)
    if missing:
        raise bw2_manifest.LayoutError("no such pokebw2 unit: " + ", ".join(missing))
    return sorted(REPLACED)


# sdk/boot/ shims Black 2 does without: each answers an aletheia split or a
# static, where pokebw2 has the whole unit in C, and some reach Black's own
# addresses, which are other data in Black 2.
#   dwc_memfunc.c  one table over aletheia's three split views; pokebw2's unit
#                  is whole, and its setter is DWC_SetMemFunc (not Black's
#                  DWCi_SetMemFunc), which the shim does not define: the
#                  unit's setter filled its own table and the shim's
#                  DWC_AllocEx called a null allocator (GFL_NetBoot).
#   gx.c           the GX_ResetBankFor* family over Black's gGXState fields
#                  (0x02150E4E...) and Black's static resetBankForX_, a stub
#                  in Black 2 (the boot screens stopped there).
#   os.c           OS_InitException over Black's exception bss (0x02151290).
NOT_FOR_BLACK2 = frozenset({"dwc_memfunc.c", "gx.c", "os.c"})


def port_sources(eidos: Path) -> list[str]:
    out = sorted(str(p) for p in (eidos / "sdk" / "boot").glob("*.c") if p.name not in NOT_FOR_BLACK2)
    out += sorted({str(eidos / p) for p in REPLACED.values() if p is not None})
    out += [str(eidos / p) for p in HEAP_FLOOR]
    missing = [p for p in out if not Path(p).is_file()]
    if missing:
        raise bw2_manifest.LayoutError("missing port source: " + ", ".join(missing))
    return out


def write_lists(out_dir: Path, units: list[dict], eidos: Path, all_game: bool = True) -> dict[str, int]:
    out_dir.mkdir(parents=True, exist_ok=True)
    lists = {"boot_seeds.txt": seeds(units, all_game),
             "shim_replaced.txt": replaced(units),
             "port_sources.txt": port_sources(eidos)}
    for name, rows in lists.items():
        (out_dir / name).write_text("".join(r + "\n" for r in rows), encoding="utf-8")
    return {name: len(rows) for name, rows in lists.items()}


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--pokebw2", type=Path, required=True, help="pokebw2 checkout")
    parser.add_argument("--eidos", type=Path, default=HERE.parent, help="eidos tree (default: this one)")
    parser.add_argument("--version", default="b2_us", help="pokebw2 version: b2_us or w2_us")
    parser.add_argument("--out-dir", type=Path, required=True)
    parser.add_argument("--no-all-game", action="store_true",
                        help="seed main alone (EIDOS_BOOT_ALL_GAME=OFF)")
    args = parser.parse_args(argv)
    try:
        units = bw2_gametree.entries(args.pokebw2, args.version)
        counts = write_lists(args.out_dir, units, args.eidos.resolve(), not args.no_all_game)
    except (bw2_manifest.LayoutError, OSError) as error:
        print(f"bw2_boot: {error}", file=sys.stderr)
        return 1
    print(", ".join(f"{name}: {n}" for name, n in counts.items()))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
