#!/usr/bin/env python3
"""Write pokebw2's generated headers that need no ROM, with pokebw2's own tools.

    bw2_headers.py --pokebw2 /path/to/pokebw2 --out-dir build/bw2boot/include/generated

pokebw2's configure.py writes them under build/include/generated as its ninja
target constants_headers, but configure.py needs dsd and the extracted ROM.
The headers the C code includes come from text files in the checkout:

  constants/<name>.h       generated/<name>.txt         tools/data/gen_constants.py
  text/<archive>/<bank>.h  res/text/{system,script}/*   tools/text/text_ids.py
  constants/pms_words.h    the word categories' files   tools/text/pms_words.py
  constants/script_ids.h   res/field/scripts/*.s        tools/script/script_ids.py

Each is run as configure.py runs it.  A header that comes out the same is not
rewritten, so the units that include it are not recompiled.  The headers
taken from the ROM (rom/..., the DSP programs and per-version ranges) are left
out: the port reads those bytes from the player's ROM.
"""
import argparse
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

TEXT_ARCHIVES = ("res/text/system", "res/text/script")


def jobs(root, out):
    """(argv tail, header path) for every header, in pokebw2's order."""
    found = []
    gen = os.path.join(root, "generated")
    for name in sorted(os.listdir(gen)):
        if name.endswith(".txt"):
            found.append((["tools/data/gen_constants.py", os.path.join(gen, name)],
                          os.path.join(out, "constants", name[:-4] + ".h")))
    for rel in TEXT_ARCHIVES:
        d = os.path.join(root, rel)
        for name in sorted(os.listdir(d)) if os.path.isdir(d) else ():
            if name.endswith(".txt"):
                found.append((["tools/text/text_ids.py", os.path.join(d, name)],
                              os.path.join(out, "text", os.path.basename(rel),
                                           name[:-4] + ".h")))
    found.append((["tools/text/pms_words.py"],
                  os.path.join(out, "constants", "pms_words.h")))
    found.append((["tools/script/script_ids.py", "header"],
                  os.path.join(out, "constants", "script_ids.h")))
    return found


def run(root, argv, header):
    """Run one generator into a temporary file; replace the header only if it
    changed.  Returns an error message or None."""
    os.makedirs(os.path.dirname(header), exist_ok=True)
    fd, tmp = tempfile.mkstemp(dir=os.path.dirname(header), suffix=".tmp")
    os.close(fd)
    try:
        r = subprocess.run([sys.executable, *argv, tmp], cwd=root,
                           capture_output=True, text=True)
        if r.returncode:
            return "%s: %s" % (" ".join(argv), (r.stderr or r.stdout).strip())
        with open(tmp, "rb") as fh:
            new = fh.read()
        try:
            with open(header, "rb") as fh:
                if fh.read() == new:
                    return None
        except OSError:
            pass
        os.replace(tmp, header)
        tmp = None
        return None
    finally:
        if tmp and os.path.exists(tmp):
            os.unlink(tmp)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--pokebw2", required=True)
    ap.add_argument("--out-dir", required=True)
    ap.add_argument("-j", type=int, default=os.cpu_count() or 1)
    args = ap.parse_args()
    root = os.path.abspath(args.pokebw2)
    out = os.path.abspath(args.out_dir)
    todo = jobs(root, out)
    with ThreadPoolExecutor(max(1, args.j)) as pool:
        errors = [e for e in pool.map(lambda j: run(root, *j), todo) if e]
    for e in errors:
        print("bw2_headers.py: " + e, file=sys.stderr)
    print("bw2_headers.py: %d headers in %s" % (len(todo) - len(errors), out))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
