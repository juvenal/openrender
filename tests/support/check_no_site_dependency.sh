#!/bin/sh
# Docs_NoSiteDependency (constitution 1.6.0, Principle VII): the documentation site depends on the project, never the
# other way round. Fails, naming file and line, when
#   1. a test or build file outside comments refers to the site's folder or address, unless the exact line is in
#      tests/support/site_dependency_allowlist.txt (lines that only skip the site);
#   2. a developer document (CLAUDE.md, DEVNOTES.md, NEWS.md, DEVNOTES_DETAILS/) refers to it: no exception;
#   3. the allowlist holds a line that no longer exists.
# The site's own workflows (deploy-site.yml, check-site.yml) are exempt. It is a text scan: a glob over all of docs/ is not seen. No git.
#
# usage: check_no_site_dependency.sh <source root>
root="${1:?source root}"
cd "$root" || exit 1
work=$(mktemp -d) || exit 1
trap 'rm -rf "$work"' EXIT
allow=tests/support/site_dependency_allowlist.txt
pattern='docs/site([^[:alnum:]_-]|$)|"docs"[[:space:]]*[,/][[:space:]]*"site|juvenal\.github\.io/openrender'

# A scan that reads nothing must not pass.
for p in tests src CMake scripts .github/workflows CMakeLists.txt CLAUDE.md DEVNOTES.md NEWS.md DEVNOTES_DETAILS "$allow"; do
    [ -e "$p" ] || { echo "FAIL: $p does not exist under $root"; exit 1; }
done

find CMakeLists.txt tests src CMake scripts -type f \( -name CMakeLists.txt -o -name '*.cmake' -o -name '*.in' \
    -o -name '*.sh' -o -name '*.py' -o -name '*.lua' -o -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \
    -o -name '*.m' -o -name '*.mm' -o -name '*.swift' -o -name '*.y' -o -name '*.l' \) \
    ! -path 'tests/support/check_no_site_dependency*.sh' -exec grep -nE "$pattern" /dev/null {} + > "$work/code.raw"
find .github/workflows -type f ! -name deploy-site.yml ! -name check-site.yml -exec grep -nE "$pattern" /dev/null {} + >> "$work/code.raw"
# Whole-line comments may name the site ("# ..." and "// ..."; a C directive has no blank after its '#').
grep -vE '^[^:]+:[0-9]+:[[:space:]]*(//|#+[[:space:]]|#$)' "$work/code.raw" > "$work/code"
find CLAUDE.md DEVNOTES.md NEWS.md DEVNOTES_DETAILS -type f -name '*.md' \
    -exec grep -nE "$pattern" /dev/null {} + > "$work/docs"

# path:line:text -> path:text, so that the allowlist does not depend on line numbers
sed -E 's/^([^:]+):[0-9]+:/\1:/' "$work/code" > "$work/found"
grep -vE '^(#|$)' "$allow" > "$work/allowed"

rc=0
printf '\n' >> "$work/allowed.1"; cat "$work/allowed" >> "$work/allowed.1" # never empty: awk tells the files apart by it
awk 'FILENAME == ARGV[1] { ok[$0] = 1; next }
     { line = $0; p = index(line, ":"); rest = substr(line, p + 1); q = index(rest, ":")
       if (!((substr(line, 1, p) substr(rest, q + 1)) in ok)) print line }' "$work/allowed.1" "$work/code" > "$work/bad"
if [ -s "$work/bad" ]; then
    cat "$work/bad"
    echo "FAIL: a test or build file refers to the documentation site (constitution, Principle VII); read the developer"
    echo "      documents instead. A line that only skips the site goes into $allow"
    rc=1
fi
if [ -s "$work/docs" ]; then
    cat "$work/docs"
    echo "FAIL: a developer document points at the documentation site (constitution, Principle VII)"
    rc=1
fi
grep -vxFf "$work/found" "$work/allowed" > "$work/stale" # an empty "found" matches nothing: every line is stale
if [ -s "$work/stale" ]; then
    cat "$work/stale"
    echo "FAIL: $allow holds the lines above, which no file contains any more"
    rc=1
fi
[ $rc -eq 0 ] && echo "ok: no test, build file or developer document depends on the documentation site"
exit $rc
