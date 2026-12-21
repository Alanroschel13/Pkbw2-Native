#!/usr/bin/env python3
"""The pokebw2 decompilation as the port's translation units (Black 2 / White 2).

tools/gametree.py turns aletheia's src/game/ into the entries every build
generator reads (tools/closure.py, tools/bootlink.py, tools/ovlink.py,
tools/armdata.py, tools/gamespell.py): one per translation unit, with the
functions it defines and each one's DS address.  This module makes the same
entries from a pokebw2 checkout, so those generators can run on Black 2
without knowing where the facts came from:

    {"name":      the file's stem ("g3d_particle"),
     "address":   the unit's first function address (else its first code
                  address, else 0 for a data-only unit),
     "source":    the path in pokebw2 ("src/gfl/g3d/g3d_particle.c"),
     "isa":       "arm" or "thumb", the mode of the unit's first function,
     "region":    the name aletheia gives the same kind of module: "arm9"
                  for main, "arm9_autoload0_ITCM" for the ITCM autoload,
                  "twl" for the TWL autoload, "ovNNN" for an overlay,
     "status":    "EXACT" (every pokebw2 function matches),
     "functions": the functions the unit's code ranges hold, by address,
     "addresses": each function's DS address,
     "compiler", "flags", "lang": "" (pokebw2 keeps them per build rule),
     "module":    the pokebw2 module ("main", "itcm", "ov007"),
     "isas":      each function's mode,
     "objects":   the data and bss symbols in the unit's other sections}

pokebw2 defines its data in C as well (aletheia's src/game leaves most of it
in the player's image, tools/armdata.py), so a global is found where its unit
defines it; tools/closure.py counts `objects` as definitions.

pokebw2 says which address ranges each source file owns (delinks.txt) and
names every function (symbols.txt); tools/bw2_manifest.py reads both.  A
unit's functions are the function symbols inside its code sections.  A section
the unit's module does not have (`.ltdmain`, code of the TWL autoload that
main's files own) is looked up in the module that has it.  Only C units are
entries: the two assembly files (lib/msl/src/fp/fp_fastI.s,
lib/nitro/src/syscall/secure_area.s) are left out, as gametree.py reads only
.c files.

Reads only the pokebw2 checkout's config/ (never a ROM); standard library only.

    python3 -I tools/bw2_gametree.py --pokebw2 ../pokebw2 --stats
    python3 -I tools/bw2_gametree.py --pokebw2 ../pokebw2 --version w2_us
"""

from __future__ import annotations

import argparse
import bisect
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

import bw2_manifest  # noqa: E402

REGIONS = {"main": "arm9", "itcm": "arm9_autoload0_ITCM", "ltd_autoload_0": "twl"}


def region_of(module: str) -> str:
    """aletheia's name for a pokebw2 module (an overlay keeps its ovNNN)."""
    return REGIONS.get(module, module)


class _Functions:
    """A module's function symbols, sorted by address, for range lookups."""

    def __init__(self, symbols: list[dict]):
        self.symbols = sorted(symbols, key=lambda s: s["addr"])
        self.addrs = [s["addr"] for s in self.symbols]

    def within(self, start: int, end: int) -> list[dict]:
        lo = bisect.bisect_left(self.addrs, start)
        hi = bisect.bisect_left(self.addrs, end)
        return self.symbols[lo:hi]


def entries_from_manifest(manifest: dict) -> list[dict]:
    """The translation-unit entries of a manifest from tools/bw2_manifest.py."""
    modules = manifest["modules"]
    functions = {m["name"]: _Functions(m["functions"]) for m in modules}
    objects = {m["name"]: _Functions(m.get("data_symbols", [])) for m in modules}
    # section name -> the module whose layout declares it (code first)
    code_owner: dict[str, str] = {}
    data_owner: dict[str, str] = {}
    for module in modules:
        for name, section in module["sections"].items():
            owner = code_owner if section.get("kind") == "code" else data_owner
            owner.setdefault(name, module["name"])
    out = []
    for module in modules:
        own = module["sections"]
        for unit in module["units"]:
            if not unit["path"].endswith(".c"):
                continue
            found: list[dict] = []
            data: list[dict] = []
            code_start = None
            for name, rng in unit["sections"].items():
                if name in own:
                    owner = module["name"]
                    is_code = own[name].get("kind") == "code"
                elif name in code_owner:
                    owner, is_code = code_owner[name], True
                elif name in data_owner:
                    owner, is_code = data_owner[name], False
                else:
                    continue
                if not is_code:
                    data.extend(objects[owner].within(rng["start"], rng["end"]))
                    continue
                if code_start is None or rng["start"] < code_start:
                    code_start = rng["start"]
                found.extend(functions[owner].within(rng["start"], rng["end"]))
            found.sort(key=lambda s: s["addr"])
            data.sort(key=lambda s: s["addr"])
            isas = [s.get("mode", "arm") for s in found]
            path = unit["path"]
            out.append({
                "name": Path(path).stem,
                "address": found[0]["addr"] if found else (code_start or 0),
                "source": path,
                "isa": isas[0] if isas else "arm",
                "region": region_of(module["name"]),
                "status": "EXACT",
                "functions": [s["name"] for s in found],
                "addresses": [s["addr"] for s in found],
                "compiler": "",
                "flags": "",
                "lang": "",
                "module": module["name"],
                "isas": isas,
                "objects": [s["name"] for s in data],
            })
    return out


def entries(root: Path, version: str = "b2_us") -> list[dict]:
    """The translation-unit entries of a pokebw2 checkout (see the module comment)."""
    return entries_from_manifest(bw2_manifest.build_manifest(Path(root), version))


def stats(units: list[dict], manifest: dict) -> str:
    """How much of the layout the entries cover."""
    placed = sum(len(e["functions"]) for e in units)
    total = sum(len(m["functions"]) for m in manifest["modules"])
    empty = sum(1 for e in units if not e["functions"])
    mixed = sum(1 for e in units if len(set(e["isas"])) > 1)
    by_region: dict[str, int] = {}
    for e in units:
        key = e["region"] if not e["region"].startswith("ov") else "ovNNN"
        by_region[key] = by_region.get(key, 0) + 1
    lines = [
        f"units {len(units)}, functions {placed} of {total} in the symbol tables",
        f"units with no function (data only) {empty}, units mixing arm and thumb {mixed}",
        "units by region: " + ", ".join(f"{k} {v}" for k, v in sorted(by_region.items())),
    ]
    return "\n".join(lines)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--pokebw2", type=Path, required=True, help="pokebw2 checkout")
    parser.add_argument("--version", default="b2_us", help="pokebw2 version: b2_us or w2_us")
    parser.add_argument("--stats", action="store_true", help="print coverage counts instead of the units")
    args = parser.parse_args(argv)
    try:
        manifest = bw2_manifest.build_manifest(args.pokebw2, args.version)
    except bw2_manifest.LayoutError as error:
        print(f"bw2_gametree: {error}", file=sys.stderr)
        return 1
    units = entries_from_manifest(manifest)
    if args.stats:
        print(stats(units, manifest))
        return 0
    for e in units:
        print(f"{e['source']}\t{e['region']}\t0x{e['address']:08X}\t{len(e['functions'])} functions")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
