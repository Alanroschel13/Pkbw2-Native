#!/usr/bin/env python3
"""Map what eidos ties to Pokemon Black onto the pokebw2 decompilation.

eidos names the game's functions in three places, all by Black's (aletheia's)
addresses or names:

  - cmake/*.cmake and CMakeLists.txt list matched files such as
    `src/matched/arm9_sdk/func_02085264.c` (boot seeds, shim-replaced files);
  - stubs/reimpl_<address>.c replace ARM9 functions;
  - stubs/ov/*.c replace overlay functions (`patches: <file> <names>`) and
    list the game symbols they call (`symbols:`, name and address);
  - mod/declared_set.txt lists the functions a mod can hook (`declared`;
    the ARM9 rows: Black's overlays are not Black 2's).

This tool resolves each reference to a function name through aletheia's
layout/function_addrs.tsv and looks the name up in pokebw2's symbols
(tools/bw2_manifest.py). A name found in both is a reference the Black 2
build can carry over by name (`by_name`). A name the table of
tools/bw2_namematch.py pairs (tools/bw2_names.tsv, verdict candidate,
callsite or manual, review not `wrong`) is `by_table`. The rest is the worklist of what
has to be found by behaviour. It only reads the checkouts and the table.

    python3 -I tools/bw2_portmap.py --eidos . --aletheia ../aletheia \\
        --pokebw2 ../pokebw2 --summary -o portmap.json
"""

from __future__ import annotations

import argparse
import csv
import importlib.util
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("bw2_manifest", HERE / "bw2_manifest.py")
bw2_manifest = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(bw2_manifest)

MATCHED_RE = re.compile(
    r"(?P<prefix>\S*?)(?:src/matched/)?(?P<dir>arm9|arm9_sdk|itcm_sdk|twl|twl_sdk)/"
    r"(?:func|sub|unit)_(?P<addr>[0-9A-Fa-f]{8})\.c")
# src/matched/<dir> -> the region aletheia's function_addrs.tsv files it under
MATCHED_REGION = {"arm9": "arm9", "arm9_sdk": "arm9", "itcm_sdk": "arm9_autoload0_ITCM",
                  "twl": "twl", "twl_sdk": "twl"}
REIMPL_RE = re.compile(r"^reimpl_(?P<addr>[0-9A-Fa-f]{8})\.c$")
PATCHES_RE = re.compile(r"^\s*\*\s*patches:\s*(?P<file>\S+)\s+(?P<names>.+?)\s*$")
SYMBOL_LINE_RE = re.compile(r"^\s*\*\s+(?P<name>[A-Za-z_]\w*)\s+0x(?P<addr>[0-9A-Fa-f]{8})\b")
UNNAMED_RE = re.compile(r"^(?:d|func|sub|unk|data|ov\d+)_[0-9A-Fa-f]{6,8}$")


def load_aletheia(root: Path) -> dict[tuple[str, int], dict]:
    """(region, address) -> the function aletheia names there."""
    path = root / "layout" / "function_addrs.tsv"
    if not path.is_file():
        raise bw2_manifest.LayoutError(f"{path} not found: is {root} an aletheia checkout?")
    table = {}
    with path.open(encoding="utf-8", newline="") as handle:
        for number, row in enumerate(csv.DictReader(handle, delimiter="\t"), 2):
            try:
                addr = int(row["address"], 16)
            except (TypeError, ValueError):
                raise bw2_manifest.LayoutError(
                    f"{path}:{number}: cannot read the address {row.get('address')!r}") from None
            entry = {"region": row["region"], "addr": addr, "name": row["name"], "file": row["file"]}
            table[(row["region"], addr)] = entry
            # a Thumb function's address can be written with or without bit 0
            table.setdefault((row["region"], addr & ~1), entry)
    return table


