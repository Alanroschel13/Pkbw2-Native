#!/usr/bin/env python3
"""Propose the pokebw2 function that matches each Black function eidos names.

tools/bw2_portmap.py finds the references that carry over by name; the game
code does not, because aletheia and pokebw2 name it differently
(GFL_HEAP_Alloc in one, GFL_HeapAllocate in the other). Both are C, and
Black 2 reuses most of Black's engine, so the body of a function is a better
key than its name.

For each reference the port map could not place (`not_in_pokebw2`), this
tool takes the function's body from the aletheia source, reduces it to
tokens (identifiers become one token, numbers and operators stay), and
compares it with every function of the pokebw2 modules the reference could
live in. It writes the best match, its score (difflib ratio, 0 to 1), the
runner-up's score and a verdict:

  candidate  score >= 0.80 and at least 0.10 above the runner-up
  callsite   placed by the calls of an already paired function (below); its
             score is the body score of that partner, runner_up is "-"
  manual     written by hand (see below)
  weak       anything else with a best match
  none       the body was not found or nothing was close

Call sites: a pair (A in Black, B in Black 2) is known when the name is the
same in both or the body match is a candidate. A's and B's lists of called
functions are aligned (the known pairs count as equal); where a stretch of
calls differs but has the same length on both sides, its calls are paired by
position. NitroMain and main, for instance, place GFL_USE_PollFrameInput on
GFLAppUpdate, which the body score alone gets wrong. This repeats until it
finds nothing new; a pair it proposes is not used against a candidate, and
it must still score at least 0.50 on the bodies (inlining can make the
alignment slip).

A candidate is a proposal, not a proof: review it before relying on it, and
record the review in the table's `review` column (auto, ok, wrong). Writing
over an existing table keeps each review whose pair is unchanged. A pair
found by hand goes in as verdict `manual` (and review `ok`): the tool keeps
such a row as it is. A name defined in several pokebw2 files is written
`name@source`.

    python3 -I tools/bw2_namematch.py --aletheia ../aletheia --pokebw2 ../pokebw2 \\
        -o tools/bw2_names.tsv
"""

from __future__ import annotations

import argparse
import difflib
import importlib.util
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("bw2_portmap", HERE / "bw2_portmap.py")
bw2_portmap = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(bw2_portmap)
bw2_manifest = bw2_portmap.bw2_manifest
sys.path.insert(0, str(HERE))
import bw2_addrmap  # noqa: E402

CANDIDATE_SCORE = 0.80
CANDIDATE_MARGIN = 0.10
# a pair from the call sites must still look alike: inlining moves calls
# (POKE_TOOL_CalcParam inlines part of the nature modifier and the alignment
# slips onto PokemonParty_SetParam), and the bodies catch that
CALLSITE_MIN_SCORE = 0.50

KEYWORDS = frozenset(
    "if else for while do return switch case default break continue goto sizeof struct union "
    "enum typedef static const volatile void int char short long unsigned signed".split())
TOKEN_RE = re.compile(
    r"0x[0-9A-Fa-f]+|\d+|[A-Za-z_]\w*|->|<<|>>|[<>=!]=|&&|\|\||\+\+|--"
    r"|[{}()\[\];,.+\-*/%&|^~!<>=?:]")
HEAD_RE = re.compile(r"\b([A-Za-z_]\w*)\s*\((?:[^;{}()]|\([^()]*\))*\)\s*\{")
HEADER = ["bw1_name", "bw2_name", "score", "runner_up", "verdict", "bw1_file", "bw2_file", "review"]


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def tokens(body: str) -> list[str]:
    return ["I" if (tok[0].isalpha() or tok[0] == "_") and tok not in KEYWORDS else tok
            for tok in TOKEN_RE.findall(body)]


CALL_RE = re.compile(r"\b([A-Za-z_]\w*)\s*\(")


def calls(body_text: str) -> list[str]:
    return [name for name in CALL_RE.findall(body_text) if name not in KEYWORDS]


