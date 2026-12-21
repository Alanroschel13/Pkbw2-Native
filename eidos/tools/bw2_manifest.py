#!/usr/bin/env python3
"""Read the code layout of the pokebw2 decompilation (Black 2 / White 2).

eidos's build reads aletheia's `layout/` and `src/matched/` to know which
source compiles to which address of which module (cmake/boot.cmake,
cmake/overlays.cmake, tools/ovlink.py). pokebw2 keeps the same facts in its
dsd configuration instead: `config/<version>/arm9/config.yaml` lists the
modules (the ARM9 main program, its autoloads and the overlays), and each
module's `delinks.txt` gives its sections and, per source file, the address
ranges that file owns; `symbols.txt` names every function and object.

This tool turns that into one JSON manifest, the input the Black 2 build will
take in place of aletheia's layout. It only reads; it needs the Python
standard library and a pokebw2 checkout, never a ROM.

    python3 -I tools/bw2_manifest.py --root ../pokebw2 --version b2_us -o manifest.json
    python3 -I tools/bw2_manifest.py --root ../pokebw2 --version b2_us --summary
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

SECTION_RE = re.compile(
    r"^\s*(?P<name>\.\S+)\s+start:0x(?P<start>[0-9a-fA-F]+)\s+end:0x(?P<end>[0-9a-fA-F]+)"
    r"(?:\s+kind:(?P<kind>\w+))?(?:\s+align:(?P<align>\d+))?\s*$"
)
SYMBOL_RE = re.compile(
    r"^(?P<name>\S+)\s+kind:(?P<kind>\w+)(?:\((?P<attrs>.*)\))?\s+addr:0x(?P<addr>[0-9a-fA-F]+)"
)


class LayoutError(Exception):
    """The configuration does not have the shape this tool reads."""


def read_lines(path: Path) -> list[str]:
    try:
        return path.read_text(encoding="utf-8").splitlines()
    except UnicodeDecodeError as error:
        raise LayoutError(f"{path}: not UTF-8 text ({error.reason} at byte {error.start})") from None


def parse_config(path: Path) -> list[dict]:
    """The modules of a dsd config.yaml, in order: main, autoloads, overlays.

    Reads only the keys the manifest needs, with a line parser, so that the
    tool needs no YAML library. Each module: kind, name, delinks, symbols and,
    for an overlay, id.
    """
    modules: list[dict] = []
    current: dict | None = None
    block = None
    pending_kind = False
    kind_indent = 0
    for number, raw in enumerate(read_lines(path), 1):
        line = raw.rstrip()
        if not line or line.lstrip().startswith("#"):
            continue
        indent = len(line) - len(line.lstrip())
        text = line.strip()
        if indent == 0:
            pending_kind = False
            block = text.rstrip(":") if text.endswith(":") else None
            if block == "main_module":
                current = {"kind": "main"}
                modules.append(current)
            else:
                current = None
            continue
        if block in ("autoloads", "overlays") and text.startswith("- "):
            if pending_kind:
                raise LayoutError(f"{path}:{number}: an autoload's kind has no value")
            current = {"kind": "overlay" if block == "overlays" else "autoload"}
            modules.append(current)
            text = text[2:].strip()
            indent += 2  # where the key starts, after "- "
        if current is None:
            continue
        if pending_kind and indent > kind_indent and ":" in text:
            # "kind:" followed by "Unknown: 2" or "Ltd: 0" on the next line
            key, _, value = text.partition(":")
            current["autoload_kind"] = f"{key.strip()}:{value.strip()}"
            pending_kind = False
            continue
        key, sep, value = text.partition(":")
        if not sep:
            continue
        key, value = key.strip(), value.strip()
        if pending_kind:
            raise LayoutError(f"{path}:{number}: an autoload's kind has no value")
        if key == "kind" and current["kind"] == "autoload":
            if value:
                current["autoload_kind"] = value
            else:
                pending_kind = True
                kind_indent = indent
        elif key in ("name", "delinks", "symbols"):
            current[key] = value
        elif key == "id" and current["kind"] == "overlay":
            try:
                current["id"] = int(value)
            except ValueError:
                raise LayoutError(f"{path}:{number}: overlay id {value!r} is not a number") from None
    for module in modules:
        for key in ("name", "delinks", "symbols"):
            if key not in module:
                raise LayoutError(f"{path}: a {module['kind']} module has no {key}")
    return modules


def parse_delinks(path: Path) -> dict:
    """A module's sections and the source files that own its ranges."""
    sections: dict[str, dict] = {}
    units: list[dict] = []
    unit: dict | None = None
    for number, raw in enumerate(read_lines(path), 1):
        line = raw.rstrip()
        if not line.strip():
            continue
        if not line[0].isspace():
            if not line.endswith(":"):
                raise LayoutError(f"{path}:{number}: expected a file name ending in ':'")
            unit = {"path": line[:-1], "complete": False, "sections": {}}
            units.append(unit)
            continue
        text = line.strip()
        if text == "complete":
            if unit is None:
                raise LayoutError(f"{path}:{number}: 'complete' outside a file")
            unit["complete"] = True
            continue
        match = SECTION_RE.match(line)
        if match is None:
            raise LayoutError(f"{path}:{number}: cannot read {text!r}")
        start, end = int(match["start"], 16), int(match["end"], 16)
        if end < start:
            raise LayoutError(f"{path}:{number}: section ends before it starts")
        if unit is None:
            sections[match["name"]] = {
                "start": start,
                "end": end,
                "kind": match["kind"],
                "align": int(match["align"]) if match["align"] else None,
            }
        else:
            if match["name"] in unit["sections"]:
                raise LayoutError(f"{path}:{number}: {match['name']} twice in {unit['path']}")
            unit["sections"][match["name"]] = {"start": start, "end": end}
    for unit in units:
        for name, rng in unit["sections"].items():
            whole = sections.get(name)
            if whole is None:
                # A file can own sections that load with another module: an
                # autoload's (.itcm, .dtcm.data) or ones moved to the LTD
                # autoload (.ltdmain: pokebw2 docs/configs.md). That module's
                # own delinks check them.
                continue
            if rng["start"] < whole["start"] or rng["end"] > whole["end"]:
                raise LayoutError(f"{path}: {unit['path']} {name} lies outside the module")
    return {"sections": sections, "units": units}


