#!/bin/bash
# Shade_Lifetimes_Leaks (macOS): run a program under `leaks --atExit` and pass only when leaks exits with status 0 and reports no leak.
#
#   run_leaks.sh <limit in seconds> <program> [arguments...]
#
# Why a wrapper (GitHub #338): on a hosted macOS runner the bare `leaks --atExit -- program` printed a clean report two seconds after launch and then
# never ended, so ctest killed it at 900 s with nothing to show why. The cause is not known (it does not reproduce locally). leaks writes into a file
# here, not into ctest's pipe: if a process left holding that pipe open was the cause, this removes it. If leaks itself (or the program) hangs, the
# limit prints the process table and a sample of leaks and of every process of its group, kills them and fails.
set -u
limit=$1
shift
report=leaks-report.txt
rm -f "$report"

set -m # leaks and what it starts run in a process group of their own, which the limit kills whole
leaks --atExit -- "$@" >"$report" 2>&1 </dev/null &
pid=$!
set +m

waited=0
while kill -0 "$pid" 2>/dev/null; do
    if [ "$waited" -ge "$limit" ]; then
        echo "FAIL leaks (pid $pid) has not exited after ${limit} s; its output so far:"
        cat "$report"
        echo "---- processes"
        ps -axo pid,ppid,pgid,stat,etime,command
        group=$(ps -o pgid= -p "$pid" | tr -d ' ')
        members=$pid
        if [ -n "$group" ]; then
            members=$(pgrep -g "$group" | grep -vx "$$")
        fi
        echo "---- process group $group: $(echo $members)"
        for p in $members; do
            echo "---- sample of pid $p"
            sample "$p" 2 2>&1
        done
        kill -9 $members 2>/dev/null
        exit 1
    fi
    sleep 1
    waited=$((waited + 1))
done
wait "$pid"
status=$?

cat "$report"
if [ "$status" -ne 0 ]; then
    echo "FAIL leaks exited with status $status"
    exit 1
fi
if ! grep -qE '^Process [0-9]+: 0 leaks for 0 total leaked bytes\.$' "$report"; then
    echo "FAIL the report does not say \"0 leaks for 0 total leaked bytes\""
    exit 1
fi
echo "leaks: clean report, exited after about ${waited} s"
exit 0
