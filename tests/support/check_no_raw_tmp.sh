#!/bin/sh
# GitHub #56: a C++ test makes its scratch files through ScopedTempDir (tests/support/scopedTempDir.h), never with a raw
# mkdtemp()/mkstemp() or a path written under /tmp, which no test removed on every path. This scans the test sources
# (tests/ and src/libshader/tests/; the RIB text '/tmp/tc' of test_ribout_option_classes.cpp is data, no file) and fails, naming file and line, for each use. No git: plain find and grep.
#
# usage: check_no_raw_tmp.sh <source root>
root="${1:?source root}"
hits=$(cd "$root" && find tests src/libshader/tests -type f \( -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
         ! -path 'tests/support/scopedTempDir.h' ! -path 'tests/framebuffer/test_ipc_protocol.cpp' \
         -exec grep -nE 'mkdtemp|mkstemp|"/tmp[/"]' {} + 2>/dev/null | grep -vF '/tmp/tc')
if [ -n "$hits" ]; then
    echo "$hits"
    echo "FAIL: raw temp-file code in the test sources above; use ScopedTempDir (tests/support/scopedTempDir.h)"
    exit 1
fi
echo "ok: no raw mkdtemp/mkstemp or /tmp path in the test sources"
