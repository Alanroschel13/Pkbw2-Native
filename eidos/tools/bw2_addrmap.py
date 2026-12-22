#!/usr/bin/env python3
"""Black addresses the port spells in names, translated to Black 2.

The port's own C names many game functions by their Black address:
sdk/asm/func_0207ADC4.c is MTX_Identity33_, a shim calls sub_02018A7C.  The
build reads those spellings as addresses (tools/closure.py, Index._name_addr)
to find the unit that defines the function, to cut a definition a shim
replaces, and to pick an sdk/asm replacement (tools/bootlink.py).  On Black 2
the same address holds some other function, so the address has to be
translated: Black address -> the function aletheia names there -> the same
name in pokebw2, or its pair in tools/bw2_names.tsv -> its Black 2 address.

This tool writes that table for every static-module address (ARM9, its TWL
part, ITCM) spelled in sdk/ and stubs/, and for every arm9 row of mod/declared_set.txt:

    bw1_addr  bw1_name  status  bw2_name  bw2_module  bw2_addr

status is by_name, by_table (tools/bw2_names.tsv), not_in_pokebw2,
unnamed (aletheia itself only has a func_ name) or unknown_in_aletheia;
bw2_name, bw2_module and bw2_addr are "-" unless the name resolved.  The
table is kept in the tree (tools/bw2_addrmap.tsv) so that the build reads it
without an aletheia checkout; tools/closure.py uses it on a pokebw2 checkout.

    python3 -I tools/bw2_addrmap.py --aletheia ../aletheia --pokebw2 ../pokebw2 -o tools/bw2_addrmap.tsv
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import bw2_manifest  # noqa: E402
import bw2_portmap  # noqa: E402

ADDR_SPELLING = re.compile(r"\b(?:func|sub)_0([0-9A-Fa-f]{7})\b")
STATIC_REGIONS = ("arm9", "twl", "arm9_autoload0_ITCM")
STATIC_MODULES = ("main", "itcm", "ltd_autoload_0")
# The version the committed tools/bw2_addrmap.tsv is generated for; the other
# versions have tables of their own (table_path).
TABLE_VERSION = "b2_us"
TABLE_VERSIONS = ("b2_us", "w2_us")


def table_path(version: str) -> Path:
    """The committed table for a pokebw2 version: tools/bw2_addrmap.tsv for
    b2_us, tools/bw2_addrmap_<version>.tsv for the others (White 2's code
    sits at other addresses)."""
    if version not in TABLE_VERSIONS:
        raise SystemExit("bw2_addrmap: no address table for %s (have %s)"
                         % (version, ", ".join(TABLE_VERSIONS)))
    name = "bw2_addrmap.tsv" if version == TABLE_VERSION else "bw2_addrmap_%s.tsv" % version
    return HERE / name

HEADER = ["bw1_addr", "bw1_name", "status", "bw2_name", "bw2_module", "bw2_addr"]


def port_addresses(eidos: Path) -> list[int]:
    """Every address spelled func_/sub_ in sdk/ and stubs/, sorted."""
    found = set()
    for folder in ("sdk", "stubs"):
        for path in sorted((eidos / folder).rglob("*")):
            if path.suffix in (".c", ".h", ".inc") and path.is_file():
                text = path.read_text(encoding="utf-8", errors="replace")
                found.update(int("0" + m, 16) for m in ADDR_SPELLING.findall(text))
    return sorted(found)


def declared_addresses(eidos: Path) -> list[int]:
    """The arm9 rows of mod/declared_set.txt, sorted: tools/bootlink.py gives
    each a slot, and on pokebw2 it finds the row's Black 2 address here."""
    path = eidos / "mod" / "declared_set.txt"
    found = set()
    if path.is_file():
        for line in path.read_text(encoding="utf-8").splitlines():
            parts = [p.strip() for p in line.split("#", 1)[0].split("\t")]
            if len(parts) >= 3 and parts[0].startswith("0x") and parts[2] == "arm9":
                found.add(int(parts[0], 16))
    return sorted(found)