def functions(path: Path, with_calls: bool = False) -> dict:
    """The top-level function definitions of a C file: name -> body tokens
    (or, with `with_calls`, name -> (body tokens, called names in order)).

    A brace counter, not a C parser: good enough for the decompilations'
    plain C (no braces inside string or character literals are expected to
    unbalance a body; a file that does is read as best it can).
    """
    try:
        text = strip_comments(path.read_text(encoding="utf-8", errors="replace"))
    except OSError:
        return {}
    found: dict[str, list[str]] = {}
    depth_at = 0
    depth = 0
    for match in HEAD_RE.finditer(text):
        if match.start() < depth_at:
            continue
        # depth of the text before this head, counted from the last body end
        segment = text[depth_at:match.start()]
        depth += segment.count("{") - segment.count("}")
        depth_at = match.start()
        if depth != 0 or match.group(1) in KEYWORDS:
            continue
        i, inner = match.end(), 1
        while inner and i < len(text):
            if text[i] == "{":
                inner += 1
            elif text[i] == "}":
                inner -= 1
            i += 1
        body = text[match.end():i - 1]
        found.setdefault(match.group(1), (tokens(body), calls(body)) if with_calls else tokens(body))
        depth_at = i
    return found


def pokebw2_bodies(root: Path, version: str, modules: set[str] | None) -> dict[str, tuple]:
    """Function name -> (body tokens, called names, source path) for the chosen pokebw2 modules.

    A name defined in more than one file (a static helper such as
    AllocFromHead, in both fnd/expheap.c and fnd/frameheap.c) is filed once
    per file as `name@source`, never under the bare name, so a pair always
    says which one it means; tools/bw2_portmap.py reads the same spelling.
    """
    manifest = bw2_manifest.build_manifest(root, version)
    found: dict[str, list[tuple]] = {}
    for module in manifest["modules"]:
        if modules is not None and module["name"] not in modules:
            continue
        for unit in module["units"]:
            if not unit["path"].endswith(".c"):
                continue
            for name, (body, called) in functions(root / unit["path"], with_calls=True).items():
                found.setdefault(name, []).append((body, called, unit["path"]))
    bodies: dict[str, tuple] = {}
    for name, entries in found.items():
        paths = {e[2] for e in entries}
        if len(paths) == 1:
            bodies[name] = entries[0]
        else:
            for entry in entries:
                bodies.setdefault(f"{name}@{entry[2]}", entry)
    return bodies


def aletheia_bodies(root: Path, files: set[str]) -> dict[str, tuple]:
    """Function name -> (body tokens, called names, source path) for aletheia files."""
    bodies: dict[str, tuple] = {}
    for rel in sorted(files):
        for name, (body, called) in functions(root / rel, with_calls=True).items():
            bodies.setdefault(name, (body, called, rel))
    return bodies


def propagate(known: dict[str, str], bw1: dict[str, tuple], bw2: dict[str, tuple]) -> dict[str, str]:
    """Pairs found by aligning the calls of known pairs (see the module docstring).

    `known` maps Black names to Black 2 names and is not changed. A proposal
    is kept only when every pair that proposes it agrees, and when its Black 2
    name is not already the partner of another Black name.
    """
    pairs = dict(known)
    taken = set(pairs.values())
    found: dict[str, str] = {}
    frontier = [(a, b) for a, b in pairs.items() if a in bw1 and b in bw2]
    while frontier:
        proposals: dict[str, set[str]] = {}
        for a, b in frontier:
            left = [pairs.get(x, x) for x in bw1[a][1]]
            right = bw2[b][1]
            matcher = difflib.SequenceMatcher(None, left, right, autojunk=False)
            for op, i1, i2, j1, j2 in matcher.get_opcodes():
                if op != "replace" or i2 - i1 != j2 - j1:
                    continue
                for k in range(i2 - i1):
                    x, y = bw1[a][1][i1 + k], right[j1 + k]
                    if y not in bw2:
                        # a name several files define: the caller's own file's
                        y = f"{y}@{bw2[b][2]}"
                    if x in pairs or y in taken or x not in bw1 or y not in bw2:
                        continue
                    if body_score(bw1[x][0], bw2[y][0]) < CALLSITE_MIN_SCORE:
                        continue
                    proposals.setdefault(x, set()).add(y)
        claimed: dict[str, list[str]] = {}
        for x, ys in proposals.items():
            if len(ys) == 1:
                claimed.setdefault(next(iter(ys)), []).append(x)
        frontier = []
        for y, xs in sorted(claimed.items()):
            if len(xs) != 1:
                continue
            pairs[xs[0]] = y
            taken.add(y)
            found[xs[0]] = y
            frontier.append((xs[0], y))
    return found


