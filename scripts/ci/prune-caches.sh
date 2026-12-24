#!/usr/bin/env bash
# Delete the compiler caches nothing will read again, so the repository stays under GitHub's 10 GB
# cache limit and the libraries the nightly reads once a day are not evicted.
#   - On master, keep only the newest compiler cache of each platform, compiler and build type.
#   - Delete every compiler cache of a pull request: pull requests start from master's cache.
# Other caches (the vcpkg libraries, CodeQL's) are left alone.
#   GH_TOKEN, GH_REPO  set by the workflow; the token needs actions: write
set -euo pipefail

gh cache list --limit 1000 --json id,key,ref,createdAt > caches.json
jq -r '
  [ .[] | select(.key | startswith("ccache-")) ] as $c
  | ( $c | map(select(.ref | startswith("refs/pull/"))) )
  + ( $c | map(select(.ref == "refs/heads/master"))
         | group_by(.key | sub("-[0-9a-f]{40}$"; ""))
         | map(sort_by(.createdAt) | .[:-1]) | add // [] )
  | .[] | "\(.id) \(.ref) \(.key)"' caches.json > delete.txt

echo "deleting $(wc -l < delete.txt) compiler caches"
while read -r id ref key; do
    echo "  ${ref} ${key}"
    gh cache delete "${id}" || echo "  (already gone)"
done < delete.txt
