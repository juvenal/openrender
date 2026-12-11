#!/bin/sh
# Docs_NoSiteDependency_Fixture: the scan of check_no_site_dependency.sh passes on a clean miniature tree and fails on
# each kind of violation planted in it.
#
# usage: check_no_site_dependency_fixture.sh <check_no_site_dependency.sh>
check="${1:?scan script}"
work=$(mktemp -d) || exit 1
trap 'rm -rf "$work"' EXIT
rc=0

tree() { # a fresh clean tree
    rm -rf "$work/t"
    mkdir -p "$work/t/tests/support" "$work/t/src" "$work/t/CMake" "$work/t/scripts" "$work/t/.github/workflows" "$work/t/DEVNOTES_DETAILS"
    cd "$work/t" || exit 1
    for f in CMakeLists.txt CLAUDE.md DEVNOTES.md NEWS.md; do echo "clean" > $f; done
    echo '# No test reads docs/site.' > tests/comment.cmake
    echo 'if(p MATCHES "^docs/site/")' > tests/skip.cmake
    echo 'tests/skip.cmake:if(p MATCHES "^docs/site/")' > tests/support/site_dependency_allowlist.txt
    echo "      - 'docs/site/**'" > .github/workflows/deploy-site.yml
    echo "        working-directory: docs/site" > .github/workflows/check-site.yml
}
expect() { # expect <0|1> <what>
    sh "$check" "$work/t" > "$work/log" 2>&1
    got=$?
    if [ $got -eq "$1" ]; then echo "ok:   $2"; else echo "FAIL: $2 (exit $got, expected $1)"; cat "$work/log"; rc=1; fi
}

tree; expect 0 "a clean tree passes"
tree; echo 'file(READ "${ROOT}/docs/site/content/_index.md" t)' > tests/a.cmake; expect 1 "a test that reads a page"
tree; echo 'p = os.path.join("docs", "site")' > tests/a.py; expect 1 "a path built from parts"
tree; echo 'add_subdirectory(docs/site)' >> CMakeLists.txt; expect 1 "a build file"
tree; echo '#include "docs/site/x.h"' > src/a.cpp; expect 1 "a source file"
tree; echo 'run: ls docs/site' > .github/workflows/release.yml; expect 1 "another workflow"
tree; echo 'See docs/site/content/x.md.' >> DEVNOTES_DETAILS/A.md; expect 1 "a developer document"
tree; echo 'See https://juvenal.github.io/openrender/x/.' >> NEWS.md; expect 1 "a link to the published site"
tree; : > tests/support/site_dependency_allowlist.txt; expect 1 "a line that is not in the (empty) allowlist"
tree; rm tests/skip.cmake; expect 1 "a stale allowlist line"
tree; rm CLAUDE.md; expect 1 "a missing input"
exit $rc
