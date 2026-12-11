#!/usr/bin/env bash
# Check out vcpkg at the baseline of vcpkg.json and build the macOS libraries with it.
#   CACHED  true when ~/.cache/vcpkg-installed was restored; then nothing is built
set -euo pipefail

root="${HOME}/.vcpkg"
installed="${HOME}/.cache/vcpkg-installed"
baseline="$(sed -nE 's/.*"builtin-baseline": *"([0-9a-f]{40})".*/\1/p' vcpkg.json)"
[ -n "${baseline}" ] || { echo "setup-vcpkg.sh: vcpkg.json has no builtin-baseline" >&2; exit 1; }

mkdir -p "${root}"
git -C "${root}" init --quiet
git -C "${root}" fetch --quiet --depth 1 https://github.com/microsoft/vcpkg.git "${baseline}"
git -C "${root}" checkout --quiet "${baseline}"
"${root}/bootstrap-vcpkg.sh" -disableMetrics

export VCPKG_ROOT="${root}"
if [ "${CACHED:-}" != true ]; then
    case "$(uname -m)" in
        arm64) triplet=arm64-osx-openrender ;;
        *) triplet=x64-osx-openrender ;;
    esac
    "${root}/vcpkg" install --triplet "${triplet}" --overlay-triplets=CMake/vcpkg-triplets \
        --x-install-root="${installed}" --clean-after-build
fi
