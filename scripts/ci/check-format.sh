#!/usr/bin/env bash
# List, as Markdown, the changed C and C++ files that clang-format would change and that were
# clean before. Files that were not clean before are left out: the project does not reformat them.
#   check-format.sh <base commit>
set -euo pipefail

base="${1:?base commit}"

# is_clean <commit> <file>
is_clean() {
    local text
    text="$(git show "$1:$2"; printf x)"
    cmp -s <(printf %s "${text%x}") <(printf %s "${text%x}" | clang-format --style=file --assume-filename="$2")
}

bad=()
while IFS=$'\t' read -r status file; do
    if [ "${status}" = M ] && ! is_clean "${base}" "${file}"; then continue; fi
    is_clean HEAD "${file}" || bad+=("${file}")
done < <(git diff --no-renames --name-status --diff-filter=AM "${base}" HEAD -- \
    'src/*.c' 'src/*.cpp' 'src/*.h' 'src/*.hpp' 'tests/*.c' 'tests/*.cpp' 'tests/*.h' 'tests/*.hpp')

echo "## Formatting"
if [ "${#bad[@]}" -eq 0 ]; then
    echo "Every changed file that was formatted before still is."
else
    echo "clang-format would change these files, which are new or were formatted before:"
    # shellcheck disable=SC2016 # the backticks are Markdown
    printf -- '- `%s`\n' "${bad[@]}"
fi
