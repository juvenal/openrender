#!/usr/bin/env bash
# Spec 063 (tasks.md T005, T095): turn precomp's raw output into the form of the tracked src/ri/hiders/stochasticPrimitives.h:
# the 18-line licence header of the tracked file, one blank line, the raw text, formatted with the repo's .clang-format
# (the tracked file was formatted by commit aa3c684d; the procedure was checked on clang-format 23.1.7 against the committed raw
# reference, byte for byte). No git, no build.
#
#   tools/format_precomp.sh <raw precomp output> <output file> [<tracked header to take the licence from>]
set -euo pipefail
raw="${1:?usage: format_precomp.sh RAW OUT [TRACKED]}"
out="${2:?usage: format_precomp.sh RAW OUT [TRACKED]}"
root="$(cd "$(dirname "$0")/../../.." && pwd)"
tracked="${3:-${root}/src/ri/hiders/stochasticPrimitives.h}"
{ head -18 "${tracked}"; echo; cat "${raw}"; } \
    | clang-format "-style=file:${root}/.clang-format" --assume-filename=src/ri/hiders/stochasticPrimitives.h > "${out}"
echo "format_precomp.sh: $(clang-format --version) wrote ${out}"
