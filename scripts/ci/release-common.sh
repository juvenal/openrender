# shellcheck shell=bash
# The steps nightly.sh and release.sh share. Sourced, not run.

# Ready ./packages for upload and write packages/SHA256SUMS. Fails unless there are 10 packages: 4 .deb, 4 Linux
# archives, 2 for macOS.
checksum_packages() {
    # GitHub turns "~" in an asset's name into ".", so rename first: SHA256SUMS must list the names people download.
    local file count
    for file in packages/*~*; do
        [ ! -e "${file}" ] || mv -n "${file}" "${file//\~/.}"
    done
    (cd packages && sha256sum -- * > SHA256SUMS && cat SHA256SUMS)
    count="$(wc -l < packages/SHA256SUMS)"
    [ "${count}" -eq 10 ] || { echo "expected 10 packages, got ${count}" >&2; return 1; }
}

# The tests skipped because of open issues, as a Markdown list, from the tree's own tests/ci/skips.txt.
skipped_tests() {
    echo "Tests skipped because of open issues:"
    echo
    { grep -vE '^[[:space:]]*(#|$)' tests/ci/skips.txt || true; } |
        awk -F' *[|] *' '{ printf "- `%s` (%s): %s\n", $1, $2, $3 }'
}

# The X.Y.Z of project(openRender VERSION ...) in the given file, ./CMakeLists.txt by default.
project_version() {
    sed -nE '/^project\(openRender/,/\)/s/^ *VERSION +([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "${1:-CMakeLists.txt}"
}

# The prerelease marker (OPENRENDER_VERSION_PRERELEASE_DEFAULT) in the given file, ./CMakeLists.txt by default.
prerelease_marker() {
    sed -nE 's/^set\(OPENRENDER_VERSION_PRERELEASE_DEFAULT "([^"]*)"\).*/\1/p' "${1:-CMakeLists.txt}"
}
