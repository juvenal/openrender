#!/usr/bin/env python3
# drive.py: spec 073 (binary RIB) test support, not a test. Runs a list of calls through the Python binding (src/python/prman.py).
#
#   drive.py <calls> <out> [<modes>]
#
# <calls> is the list the Lua driver (drive.lua) reads too, so that both bindings make the same calls: one call a line, the method name and
# its arguments separated by tabs, a line that starts with # is a comment. An argument is typed:
#   f:<number>   a float (f:inf, f:-inf and f:-0.0 too)     i:<integer>   an integer       s:<text>   a string (@OUT@ is <out>)
#   n:           None                                       a:<arg>,<arg>  a list of f:, i: and s: elements (a: alone is empty)
#   d:<key>=<arg> a parameter list of one key (two keys have no fixed order in Lua)
# <modes>, when given, receives a line for each way the binding opens its output (the open mode, the gzip mode, whether a pipe is text).
import builtins
import gzip
import os
import subprocess
import sys

sys.path.insert(0, os.environ.get("PRMAN_PYTHON_DIR", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "src", "python")))
from prman import Ri


def parse(text, out):
    kind, _, rest = text.partition(":")
    if kind == "f":
        return float(rest)
    if kind == "i":
        return int(rest)
    if kind == "s":
        return rest.replace("@OUT@", out)
    if kind == "n":
        return None
    if kind == "a":
        return [parse(element, out) for element in rest.split(",")] if rest else []
    if kind == "d":
        key, _, value = rest.partition("=")
        return {key: parse(value, out)}
    raise SystemExit("drive.py: cannot read the argument %r" % text)


def main():
    calls, out = sys.argv[1], sys.argv[2]
    modes = open(sys.argv[3], "w") if len(sys.argv) > 3 else None
    with open(calls) as f:
        lines = [line.rstrip("\n") for line in f]

    if modes is not None:
        real_open, real_gzip_open, real_popen = builtins.open, gzip.open, subprocess.Popen

        def recording_open(name, mode="r", *args, **kwargs):
            modes.write("open %s\n" % mode)
            modes.flush()
            return real_open(name, mode, *args, **kwargs)

        def recording_gzip_open(name, mode="rb", *args, **kwargs):
            modes.write("gzip.open %s\n" % mode)
            modes.flush()
            return real_gzip_open(name, mode, *args, **kwargs)

        class RecordingPopen(real_popen):
            def __init__(self, *args, **kwargs):
                modes.write("popen text=%s\n" % bool(kwargs.get("text") or kwargs.get("universal_newlines")))
                modes.flush()
                super().__init__(*args, **kwargs)

        builtins.open, gzip.open, subprocess.Popen = recording_open, recording_gzip_open, RecordingPopen

    ri = Ri()
    for line in lines:
        if not line.strip() or line.startswith("#"):
            continue
        fields = line.split("\t")
        getattr(ri, fields[0])(*[parse(field, out) for field in fields[1:]])


main()