def load_pokebw2(root: Path, version: str) -> dict[str, dict]:
    """Function name -> where pokebw2 defines it (module, address, source file).

    A static name can be defined in more than one file (AllocFromHead in both
    fnd/expheap.c and fnd/frameheap.c). The bare name keeps the first
    definition, as before, and every definition of such a name is also filed
    as `name@source`, the spelling tools/bw2_namematch.py writes for them.
    """
    manifest = bw2_manifest.build_manifest(root, version)
    names: dict[str, dict] = {}
    seen: dict[str, list[dict]] = {}
    for module in manifest["modules"]:
        ranges = []
        for unit in module["units"]:
            text = unit["sections"].get(".text")
            if text is not None:
                ranges.append((text["start"], text["end"], unit["path"]))
        ranges.sort()
        for function in module["functions"]:
            addr = function["addr"]
            source = next((p for s, e, p in ranges if s <= addr < e), None)
            entry = {"module": module["name"], "addr": addr, "file": source}
            names.setdefault(function["name"], entry)
            seen.setdefault(function["name"], []).append(entry)
    for name, entries in seen.items():
        if len(entries) > 1:
            for entry in entries:
                names.setdefault(f"{name}@{entry['file']}", entry)
    return names


def eidos_references(root: Path) -> list[dict]:
    """Every place eidos names a game function of Black, in a fixed order."""
    refs: list[dict] = []
    cmake_files = sorted((root / "cmake").glob("*.cmake")) + [root / "CMakeLists.txt"]
    seen = set()
    for path in cmake_files:
        for match in MATCHED_RE.finditer(path.read_text(encoding="utf-8")):
            # the port's own test trees (tests/ovl_synth) are not Black
            if "tests/" in match["prefix"]:
                continue
            region = MATCHED_REGION[match["dir"]]
            key = (region, int(match["addr"], 16))
            if key in seen:
                continue
            seen.add(key)
            refs.append({"kind": "cmake", "where": path.relative_to(root).as_posix(),
                         "region": region, "addr": key[1]})
    for path in sorted((root / "stubs").glob("reimpl_*.c")):
        match = REIMPL_RE.match(path.name)
        if match:
            refs.append({"kind": "reimpl", "where": path.relative_to(root).as_posix(),
                         "region": "arm9", "addr": int(match["addr"], 16)})
    for path in sorted((root / "stubs" / "ov").glob("*.c")):
        where = path.relative_to(root).as_posix()
        in_symbols = False
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            patches = PATCHES_RE.match(line)
            if patches:
                for name in patches["names"].split():
                    refs.append({"kind": "patch", "where": where, "name": name,
                                 "bw1_file": patches["file"]})
                continue
            if re.match(r"^\s*\*\s*symbols:\s*$", line):
                in_symbols = True
                continue
            if in_symbols:
                symbol = SYMBOL_LINE_RE.match(line)
                if symbol:
                    refs.append({"kind": "symbol", "where": where, "name": symbol["name"],
                                 "addr": int(symbol["addr"], 16)})
                elif not re.match(r"^\s*\*\s*$", line):
                    in_symbols = False
    declared = root / "mod" / "declared_set.txt"
    if declared.is_file():
        for line in declared.read_text(encoding="utf-8").splitlines():
            parts = [p.strip() for p in line.split("#", 1)[0].split("\t")]
            if len(parts) >= 3 and parts[0].startswith("0x") and parts[2] == "arm9":
                refs.append({"kind": "declared", "where": "mod/declared_set.txt",
                             "region": "arm9", "addr": int(parts[0], 16)})
    return refs


def load_names(path: Path | None) -> dict[str, dict]:
    """Black name -> the row of the name table that pairs it, when usable."""
    if path is None or not path.is_file():
        return {}
    lines = path.read_text(encoding="utf-8").splitlines()
    header = lines[0].split("\t") if lines else []
    if "bw1_name" not in header or "bw2_name" not in header:
        raise bw2_manifest.LayoutError(f"{path}: not a name table")
    table = {}
    for line in lines[1:]:
        row = dict(zip(header, line.split("\t")))
        if row.get("verdict") in ("candidate", "callsite", "manual") and row.get("review") != "wrong":
            table[row["bw1_name"]] = row
    return table


