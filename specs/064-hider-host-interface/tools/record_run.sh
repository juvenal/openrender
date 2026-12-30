#!/bin/bash
# Spec 064 (tasks.md T018 to T021): runs the recordings on build-rec, the instrumented build of the STARTING tree (tools/record-base.patch).
#
#   record_run.sh <worktree of the branch> <build-rec directory> <output directory>
#
# Renders each recording scene with `orender -t:1` in a scratch directory with OR064_TRACE=<out>/<scene>.trace (B-4 to B-7) and runs
# net_record on netbucket-tsm.rib (B-6). Then make_fixtures.py turns the traces into tests/hider_host/fixtures/. Run under
# `~/.claude/bin/cpujob`; it renders one scene at a time and starts nothing in the background.
set -u
WT="$1"; REC="$2"; OUT="$3"
mkdir -p "$OUT"
export SHADERS="$REC/shaders"
export ORENDERHOME="$WT"
export DISPLAYS="$REC/src/display/file"
export GEOMETRIES="$WT/geometry"
SC="$WT/specs/064-hider-host-interface/tools/scenes"
status=0
for s in filter-pre-reyes filter-pre-zbuffer filter-pre-raytrace crop-window-reyes crop-window-zbuffer crop-window-raytrace \
         work-photon-twobundle photon-bundles rayflags-sequence; do
    d="$OUT/scratch-$s"; rm -rf "$d"; mkdir -p "$d"
    rm -f "$OUT/$s.trace"
    ( cd "$d" && OR064_TRACE="$OUT/$s.trace" "$REC/src/orender/orender" -t:1 "$SC/$s.rib" > "$OUT/$s.log" 2>&1 )
    rc=$?
    echo "$s exit $rc, $(wc -l < "$OUT/$s.trace" 2>/dev/null || echo 0) trace lines"
    [ $rc -ne 0 ] && status=1
    rm -rf "$d"
done
# B-6: the server side of a one-bucket frame with a client on a socketpair
d="$OUT/scratch-net"; rm -rf "$d"; mkdir -p "$d"
( cd "$d" && OR064_TRACE="$OUT/netbucket-tsm.trace" "$REC/tests/hider_host_rec/net_record" "$SC/netbucket-tsm.rib" "$OUT/net-reyes" > "$OUT/net-reyes.log" 2>&1 )
rc=$?; echo "net_record exit $rc"; [ $rc -ne 0 ] && status=1
rm -rf "$d"
exit $status
