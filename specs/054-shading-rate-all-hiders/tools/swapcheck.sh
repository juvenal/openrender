#!/bin/sh
# swapcheck.sh: spec 054's free-swap gate for long jobs (maintainer rule, 2026-11-23).
#
#   swapcheck.sh                 print `sysctl vm.swapusage`, exit 1 when free swap < 1024 MB
#   swapcheck.sh --min <MB>      raise the threshold (never below 1024)
#   swapcheck.sh --wait <min>    poll once a minute until the threshold is met (exit 0) or <min> minutes pass (exit 1)
#
# SWAPCHECK_FAKE="<text>" replaces the `sysctl vm.swapusage` output (the tool's own test). The tool never starts
# a job and calls no git.

min=1024
wait_min=0
while [ $# -gt 0 ]; do
    case "$1" in
    --min)
        shift
        [ $# -gt 0 ] || { echo "swapcheck: --min needs a value" >&2; exit 2; }
        min="$1"
        ;;
    --wait)
        shift
        [ $# -gt 0 ] || { echo "swapcheck: --wait needs minutes" >&2; exit 2; }
        wait_min="$1"
        ;;
    *)
        echo "swapcheck: unknown argument $1" >&2
        exit 2
        ;;
    esac
    shift
done

# --min may raise the threshold, never lower it below 1 GiB.
min=$(awk -v m="$min" 'BEGIN { m += 0; if (m < 1024) m = 1024; printf "%d", m }')

reading() {
    if [ -n "${SWAPCHECK_FAKE:-}" ]; then
        printf '%s\n' "$SWAPCHECK_FAKE"
    else
        sysctl vm.swapusage
    fi
}

# Prints the free swap in whole MB (the K, M and G suffixes and fractional values are parsed).
free_mb() {
    reading | awk '
        {
            for (i = 1; i <= NF; i++)
                if ($i == "free" && $(i + 1) == "=") {
                    v = $(i + 2)
                    u = substr(v, length(v), 1)
                    n = substr(v, 1, length(v) - 1) + 0
                    if (u == "G") n *= 1024
                    else if (u == "K") n /= 1024
                    else if (u != "M") { print "ERR"; exit }
                    printf "%d\n", n
                    exit
                }
        }'
}

attempt=0
while :; do
    r=$(reading)
    f=$(free_mb)
    if [ -z "$f" ] || [ "$f" = "ERR" ]; then
        echo "swapcheck: cannot parse the swap reading: $r" >&2
        exit 2
    fi
    echo "$r"
    if [ "$f" -ge "$min" ]; then
        echo "swapcheck: free ${f} MB >= ${min} MB: ok"
        exit 0
    fi
    echo "swapcheck: free ${f} MB < ${min} MB: below the limit"
    attempt=$((attempt + 1))
    if [ "$attempt" -gt "$wait_min" ]; then
        exit 1
    fi
    sleep 60
done