def body_score(left: list[str], right: list[str]) -> float:
    return difflib.SequenceMatcher(None, left, right, autojunk=False).ratio()


def best_match(body: list[str], pool: dict[str, tuple[list[str], str]]) -> tuple[float, str | None, str, float]:
    scores = []
    for name, (other, _called, path) in pool.items():
        if abs(len(other) - len(body)) > max(10, len(body) // 2):
            continue
        matcher = difflib.SequenceMatcher(None, body, other, autojunk=False)
        if matcher.real_quick_ratio() < 0.6 or matcher.quick_ratio() < 0.6:
            continue
        scores.append((matcher.ratio(), name, path))
    scores.sort(key=lambda s: (-s[0], s[1]))
    if not scores:
        return 0.0, None, "", 0.0
    runner_up = scores[1][0] if len(scores) > 1 else 0.0
    return scores[0][0], scores[0][1], scores[0][2], runner_up


def verdict(score: float, runner_up: float, name: str | None) -> str:
    if name is None:
        return "none"
    if score >= CANDIDATE_SCORE and score - runner_up >= CANDIDATE_MARGIN:
        return "candidate"
    return "weak"


def spelling_names(eidos: Path, bw1_layout: dict, bw2_names: dict) -> list[tuple[str, str]]:
    """The Black functions sdk/ and stubs/ spell by a static address whose name
    pokebw2 does not have: (name, aletheia file)."""
    out = []
    for addr in bw2_addrmap.port_addresses(eidos):
        for region in bw2_addrmap.STATIC_REGIONS:
            entry = bw1_layout.get((region, addr))
            if entry is not None:
                if entry["name"] not in bw2_names and entry["file"].endswith(".c"):
                    out.append((entry["name"], entry["file"]))
                break
    return out


def match(aletheia: Path, pokebw2: Path, eidos: Path, version: str, kinds: set[str]) -> list[dict]:
    bw1_layout = bw2_portmap.load_aletheia(aletheia)
    bw2_names = bw2_portmap.load_pokebw2(pokebw2, version)
    resolved = bw2_portmap.resolve(bw2_portmap.eidos_references(eidos), bw1_layout, bw2_names)
    wanted: dict[str, str] = {}
    for ref in resolved:
        if ref["kind"] in kinds and ref["status"] == "not_in_pokebw2" and ref.get("bw1_file"):
            wanted.setdefault(ref["name"], ref["bw1_file"])
    if "spelling" in kinds:
        # the func_/sub_ addresses of sdk/ and stubs/ (tools/bw2_addrmap.py)
        for name, bw1_file in spelling_names(eidos, bw1_layout, bw2_names):
            wanted.setdefault(name, bw1_file)
    # the ARM9 references (cmake, reimpl) live in the main module and its
    # autoloads; overlay references can be anywhere
    manifest = bw2_manifest.build_manifest(pokebw2, version)
    if kinds <= {"cmake", "reimpl", "spelling", "declared"}:
        modules = {m["name"] for m in manifest["modules"] if m["kind"] != "overlay"}
        regions = {"arm9", "arm9_autoload0_ITCM", "twl"}
    else:
        modules, regions = None, None
    pool = pokebw2_bodies(pokebw2, version, modules)
    files = {e["file"] for e in bw1_layout.values()
             if (regions is None or e["region"] in regions) and e["file"].endswith(".c")}
    files |= set(wanted.values())
    bw1 = aletheia_bodies(aletheia, files)

    rows = {}
    for name, bw1_file in wanted.items():
        entry = bw1.get(name)
        if entry is None:
            score, other, path, runner = 0.0, None, "", 0.0
        else:
            score, other, path, runner = best_match(entry[0], pool)
        rows[name] = {"bw1_name": name, "bw2_name": other or "", "score": f"{score:.3f}",
                      "runner_up": f"{runner:.3f}", "verdict": verdict(score, runner, other),
                      "bw1_file": bw1_file, "bw2_file": path, "review": "auto"}

    # seeds for the call sites: the same name on both sides, and the candidates
    known = {n: n for n in bw1 if n in pool}
    known.update({r["bw1_name"]: r["bw2_name"] for r in rows.values() if r["verdict"] == "candidate"})
    for name, partner in propagate(known, bw1, pool).items():
        row = rows.get(name)
        if row is not None and row["verdict"] != "candidate":
            score = body_score(bw1[name][0], pool[partner][0])
            row.update({"bw2_name": partner, "verdict": "callsite", "bw2_file": pool[partner][2],
                        "score": f"{score:.3f}", "runner_up": "-"})
    return [rows[n] for n in sorted(rows)]


def read_table(path: Path) -> list[dict]:
    """A table this tool wrote: one dict per row, keyed by HEADER."""
    lines = path.read_text(encoding="utf-8").splitlines()
    if not lines or lines[0].split("\t") != HEADER:
        raise bw2_manifest.LayoutError(f"{path}: not a name table (expected the header {HEADER})")
    rows = []
    for number, line in enumerate(lines[1:], 2):
        cells = line.split("\t")
        if len(cells) != len(HEADER):
            raise bw2_manifest.LayoutError(f"{path}:{number}: {len(cells)} columns, expected {len(HEADER)}")
        rows.append(dict(zip(HEADER, cells)))
    return rows


def keep_reviews(rows: list[dict], previous: list[dict]) -> None:
    """Carry each reviewed row's `review` over when it still pairs the same
    names, and keep every `manual` row as it was written."""
    manual = {r["bw1_name"]: r for r in previous if r["verdict"] == "manual"}
    reviewed = {(r["bw1_name"], r["bw2_name"]): r["review"] for r in previous if r["review"] != "auto"}
    for row in rows:
        if row["bw1_name"] in manual:
            row.update(manual[row["bw1_name"]])
            continue
        row["review"] = reviewed.get((row["bw1_name"], row["bw2_name"]), row["review"])
    # a manual row for a name the tool did not look for (one whose same name in
    # pokebw2 is another function) stays too
    present = {row["bw1_name"] for row in rows}
    rows.extend(dict(r) for name, r in manual.items() if name not in present)
    rows.sort(key=lambda row: row["bw1_name"])


def write_table(path: Path, rows: list[dict]) -> None:
    lines = ["\t".join(HEADER)] + ["\t".join(row[h] for h in HEADER) for row in rows]
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--eidos", type=Path, default=HERE.parent, help="eidos tree (default: this one)")
    parser.add_argument("--aletheia", type=Path, required=True, help="aletheia checkout")
    parser.add_argument("--pokebw2", type=Path, required=True, help="pokebw2 checkout")
    parser.add_argument("--version", default="b2_us", help="pokebw2 version: b2_us or w2_us")
    parser.add_argument("--kinds", default="cmake,reimpl,spelling,declared",
                        help="comma-separated reference kinds: cmake, reimpl, spelling (the func_ "
                             "addresses of sdk/ and stubs/), declared (the ARM9 rows of "
                             "mod/declared_set.txt), patch, symbol")
    parser.add_argument("-o", "--output", type=Path, help="write the table here (TSV)")
    args = parser.parse_args(argv)
    kinds = {k.strip() for k in args.kinds.split(",") if k.strip()}
    try:
        rows = match(args.aletheia, args.pokebw2, args.eidos, args.version, kinds)
    except (bw2_manifest.LayoutError, OSError, KeyError) as error:
        print(f"bw2_namematch: {error}", file=sys.stderr)
        return 1
    if args.output is not None:
        if args.output.is_file():
            try:
                keep_reviews(rows, read_table(args.output))
            except bw2_manifest.LayoutError as error:
                print(f"bw2_namematch: {error}", file=sys.stderr)
                return 1
        write_table(args.output, rows)
    counts = {v: sum(r["verdict"] == v for r in rows) for v in ("candidate", "callsite", "manual", "weak", "none")}
    print(f"{len(rows)} names: " + ", ".join(f"{c} {v}" for v, c in counts.items()))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
