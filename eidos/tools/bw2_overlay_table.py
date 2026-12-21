#!/usr/bin/env python3
"""bw2_overlay_table.py -- the overlay registry's table for Black 2.

tools/overlay_table.py writes `bw_overlay_table_generated` (sdk/overlay.h)
from aletheia's layout; this writes the same C from a pokebw2 checkout
(docs/port-bw2.md, "A tabela de overlays do Black 2"):

  config/<version>/arm9/config.yaml and each overlay's delinks.txt
      the overlays, their windows (.bss apart) and .ctor ranges
  each overlay's symbols.txt     the functions, by address
  each overlay's relocs.txt      the .ctor words: the static initialisers

Every overlay id of the config has a row, the ones without code too, so the
table is indexed by id as the game's is.  What the config does not carry is
the ROM's overlay table: the file id is the overlay id (an NDS ROM's
overlay files come first in its FAT, in id order) and the compression word
is 0; the port reads the decompressed file the extractor wrote
(sdk/overlay_image.c, extract/overlays_dec/y9_NNNN.bin), never these two.

A function is MATCHED when a C unit of the overlay holds it and OPEN
otherwise (an asm unit's, a linker veneer: the linker places those inside
the C units' .text); none is PRESENT: the compiled
overlays (tools/ovlink.py, bw_ovl_install) answer for presence themselves.

    python3 tools/bw2_overlay_table.py --pokebw2 ../pokebw2 --out overlay_table.c
    python3 tools/bw2_overlay_table.py --pokebw2 ../pokebw2 --summary

Addresses, sizes and names only: no game bytes are read or written.
"""

import argparse
import os
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bw2_manifest  # noqa: E402
import overlay_table  # noqa: E402  (emit, the statuses)
from ovlink import Pokebw2  # noqa: E402


def build(root, version):
    """(overlays, funcs, sinits) in tools/overlay_table.py's shapes."""
    idx = Pokebw2(str(root), version)
    manifest = idx._manifest
    mods = {m["id"]: m for m in manifest["modules"] if m["kind"] == "overlay"}
    ids = sorted(mods)
    if ids != list(range(len(ids))):
        raise SystemExit("bw2_overlay_table: the overlay ids are not 0..%d" % (len(ids) - 1))
    veneers = idx.veneers()
    overlays, funcs, sinits = [], {}, []
    for oid in ids:
        mod = mods[oid]
        row = Pokebw2._overlay_row(oid, mod["sections"])
        ctor = mod["sections"].get(".ctor", {"start": 0, "end": 0})
        overlays.append({
            "id": oid, "ram_start": row["ram_start"], "code_size": row["code_size"],
            "bss_size": row["bss_size"],
            "static_init_start": ctor["start"], "static_init_end": ctor["end"],
            "static_init_count": row["static_init_count"],
            "file_id": oid, "compressed_size": 0, "flags": 0,
        })
        c_code = [(r["start"], r["end"]) for u in mod["units"] if u["path"].endswith(".c")
                  for name, r in u["sections"].items() if name == ".text"]
        region = funcs.setdefault("ov%03d" % oid, {})
        for f in mod["functions"]:
            a = f["addr"]
            in_c = a not in veneers and any(lo <= a < hi for lo, hi in c_code)
            region[a] = (f["name"], overlay_table.MATCHED if in_c else overlay_table.OPEN)
        for a in idx.sinits(oid):
            region.setdefault(a & ~1, (None, overlay_table.OPEN))
            sinits.append((oid, a & ~1))
    return overlays, funcs, sinits


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--pokebw2", required=True, help="the pokebw2 checkout")
    ap.add_argument("--version", default=os.environ.get("EIDOS_BW2_VERSION", "b2_us"))
    ap.add_argument("--out", help="C file to write (rewritten only if it changes)")
    ap.add_argument("--summary", action="store_true")
    a = ap.parse_args(argv)
    try:
        overlays, funcs, sinits = build(Path(a.pokebw2), a.version)
    except bw2_manifest.LayoutError as e:
        raise SystemExit("bw2_overlay_table: %s" % e)
    if a.out:
        overlay_table.emit(overlays, funcs, sinits, a.out)
    if a.summary or not a.out:
        nf = sum(len(r) for r in funcs.values())
        nm = sum(1 for r in funcs.values() for _n, s in r.values() if s == overlay_table.MATCHED)
        print("bw2_overlay_table: %d overlays, %d functions (%d in C units), %d static initialisers"
              % (len(overlays), nf, nm, len(sinits)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
