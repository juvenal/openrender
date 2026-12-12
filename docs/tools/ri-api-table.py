#!/usr/bin/env python3
"""Writes the generated parts of docs/RI_API.md, or checks that they are current.

docs/RI_API.md has two kinds of generated block, each between a BEGIN and an END comment line:

  <!-- BEGIN generated: call table -->
      the table of every RenderMan Interface call: the C declaration in src/ri/parse/ri.h, the Python method in
      src/python/prman.py, the Lua method in src/lua/prman.lua, and the section of RISpec 3.2
      (docs/references/RISpec3_2.md) that defines the call
  <!-- BEGIN generated: <path> -->
      the file at <path> (a sample under examples/bindings), in a fenced code block

Everything outside the blocks is written by hand. Usage:

  ri-api-table.py [--root DIR]            rewrite the blocks in place
  ri-api-table.py --check [--root DIR]    exit 1, naming the stale blocks, when a block differs from its source

The ctest Docs_RiApiTable runs --check. Standard library only; no git.
"""
import argparse
import os
import re
import sys

DOC = "docs/RI_API.md"
HEADER = "src/ri/parse/ri.h"
PYTHON = "src/python/prman.py"
LUA = "src/lua/prman.lua"
RISPEC = "docs/references/RISpec3_2.md"

BLOCK = re.compile(r"(<!-- BEGIN generated: (?P<what>[^>]+?) -->\n)(?P<body>.*?)(<!-- END generated -->)", re.S)
# C calls that are function values: RIB, and so Python and Lua, name them with a string (src/ri/parse/rib.y)
VALUES = {
    "RiBoxFilter": '"box"', "RiTriangleFilter": '"triangle"', "RiCatmullRomFilter": '"catmull-rom"',
    "RiGaussianFilter": '"gaussian"', "RiSincFilter": '"sinc"', "RiBlackmanHarrisFilter": '"blackman-harris"',
    "RiMitchellFilter": '"mitchell"', "RiBesselFilter": '"bessel"', "RiDiskFilter": '"disk"',
    "RiErrorIgnore": '"ignore"', "RiErrorPrint": '"print"', "RiErrorAbort": '"abort"',
    "RiProcDelayedReadArchive": '"DelayedReadArchive"', "RiProcRunProgram": '"RunProgram"',
    "RiProcDynamicLoad": '"DynamicLoad"',
}
FENCE = {".c": "c", ".py": "python", ".lua": "lua", ".rib": "", ".h": "c"}


def read(root, path):
    with open(os.path.join(root, path), encoding="utf-8") as f:
        return f.read()


def c_calls(root):
    """Ri* declarations of ri.h, in the header's order: {name: signature}."""
    text = read(root, HEADER)
    start = text.index("Delarations of All of the RenderMan Interface Subroutines")
    end = text.index("Error codes", start)
    text = re.sub(r"//[^\n]*|/\*.*?\*/", "", text[start:end], flags=re.S)
    calls = {}
    # Arguments may hold one level of parentheses (a function pointer such as RiProcedural's subdivfunc)
    for m in re.finditer(r"\b(Ri[A-Z]\w*)\s*\(((?:[^()]|\([^()]*\))*)\)", text):
        name, args = m.group(1), " ".join(m.group(2).split())
        calls.setdefault(name, args)
    return calls


def script_methods(root, path, pattern):
    methods = {}
    for m in re.finditer(pattern, read(root, path), re.M):
        args = [a.strip() for a in m.group(2).split(",") if a.strip() and a.strip() != "self"]
        methods.setdefault(m.group(1), ", ".join(args))
    return methods


def rispec_sections(root):
    """{call name: section number} for the calls RISpec 3.2 defines: the first line that starts with the call's name
    followed by its argument list, under the nearest numbered heading."""
    sections = {}
    heading = ""
    for line in read(root, RISPEC).splitlines():
        h = re.match(r"#{2,4} (?:Section )?(\d+(?:\.\d+)*)[:. ]", line)
        if h:
            heading = h.group(1)
            continue
        d = re.match(r"\s*(?:Rt\w+ )?(Ri[A-Z]\w*) ?(?:\( ?(?:Rt|RI_|\.\.\.|\)|char|int|float|void)|;)", line)
        if d and heading and d.group(1) not in sections:
            sections[d.group(1)] = heading
    return sections


def table(root):
    c = c_calls(root)
    py = script_methods(root, PYTHON, r"^\s*def ([A-Z]\w*)\(([^)]*)\)")
    lua = script_methods(root, LUA, r"^function Ri:([A-Z]\w*)\(([^)]*)\)")
    spec = rispec_sections(root)

    rows = []
    seen = set()
    for name, args in c.items():
        base = name[2:]
        if name.endswith("V") and name[:-1] in c:
            continue  # the V form shares its row with the varargs form
        if base in seen:
            continue
        seen.add(base)
        cname = "`%s`" % name + (", `%sV`" % name if name + "V" in c else "")
        section = spec.get(name, "")
        section = section if section else "not in 3.2"
        if name in VALUES:
            p = l = "the string `%s`" % VALUES[name]
        else:
            p = "`%s(%s)`" % (base, py[base]) if base in py else "no"
            l = "`%s(%s)`" % (base, lua[base]) if base in lua else "no"
        rows.append("| %s | `%s` | %s | %s | %s |" % (cname, args, p, l, section))

    extra = sorted((set(py) | set(lua)) - seen - {"Begin", "End"})
    for base in extra:
        p = "`%s(%s)`" % (base, py[base]) if base in py else "no"
        l = "`%s(%s)`" % (base, lua[base]) if base in lua else "no"
        rows.append("| no C call | | %s | %s | |" % (p, l))

    head = ("| C call | C arguments | Python (`prman.Ri`) | Lua (`prman.Ri`) | RISpec 3.2 |\n"
            "|---|---|---|---|---|\n")
    counts = "%d C calls (%d with a `V` form), %d Python methods, %d Lua methods.\n\n" % (
        len(seen), sum(1 for n in c if n.endswith("V") and n[:-1] in c), len(py), len(lua))
    return counts + head + "\n".join(rows) + "\n"


def sample(root, path):
    lang = FENCE.get(os.path.splitext(path)[1], "")
    text = read(root, path)
    if not text.endswith("\n"):
        text += "\n"
    return "```%s\n%s```\n" % (lang, text)


def regenerate(root, text):
    def body(m):
        what = m.group("what").strip()
        new = table(root) if what == "call table" else sample(root, what)
        return m.group(1) + new + m.group(4)
    return BLOCK.sub(body, text)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--root", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()

    old = read(args.root, DOC)
    if not BLOCK.search(old):
        print("%s has no generated block" % DOC, file=sys.stderr)
        return 1
    new = regenerate(args.root, old)
    if args.check:
        stale = [m.group("what").strip() for m, n in zip(BLOCK.finditer(old), BLOCK.finditer(new))
                 if m.group("body") != n.group("body")]
        if stale:
            print("%s is out of date (run docs/tools/ri-api-table.py): %s" % (DOC, ", ".join(stale)), file=sys.stderr)
            return 1
        return 0
    if new != old:
        with open(os.path.join(args.root, DOC), "w", encoding="utf-8") as f:
            f.write(new)
    return 0


if __name__ == "__main__":
    sys.exit(main())
