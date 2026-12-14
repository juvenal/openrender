# Shade_DocPaths_Mutation (spec 052, T157): the check of Shade_DocPaths must be able to go GREEN and to go RED, each time for its own reason. The real guide does not
# exist before T158, so this test writes a scratch guide of its own, composed from the header, the contract and the engine's header (so that it follows them), and
#   - runs check_doc_paths.cmake (MODE=guide) on it: it must PASS (the control: a check that cannot pass proves nothing);
#   - applies one mutation at a time, each in a scratch copy, and requires a FAILURE whose text names that mutation's reason.
#   cmake -DSOURCE_DIR=<repo> -DHEADER=<RSLShade.h> -DCONTRACTS=<contracts dir> -DCHECK=<check_doc_paths.cmake> -DWORK=<scratch dir> -P this
foreach(_v SOURCE_DIR HEADER CONTRACTS CHECK WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "run_doc_paths_mutation: -D${_v}= is required")
    endif()
endforeach()
if(NOT IS_ABSOLUTE "${WORK}")
    message(FATAL_ERROR "run_doc_paths_mutation: WORK must be an absolute path (got '${WORK}'): nothing was removed")
endif()
string(REGEX MATCHALL "/[^/]+" _parts "${WORK}")
list(LENGTH _parts _count)
if(_count LESS 4)
    message(FATAL_ERROR "run_doc_paths_mutation: WORK ('${WORK}') is too shallow to be a scratch directory: nothing was removed")
endif()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

set(DP_LIBRARY_ONLY ON)
include("${CHECK}") # the functions: dp_read, dp_norm, dp_facts
dp_facts()

# ---- the scratch guide ----
set(_rows "")
foreach(_v IN LISTS DP_ROWS)
    set(_start "${DP_ROW_START_${_v}}")
    string(APPEND _rows "| ${_v} | ${_start} (the rest of the header's row) |\n")
endforeach()
set(_features "")
foreach(_f IN LISTS DP_FEATURES)
    string(APPEND _features "`${_f}`, ")
endforeach()
set(_cats "")
foreach(_c IN LISTS DP_CATEGORIES)
    string(APPEND _cats "`${_c}` ")
endforeach()
set(_stat "")
foreach(_s IN LISTS DP_STATUSES)
    string(APPEND _stat "`${_s}` ")
endforeach()
set(_fields "")
foreach(_f IN LISTS DP_BATCH_FIELDS)
    string(APPEND _fields "| `${_f}` | its default |\n")
endforeach()
set(_changes "")
foreach(_id IN LISTS DP_ENGINE_IDS)
    string(APPEND _changes "| ${_id} | one engine change |\n")
endforeach()