def lookup(bw2: dict, name: str) -> dict | None:
    """Where pokebw2 defines `name`; `name@source` also finds the bare name
    when that is its only definition in the symbol table and lives in source
    (a second static of that name, in C only, makes tools/bw2_namematch.py
    write the qualified spelling)."""
    entry = bw2.get(name)
    if entry is None and "@" in name:
        bare, source = name.split("@", 1)
        entry = bw2.get(bare)
        if entry is not None and entry["file"] != source:
            entry = None
    return entry


def resolve(refs: list[dict], bw1: dict, bw2: dict, names: dict | None = None) -> list[dict]:
    names = names or {}
    out = []
    for ref in refs:
        entry = dict(ref)
        name = ref.get("name")
        if name is None:
            known = bw1.get((ref["region"], ref["addr"]))
            if known is None:
                entry["status"] = "unknown_in_aletheia"
                out.append(entry)
                continue
            name = known["name"]
            entry["name"] = name
            entry["bw1_file"] = known["file"]
        row = names.get(name)
        paired = lookup(bw2, row["bw2_name"]) if row is not None else None
        if UNNAMED_RE.match(name):
            entry["status"] = "unnamed"
        elif name in bw2 and not (paired is not None and row.get("verdict") == "manual"
                                   and row.get("review") == "ok"):
            # the same name, unless a reviewed manual row says the name moved
            # (Black's NNSi_GfdAllocLnkVram is Black 2's NNSi_GfdAllocLnkVramAligned)
            entry["status"] = "by_name"
            entry["bw2"] = bw2[name]
        elif paired is not None:
            entry["status"] = "by_table"
            entry["bw2_name"] = row["bw2_name"]
            entry["review"] = row.get("review", "auto")
            entry["bw2"] = paired
        else:
            entry["status"] = "not_in_pokebw2"
        out.append(entry)
    return out


def summary(resolved: list[dict]) -> str:
    kinds = ["cmake", "reimpl", "patch", "symbol", "declared"]
    statuses = ["by_name", "by_table", "not_in_pokebw2", "unnamed", "unknown_in_aletheia"]
    lines = [f"{'':8}" + "".join(f"{s:>21}" for s in statuses) + f"{'total':>8}"]
    for kind in kinds:
        rows = [r for r in resolved if r["kind"] == kind]
        counts = [sum(r["status"] == s for r in rows) for s in statuses]
        lines.append(f"{kind:8}" + "".join(f"{c:>21}" for c in counts) + f"{len(rows):>8}")
    total = [sum(r["status"] == s for r in resolved) for s in statuses]
    lines.append(f"{'all':8}" + "".join(f"{c:>21}" for c in total) + f"{len(resolved):>8}")
    return "\n".join(lines)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--eidos", type=Path, default=HERE.parent, help="eidos tree (default: this one)")
    parser.add_argument("--aletheia", type=Path, required=True, help="aletheia checkout")
    parser.add_argument("--pokebw2", type=Path, required=True, help="pokebw2 checkout")
    parser.add_argument("--version", default="b2_us", help="pokebw2 version: b2_us or w2_us")
    parser.add_argument("--names", type=Path, default=HERE / "bw2_names.tsv",
                        help="name table of tools/bw2_namematch.py (default: tools/bw2_names.tsv)")
    parser.add_argument("-o", "--output", type=Path, help="write the map here as JSON")
    parser.add_argument("--summary", action="store_true", help="print counts")
    args = parser.parse_args(argv)
    try:
        bw1 = load_aletheia(args.aletheia)
        bw2 = load_pokebw2(args.pokebw2, args.version)
        resolved = resolve(eidos_references(args.eidos), bw1, bw2, load_names(args.names))
    except (bw2_manifest.LayoutError, OSError, KeyError) as error:
        print(f"bw2_portmap: {error}", file=sys.stderr)
        return 1
    if args.output is not None:
        args.output.write_text(json.dumps({"version": args.version, "references": resolved},
                                          indent=1) + "\n", encoding="utf-8")
    if args.summary or args.output is None:
        print(summary(resolved))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
