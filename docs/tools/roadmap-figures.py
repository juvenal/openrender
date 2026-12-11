#!/usr/bin/env python3
"""Measure the figures of the site's Roadmap page and compare them with docs/site/data/roadmap.yaml.

  roadmap-figures.py            report what differs (exit status 1 if anything does)
  roadmap-figures.py --write    also write the measured figures, today's date and the tree's commit

  --tree DIR    the source tree to measure, normally an up-to-date checkout of master (default: this one)
  --build DIR   that tree's build directory: also counts the determinism sweep's tests (asks ctest, runs nothing)
  --commit HASH the commit to record (default: the tree's HEAD)

Only the `figures`, `domains` and `violations` blocks are touched; the first lines of roadmap.yaml say what to edit by hand.
"""
import argparse
import collections
import datetime
import pathlib
import re
import subprocess
import sys

REPO = pathlib.Path(__file__).resolve().parents[2]


def run(*command):
    return subprocess.run(command, check=True, capture_output=True, text=True).stdout


def registry_counts(text):
    """The DB-NNN entries under the registry's "Open" and "Resolved" headings."""
    counts, section = {"Open": 0, "Resolved": 0}, None
    for line in text.splitlines():
        if line.startswith("## "):
            section = line[3:].strip()
        elif re.match(r"### DB-\d+", line) and section in counts:
            counts[section] += 1
    return counts


def violations(tree, lines):
    """[(from class, to class, edges)] of the allowlist's lines, by the classes of archcheck's domain map."""
    files, prefixes = {}, {}
    for line in (tree / "tests/architecture/domain-map.txt").read_text().splitlines():
        m = re.match(r"(file|prefix)\s+(\S+)\s+(\w+)", line)
        if m:
            (files if m[1] == "file" else prefixes)[m[2]] = m[3]

    def classify(path):
        if path in files:
            return files[path]
        best = max((p for p in prefixes if path.startswith(p)), key=len, default=None)
        return prefixes[best] if best else "Other"

    count, unresolved = collections.Counter(), []
    included = collections.defaultdict(set)     # registry entry -> the classes its include lines reach
    for line in lines:
        m = re.match(r"\s*(DB-\d+)\s+(include|link)\s+(\S+)\s+->\s+(\S+)", line)
        if not m:
            sys.exit(f"roadmap-figures: not an allowlist line: {line}")
        entry, kind, source, target = m.groups()
        if kind == "include":
            included[entry].add(classify(target))
            count[classify(source), classify(target)] += 1
        elif re.search(r"9CRenderer|16CRendererContext", target):
            count[classify(source), "Core"] += 1
        else:
            unresolved.append((entry, classify(source)))
    # Any other symbol belongs to the one class its registry entry's include lines name, if they name one.
    for entry, source in unresolved:
        count[source, next(iter(included[entry])) if len(included[entry]) == 1 else "Other"] += 1
    return sorted((a, b, n) for (a, b), n in count.items())


def measure(tree, build):
    """(figures, references by archcheck class, violations); raises if a source is not what it should be."""
    edges = [l for l in (tree / "tests/architecture/allowlist.txt").read_text().splitlines()
             if l.strip() and not l.lstrip().startswith("#")]
    rows = {}
    for line in (tree / "tests/architecture/metrics-baseline.txt").read_text().splitlines():
        m = re.fullmatch(r"(\w+)\s+(\d+)\s+(\d+)\s*", line)
        if m:
            rows[m[1]] = int(m[2])
    registry = registry_counts((tree / "DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md").read_text())
    if "TOTAL" not in rows or not registry["Resolved"]:
        sys.exit("roadmap-figures: a source file has no data: the metrics baseline or the registry")
    figures = {"edges": len(edges), "refs": rows["TOTAL"],
               "registry_open": registry["Open"], "registry_resolved": registry["Resolved"]}
    if build:
        m = re.search(r"Total Tests: (\d+)", run("ctest", "--test-dir", str(build), "-N", "-L", "^determinism-sweep$"))
        if not m or m[1] == "0":
            sys.exit("roadmap-figures: the build directory has no determinism sweep")
        figures["sweep"] = int(m[1])
    return figures, rows, violations(tree, edges)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--tree", type=pathlib.Path, default=REPO)
    parser.add_argument("--build", type=pathlib.Path)
    parser.add_argument("--commit")
    args = parser.parse_args()

    data = REPO / "docs/site/data/roadmap.yaml"
    text = data.read_text()
    figures, rows, broken = measure(args.tree, args.build)
    changed = []

    def put(pattern, new, what):
        nonlocal text
        found = re.findall(pattern, text, re.M)
        if len(found) != 1:
            sys.exit(f"roadmap-figures: {what}: {len(found)} matches in {data}")
        old = found[0][1]
        if old != str(new):
            changed.append(f"{what}: {old} -> {new}")
            text = re.sub(pattern, lambda m: m[1] + str(new), text, flags=re.M)

    for name, value in figures.items():
        put(rf"^(  {name}: )(\d+)", value, name)
    for cls in re.findall(r"^  - \{.*class: (\w+),", text, re.M):
        put(rf"^(  - \{{.*class: {cls},.*now: )(\d+)", rows.get(cls, 0), f"{cls} references")

    block = re.compile(r"^violations:.*\n((?:  - .*\n)*)", re.M)
    lines = "".join(f"  - {{ from: {a}, to: {b}, edges: {n} }}\n" for a, b, n in broken)
    new_block = "violations:\n" + lines if broken else "violations: []\n"
    found = block.search(text)
    if not found:
        sys.exit(f"roadmap-figures: no violations block in {data}")
    if found[0] != new_block:
        changed.append("violations: now " + (", ".join(f"{a} -> {b} {n}" for a, b, n in broken) or "none"))
        text = block.sub(lambda m: new_block, text, count=1)

    for line in changed:
        print(line)
    if not changed:
        print("every measured figure is current")
    if args.write:
        today = datetime.date.today()
        commit = args.commit or run("git", "-C", str(args.tree), "rev-parse", "--short=8", "HEAD").strip()
        put(r'^(  date: ")([^"]*)', f"{today.day} {today:%B %Y}", "date")
        put(r'^(  commit: ")([^"]*)', commit, "commit")
        data.write_text(text)
        print(f"wrote {data}")
    return 1 if changed and not args.write else 0


if __name__ == "__main__":
    sys.exit(main())