set(_good "# The shading runtime library (scratch guide of a test)

RSLShade API ${DP_CURRENT}. The library is `libRSLShade`; see `src/libshader/shade/public/RSLShade.h`, `src/libshader/shade/public/RSLShade.hpp`,
`specs/052-shading-runtime-library/contracts/c-api.md`, `tests/rslshade/CMakeLists.txt` and `CMake/openRenderPublicHeaders.cmake`.

## Versions

| Version | Text |
|---|---|
${_rows}
## Lifetimes

In a program that also renders, destroy every session before RiBegin.

A handle's generation wraps after 2^32 reuses of its slot.

## Failure

An allocation failure inside LLVM ends the process; the library's own code reports OR_STATUS_OUT_OF_MEMORY.

What the engine prints, a shader's printf() and debug(), becomes a record of category ENGINE and severity INFO.

## Reserved features

${_features}are reserved: asking for one is refused.

The library does not offer area lights or rays in this version: they are reserved.

## Threads

The library calls host callbacks while it holds internal locks (rule 8), so a callback must not wait for anything a thread inside the library holds.

The tests show behaviour on the platforms and thread counts they ran on, and nothing more.

## Names

${_stat}
${_cats}
`ORENDER_INSTR_LEVEL` with `ORENDER_INSTR_OUTPUT`, and `OPENRENDER_DUMP_JIT_IR`, are the engine's developer switches. The session limits are 128 to 100000 for maxGridSize
with a default of 256 (the reference is SC-007); a texture name is read once per session through describeImage and readImage; a light run alone takes the ambient rule.
The warn-once flags stay per process.

| Field | Default |
|---|---|
${_fields}
| Change | Text |
|---|---|
${_changes}
The interface is kRendererServicesVersion ${DP_SERVICES_VERSION}.

```c
OrRslcResult *r = NULL;
orRslcCompile(compiler, &options, &in, &out, &r);
orRslsEvaluate(session, &what, &batch, &outputs, NULL);
```
")
file(WRITE "${WORK}/good.md" "${_good}")

function(_check NAME TEXT EXPECT_FAIL EXPECT_TEXT)
    file(WRITE "${WORK}/${NAME}.md" "${TEXT}")
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${SOURCE_DIR}" "-DHEADER=${HEADER}" "-DCONTRACTS=${CONTRACTS}" -DMODE=guide
        "-DGUIDE=${WORK}/${NAME}.md" -P "${CHECK}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    if(EXPECT_FAIL)
        if(_rc EQUAL 0)
            message(FATAL_ERROR "run_doc_paths_mutation: the mutation '${NAME}' was NOT caught")
        endif()
        string(FIND "${_out}${_err}" "${EXPECT_TEXT}" _at)
        if(_at LESS 0)
            message(FATAL_ERROR "run_doc_paths_mutation: the mutation '${NAME}' failed, but not for its own reason (expected \"${EXPECT_TEXT}\"):\n${_out}${_err}")
        endif()
        message(STATUS "run_doc_paths_mutation: '${NAME}' is caught (\"${EXPECT_TEXT}\")")
    else()
        if(NOT _rc EQUAL 0)
            message(FATAL_ERROR "run_doc_paths_mutation: the control '${NAME}' did not pass:\n${_out}${_err}")
        endif()
        message(STATUS "run_doc_paths_mutation: the control '${NAME}' passes")
    endif()
endfunction()

function(_mutate NAME OLD NEW EXPECT_TEXT)
    string(FIND "${_good}" "${OLD}" _at)
    if(_at LESS 0)
        message(FATAL_ERROR "run_doc_paths_mutation: the mutation '${NAME}' finds nothing to change (\"${OLD}\"): the scratch guide and the mutations disagree")
    endif()
    string(REPLACE "${OLD}" "${NEW}" _text "${_good}")
    _check("${NAME}" "${_text}" TRUE "${EXPECT_TEXT}")
endfunction()

_check(control "${_good}" FALSE "")
list(GET DP_ROWS 0 _row0)
list(GET DP_STATUSES 0 _status0)
list(GET DP_FEATURES 0 _feature0)
list(GET DP_ENGINE_IDS 0 _id0)
string(CONCAT _site "do" "cs/si" "te")

_mutate(wrong-version "RSLShade API ${DP_CURRENT}." "RSLShade API 9.9.9." "states API 9.9.9")
_mutate(missing-path "`CMake/openRenderPublicHeaders.cmake`" "`CMake/openRenderNoSuchFile.cmake`" "names nothing in the tree")
_mutate(missing-row "| ${_row0} | ${DP_ROW_START_${_row0}} (the rest of the header's row) |" "" "lacks the row ${_row0}")
_mutate(row-text-changed "${DP_ROW_START_${_row0}} (the rest" "something else entirely (the rest" "does not quote the header's text")
_mutate(no-o11 "destroy every session before RiBegin" "close the sessions in time" "O-11 rule")
_mutate(no-llvm-limit "An allocation failure inside LLVM ends the process;" "An allocation failure is reported;" "inside LLVM ends the process")
_mutate(no-generation-wrap "A handle's generation wraps after 2^32 reuses of its slot." "A handle is opaque." "generation wraps")
_mutate(no-printf-records "becomes a record of category ENGINE and severity INFO" "is printed" "printf() and debug() become records")
_mutate(area-lights-supported "The library does not offer area lights or rays in this version: they are reserved." "The library supports area lights and traces rays." "speaks of area lights or rays")
_mutate(race-free-claim "and nothing more." "and nothing more. The library is race-free on every platform." "claims \"race-free\"")
_mutate(no-rule-8 "The library calls host callbacks while it holds internal locks (rule 8), so a callback" "A callback" "rule 8")
_mutate(no-evidence-limits "on the platforms and thread counts they ran on" "everywhere" "limits of the concurrency evidence")
_mutate(missing-status "`${_status0}` " "" "does not name the status ${_status0}")
_mutate(missing-feature "`${_feature0}`, " "" "does not name the reserved feature ${_feature0}")
_mutate(missing-engine-change "| ${_id0} | one engine change |" "" "lacks ${_id0}")
_mutate(extra-engine-change "| ${_id0} | one engine change |" "| ${_id0} | one engine change |\n| E99 | an engine change the contract does not list |" "E99")
_mutate(wrong-services-version "kRendererServicesVersion ${DP_SERVICES_VERSION}" "kRendererServicesVersion 1.0.0" "kRendererServicesVersion ${DP_SERVICES_VERSION}")
_mutate(no-example "orRslsEvaluate(session, &what, &batch, &outputs, NULL);" "" "no fenced example")
_mutate(site-page "The warn-once flags stay per process." "The warn-once flags stay per process. See ${_site}/content/x.md." "names a site page")
message(STATUS "run_doc_paths_mutation: the control passes and all 19 mutations are caught, each for its own reason")
