#!/usr/bin/env python3
"""FR-006 / FR-010 inventory for spec 060 (standard library only, no git).

Run from the worktree root as `python3 -I specs/060-shadow-consistency/tools/inventory.py`.

Scans every .sl and .slh under shaders/, tests/, examples/ and docs/, and every generated scene source (.rib.in
and gen_scenes.py under specs/ and tests/), and reports

  (a) a `shadow(` whose point argument is not `Ps` or `P` (a surface's `P` equals `Ps` under `illuminance(P)`),
  (b) a `solar` block that reads `L` (a `length(L)`-style read is marked LENGTH),
  (c) `solar(axis, angle)` with a non-zero angle, and `solar()` with no argument,
  (d) a traced `shadow()` call (name "raytrace" or "shadow", or a non-literal name) in a shader that is not a light and
      outside an `illuminance` block (a call with a shadow-map file name is not traced and is not listed).

Output is plain text, one line per finding, sorted; `--summary` adds counts of the plain `Ps`/`P` calls.
"""
import os
import re
import sys

ROOTS = ["shaders", "tests", "examples", "docs"]
SCENE_ROOTS = ["specs", "tests"]
SKIP_DIRS = {"build", "build-debug", "build-oiio", ".git", "node_modules"}


def strip_comments(text):
    # keep line structure: replace comment bodies by spaces/newlines; leave string literals alone
    out = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if c == '"':
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:j + 1])
            i = j + 1
        elif text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def call_args(text, open_paren):
    """Arguments of the call whose '(' is at open_paren, split at depth-0 commas; returns (args, end)."""
    depth, args, cur, i, n = 0, [], [], open_paren, len(text)
    while i < n:
        c = text[i]
        if c == '"':
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] == "\\" else 1
            cur.append(text[i:j + 1])
            i = j + 1
            continue
        if c in "([{":
            depth += 1
            if depth > 1:
                cur.append(c)
        elif c in ")]}":
            depth -= 1
            if depth == 0:
                args.append("".join(cur).strip())
                return args, i
            cur.append(c)
        elif c == "," and depth == 1:
            args.append("".join(cur).strip())
            cur = []
        else:
            cur.append(c)
        i += 1
    return args, n


def block_after(text, pos):
    """Text of the statement or {} block that starts at or after pos (after a construct's closing paren)."""
    n = len(text)
    i = pos
    while i < n and text[i].isspace():
        i += 1
    if i < n and text[i] == "{":
        depth, j = 0, i
        while j < n:
            if text[j] == "{":
                depth += 1
            elif text[j] == "}":
                depth -= 1
                if depth == 0:
                    return text[i:j + 1], i, j + 1
            j += 1
        return text[i:], i, n
    j = text.find(";", i)
    j = n if j < 0 else j + 1
    return text[i:j], i, j


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


def shader_type(text):
    m = re.search(r"^\s*(light|surface|volume|displacement|imager|transformation)\s+\w+\s*\(", text, re.M)
    return m.group(1) if m else None


def scan(path, rel, findings, counts, scene_source):
    try:
        raw = open(path, encoding="utf-8", errors="replace").read()
    except OSError:
        return
    text = strip_comments(raw)
    if "shadow(" not in text and "solar(" not in text and "solar " not in text:
        return
    stype = None if scene_source else shader_type(text)

    illum_ranges = []
    for m in re.finditer(r"\billuminance\s*\(", text):
        _, endp = call_args(text, m.end() - 1)
        _, b0, b1 = block_after(text, endp + 1)
        illum_ranges.append((m.start(), b1))

    for m in re.finditer(r"\bshadow\s*\(", text):
        args, _ = call_args(text, m.end() - 1)
        if len(args) < 2:
            continue
        # shadow(name, P, ...) or shadow(name, channel, P, ...); a float channel is a number or a name like "chan"
        point = args[1]
        if re.fullmatch(r"[0-9.]+", point) and len(args) > 2:
            point = args[2]
        key = point.replace(" ", "")
        ln = line_of(text, m.start())
        if key in ("Ps", "P"):
            counts[key] = counts.get(key, 0) + 1
        else:
            findings.append((rel, ln, "(a)", "shadow() point argument is `%s` (call: shadow(%s))" % (point, ", ".join(args)[:100])))
        name = args[0].strip()
        if re.fullmatch(r'"(raytrace|shadow)"', name):
            traced = "traced"
        elif name.startswith('"'):
            traced = None  # a shadow map file: not a traced call
        else:
            traced = "of unknown name (could be traced)"
        if traced and stype is not None and stype != "light" and not any(a <= m.start() < b for a, b in illum_ranges):
            findings.append((rel, ln, "(d)", "%s shadow() in a %s shader outside an illuminance block" % (traced, stype)))

    for m in re.finditer(r"\bsolar\b\s*(\()?", text):
        ln = line_of(text, m.start())
        if m.group(1):
            args, endp = call_args(text, m.end() - 1)
            args = [a for a in args if a != ""]
            after = endp + 1
        else:
            args, after = [], m.end()
        # a solar construct is followed by a block; skip uses of the word as an identifier
        blk, b0, b1 = block_after(text, after)
        if not blk.startswith("{"):
            continue
        if len(args) == 0:
            findings.append((rel, ln, "(c)", "solar() with no argument"))
        elif len(args) >= 2 and not re.fullmatch(r"0*\.?0*f?", args[1].replace(" ", "")):
            findings.append((rel, ln, "(c)", "solar(%s) with a non-zero angle" % ", ".join(args)))
        elif len(args) == 1:
            findings.append((rel, ln, "(c)", "solar(%s) with one argument" % args[0]))
        if re.search(r"\bL\b", blk):
            length = re.search(r"\blength\s*\(\s*L\s*\)|\bL\s*\.\s*L\b|\bsqrt\s*\(\s*L\b|\bL\s*\*\s*L\b", blk)
            findings.append((rel, ln, "(b)", "solar block reads L%s" % (" as a length" if length else " (not as a length)")))


def walk(root, exts, findings, counts, scene_source, seen):
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS and not d.startswith("build")]
        for fn in filenames:
            if fn.endswith(exts):
                p = os.path.join(dirpath, fn)
                if p in seen:
                    continue
                seen.add(p)
                scan(p, p, findings, counts, scene_source)


def main():
    findings, counts, seen = [], {}, set()
    for r in ROOTS:
        if os.path.isdir(r):
            walk(r, (".sl", ".slh"), findings, counts, False, seen)
    for r in SCENE_ROOTS:
        if os.path.isdir(r):
            walk(r, (".rib.in", "gen_scenes.py"), findings, counts, True, seen)
    for f in sorted(set(findings)):
        print("%s:%d %s %s" % f)
    if "--summary" in sys.argv or True:
        print("# plain shadow() calls: Ps=%d P=%d" % (counts.get("Ps", 0), counts.get("P", 0)))
        print("# findings: %d" % len(set(findings)))


if __name__ == "__main__":
    main()
