#!/bin/sh
# GitHub #56: runs the tests of the given ctest selection with a private TMPDIR and fails if any entry is left in it.
# The scratch tests honour $TMPDIR, so what they leave is exactly what this directory holds afterwards. Opt-in (label
# tmp_leak), because it runs a second ctest inside this one.
#
# usage: check_no_tmp_leak.sh <build dir> <ctest selection args, e.g. -R regex or -L labels>
build="${1:?build dir}"; shift
priv="$(mktemp -d)" || exit 2
trap 'rm -rf "$priv"' EXIT
TMPDIR="$priv" ctest --test-dir "$build" "$@" -j2 >"$priv.log" 2>&1
status=$?
rm -f "$priv.log"
left=$(ls -A "$priv")
if [ -n "$left" ]; then
    echo "$left"
    echo "FAIL: the tests left $(echo "$left" | wc -l | tr -d ' ') entries in the private TMPDIR"
    exit 1
fi
[ $status -eq 0 ] || { echo "FAIL: the inner ctest run failed ($status)"; exit 1; }
echo "ok: the private TMPDIR is empty after the run"