def build(addrs: list[int], bw1: dict, bw2: dict, names: dict) -> list[dict]:
    """One row per address aletheia places in a static module (see the module comment)."""
    rows = []
    for addr in addrs:
        region = next((r for r in STATIC_REGIONS if (r, addr) in bw1), None)
        if region is None:
            # an overlay address, or one aletheia does not list: no static translation
            if not any(key[1] == addr for key in bw1):
                rows.append({"bw1_addr": addr, "bw1_name": "-", "status": "unknown_in_aletheia"})
            continue
        ref = {"kind": "spelling", "region": region, "addr": addr}
        entry = bw2_portmap.resolve([ref], bw1, bw2, names)[0]
        row = {"bw1_addr": addr, "bw1_name": entry.get("name", "-"), "status": entry["status"]}
        target = entry.get("bw2")
        if target is not None:
            row["bw2_name"] = entry.get("bw2_name", entry["name"])
            row["bw2_module"] = target["module"]
            row["bw2_addr"] = target["addr"]
        rows.append(row)
    return rows


def write_table(path: Path, rows: list[dict]) -> None:
    lines = ["\t".join(HEADER)]
    for row in rows:
        bw2_addr = row.get("bw2_addr")
        lines.append("\t".join([
            f"0x{row['bw1_addr']:08X}", row["bw1_name"], row["status"], row.get("bw2_name", "-"),
            row.get("bw2_module", "-"), f"0x{bw2_addr:08X}" if bw2_addr is not None else "-",
        ]))
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def read_table(path: Path) -> dict[int, int]:
    """Black address -> Black 2 address, for the rows that resolved to a static module."""
    path = Path(path)
    lines = path.read_text(encoding="utf-8").splitlines()
    if not lines or lines[0].split("\t") != HEADER:
        raise bw2_manifest.LayoutError(f"{path}: not an address table (expected the header {HEADER})")
    out = {}
    for number, line in enumerate(lines[1:], 2):
        cells = line.split("\t")
        if len(cells) != len(HEADER):
            raise bw2_manifest.LayoutError(f"{path}:{number}: {len(cells)} columns, expected {len(HEADER)}")
        row = dict(zip(HEADER, cells))
        if row["bw2_module"] in STATIC_MODULES:
            try:
                out[int(row["bw1_addr"], 16)] = int(row["bw2_addr"], 16)
            except ValueError:
                raise bw2_manifest.LayoutError(f"{path}:{number}: cannot read an address") from None
    return out


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--eidos", type=Path, default=HERE.parent, help="eidos tree (default: this one)")
    parser.add_argument("--aletheia", type=Path, required=True, help="aletheia checkout (layout/function_addrs.tsv)")
    parser.add_argument("--pokebw2", type=Path, required=True, help="pokebw2 checkout")
    parser.add_argument("--version", default=TABLE_VERSION, help="pokebw2 version: b2_us or w2_us")
    parser.add_argument("--names", type=Path, default=HERE / "bw2_names.tsv", help="name table")
    parser.add_argument("-o", "--output", type=Path, help="write the table here (TSV)")
    args = parser.parse_args(argv)
    try:
        bw1 = bw2_portmap.load_aletheia(args.aletheia)
        bw2 = bw2_portmap.load_pokebw2(args.pokebw2, args.version)
        names = bw2_portmap.load_names(args.names)
    except bw2_manifest.LayoutError as error:
        print(f"bw2_addrmap: {error}", file=sys.stderr)
        return 1
    rows = build(sorted(set(port_addresses(args.eidos)) | set(declared_addresses(args.eidos))), bw1, bw2, names)
    if args.output:
        write_table(args.output, rows)
    counts: dict[str, int] = {}
    for row in rows:
        counts[row["status"]] = counts.get(row["status"], 0) + 1
    static = sum(1 for row in rows if row.get("bw2_module") in STATIC_MODULES)
    print(f"{len(rows)} static addresses: " + ", ".join(f"{v} {k}" for k, v in sorted(counts.items()))
          + f"; {static} land in a Black 2 static module")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