def parse_symbols(path: Path) -> list[dict]:
    """Every symbol of a module: name, kind, address, and a function's mode and size.

    The attributes in parentheses can nest (`dsprot=(0x38,0x89ede4ea)`);
    only `arm`, `thumb` and `size=` are kept.
    """
    symbols = []
    for number, raw in enumerate(read_lines(path), 1):
        line = raw.strip()
        if not line:
            continue
        match = SYMBOL_RE.match(line)
        if match is None:
            raise LayoutError(f"{path}:{number}: cannot read {line!r}")
        entry = {"name": match["name"], "kind": match["kind"], "addr": int(match["addr"], 16)}
        for attr in (match["attrs"] or "").split(","):
            attr = attr.strip()
            if attr in ("arm", "thumb"):
                entry["mode"] = attr
            elif attr.startswith("size="):
                try:
                    entry["size"] = int(attr[5:], 0)
                except ValueError:
                    raise LayoutError(f"{path}:{number}: cannot read {attr!r}") from None
        symbols.append(entry)
    return symbols


def build_manifest(root: Path, version: str) -> dict:
    config_dir = root / "config" / version / "arm9"
    config = config_dir / "config.yaml"
    if not config.is_file():
        raise LayoutError(f"{config} not found: is {root} a pokebw2 checkout?")
    modules = []
    for module in parse_config(config):
        delinks = parse_delinks(config_dir / module["delinks"])
        symbols = parse_symbols(config_dir / module["symbols"])
        entry = {
            "kind": module["kind"],
            "name": module["name"],
            "sections": delinks["sections"],
            "units": delinks["units"],
            "functions": [s for s in symbols if s["kind"] == "function"],
            "objects": len([s for s in symbols if s["kind"] in ("data", "bss")]),
            "data_symbols": [s for s in symbols if s["kind"] in ("data", "bss")],
        }
        if "id" in module:
            entry["id"] = module["id"]
        if "autoload_kind" in module:
            entry["autoload_kind"] = module["autoload_kind"]
        modules.append(entry)
    return {"decomp": "pokebw2", "version": version, "modules": modules}


def summary(manifest: dict) -> str:
    modules = manifest["modules"]
    overlays = [m for m in modules if m["kind"] == "overlay"]
    units = [u for m in modules for u in m["units"]]
    functions = sum(len(m["functions"]) for m in modules)
    sources = {u["path"] for u in units}
    lines = [
        f"{manifest['decomp']} {manifest['version']}",
        f"  modules   {len(modules)} (main 1, autoloads "
        f"{sum(m['kind'] == 'autoload' for m in modules)}, overlays {len(overlays)})",
        f"  sources   {len(sources)} files, {sum(u['complete'] for u in units)} of "
        f"{len(units)} module units complete",
        f"  functions {functions}",
    ]
    return "\n".join(lines)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--root", type=Path, required=True, help="pokebw2 checkout")
    parser.add_argument("--version", default="b2_us", help="b2_us or w2_us")
    parser.add_argument("-o", "--output", type=Path, help="write the manifest here")
    parser.add_argument("--summary", action="store_true", help="print counts")
    args = parser.parse_args(argv)
    try:
        manifest = build_manifest(args.root, args.version)
    except (LayoutError, OSError) as error:
        print(f"bw2_manifest: {error}", file=sys.stderr)
        return 1
    if args.output is not None:
        args.output.write_text(json.dumps(manifest, indent=1) + "\n", encoding="utf-8")
    if args.summary or args.output is None:
        print(summary(manifest))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
