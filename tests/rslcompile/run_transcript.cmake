# run_transcript.cmake (spec 043, tasks.md T017): run a list of `oshader` invocations and record, for each, the exit
# status, stdout, stderr and the files it created (names and SHA-256); compare the record with a reference, or write it.
#
#   cmake -DMODE=compare|capture|emit|capture-nojit -DOSHADER=<oshader> -DCASES_FILE=<cases.cmake> -DCASES_DIR=<dir>
#         -DREFERENCE=<reference file> [-DREFERENCE_NOJIT=<file>] -DHAVE_LLVM=ON|OFF -DWORK=<scratch dir>
#         [-DRECAPTURE=ON] [-DOUT=<file>] -P run_transcript.cmake
#
#   compare         (default) the record against REFERENCE; fails on the first differing case, naming it. In a build without the
#                   JIT, the cases flagged JIT take their expected text from REFERENCE_NOJIT.
#   capture         writes REFERENCE only if it does not exist; replaces it only with RECAPTURE=ON (otherwise an error).
#   emit            writes the record to OUT (a scratch comparison; never a reference).
#   capture-nojit   (a build without the JIT) writes the JIT cases' record to REFERENCE_NOJIT, with the same no-overwrite rule.
#
# Every case runs from its own copy of CASES_DIR under WORK/<label> (a fresh directory), with SHADERS_INCLUDE, PPINC,
# OPENRENDER_DUMP_IR, ORENDER_INSTR_LEVEL and ORENDER_INSTR_OUTPUT unset (unless the case sets them) and LC_ALL=C (the wildcard's
# glob order); the scratch path is replaced by <WORK> and the banner's version by <version> in the text. The record is
#
#   ### <label>: exit <n>
#   --- stdout
#   ...
#   --- stderr
#   ...
#   --- files
#   <sha256>  <path relative to the case directory>      (files the run created or changed, sorted)
#
# Every check here fails on an unreadable or empty input (CLAUDE.md gotcha 43): no cases, no oshader, an empty reference and
# a missing case directory are errors, never a pass.

# the project floor: CMP0007 (a list keeps its empty elements) must be NEW on every CMake the platforms ship (Ubuntu 24.04: 3.28)
cmake_minimum_required(VERSION 3.19)

foreach(_v MODE OSHADER CASES_FILE CASES_DIR WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "run_transcript.cmake: ${_v} is not set")
    endif()
endforeach()
if(NOT EXISTS "${OSHADER}")
    message(FATAL_ERROR "run_transcript.cmake: ${OSHADER} does not exist: build the tree first")
endif()
if(NOT IS_DIRECTORY "${CASES_DIR}")
    message(FATAL_ERROR "run_transcript.cmake: ${CASES_DIR} is not a directory")
endif()

# --- the cases ---------------------------------------------------------------------------------------------------
set(RSLC_CASES "")
# rslc_case(<label> [JIT] [ARGS a...] [ENV k=v...]): the case list's one entry is "label|jit|args joined by ^|env joined by ^"
function(rslc_case label)
    cmake_parse_arguments(C "JIT" "" "ARGS;ENV" ${ARGN})
    set(_jit 0)
    if(C_JIT)
        set(_jit 1)
    endif()
    string(JOIN "^" _args ${C_ARGS})
    string(JOIN "^" _env ${C_ENV})
    set(_all ${RSLC_CASES})
    list(APPEND _all "${label}|${_jit}|${_args}|${_env}")
    set(RSLC_CASES "${_all}" PARENT_SCOPE)
endfunction()
include("${CASES_FILE}")
if(NOT RSLC_CASES)
    message(FATAL_ERROR "run_transcript.cmake: ${CASES_FILE} defines no case")
endif()

# --- the record --------------------------------------------------------------------------------------------------
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

# sha256 of every regular file under dir -> list of "<sha>  <relative path>" (sorted)
function(rslc_file_hashes dir out)
    file(GLOB_RECURSE _files RELATIVE "${dir}" "${dir}/*")
    list(SORT _files)
    set(_lines "")
    foreach(_f IN LISTS _files)
        file(SHA256 "${dir}/${_f}" _h)
        list(APPEND _lines "${_h}  ${_f}")
    endforeach()
    set(${out} "${_lines}" PARENT_SCOPE)
endfunction()

set(RSLC_RECORD_COUNT 0)
foreach(_entry IN LISTS RSLC_CASES)
    string(REPLACE "|" ";" _f "${_entry}")
    list(GET _f 0 _label)
    list(GET _f 1 _jit)
    list(LENGTH _f _n)
    set(_args "")
    set(_envs "")
    if(_n GREATER 2)
        list(GET _f 2 _a)
        string(REPLACE "^" ";" _args "${_a}")
    endif()
    if(_n GREATER 3)
        list(GET _f 3 _e)
        string(REPLACE "^" ";" _envs "${_e}")
    endif()
    if(MODE STREQUAL "capture-nojit" AND NOT _jit)
        continue()
    endif()

    set(_dir "${WORK}/${_label}")
    file(REMOVE_RECURSE "${_dir}")
    file(COPY "${CASES_DIR}/" DESTINATION "${_dir}")
    rslc_file_hashes("${_dir}" _before)

    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env --unset=SHADERS_INCLUDE --unset=PPINC --unset=OPENRENDER_DUMP_IR
                --unset=ORENDER_INSTR_LEVEL --unset=ORENDER_INSTR_OUTPUT LC_ALL=C ${_envs}
                "${OSHADER}" ${_args}
        WORKING_DIRECTORY "${_dir}"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)

    rslc_file_hashes("${_dir}" _after)
    set(_new "")
    foreach(_line IN LISTS _after)
        list(FIND _before "${_line}" _idx)
        if(_idx EQUAL -1)
            list(APPEND _new "${_line}")
        endif()
    endforeach()
    string(REPLACE ";" "\n" _files_text "${_new}")
    if(_new)
        set(_files_text "${_files_text}\n")
    endif()

    string(REPLACE "${_dir}" "<WORK>" _out "${_out}")
    string(REPLACE "${_dir}" "<WORK>" _err "${_err}")
    # the version in the banner moves with the tracked pre-release marker (GitHub #360): only that token is replaced
    string(REGEX REPLACE "(Open Rendering Tools )[^ ]+( \\(Adheres)" "\\1<version>\\2" _out "${_out}")
    string(REGEX REPLACE "(Open Rendering Tools )[^ ]+( \\(Adheres)" "\\1<version>\\2" _err "${_err}")
    set(_block "### ${_label}: exit ${_rc}\n--- stdout\n${_out}--- stderr\n${_err}--- files\n${_files_text}")
    math(EXPR RSLC_RECORD_COUNT "${RSLC_RECORD_COUNT} + 1")
    set(RSLC_RECORD_LABEL_${RSLC_RECORD_COUNT} "${_label}")
    set(RSLC_RECORD_JIT_${RSLC_RECORD_COUNT} "${_jit}")
    set(RSLC_RECORD_TEXT_${RSLC_RECORD_COUNT} "${_block}")
endforeach()

function(rslc_join_records out)
    set(_t "")
    foreach(_i RANGE 1 ${RSLC_RECORD_COUNT})
        string(APPEND _t "${RSLC_RECORD_TEXT_${_i}}")
    endforeach()
    set(${out} "${_t}" PARENT_SCOPE)
endfunction()

# split a record file into blocks: sets <prefix>_COUNT, <prefix>_LABEL_<i> and <prefix>_TEXT_<i> in the caller's scope
function(rslc_split text prefix)
    set(_count 0)
    set(_rest "${text}")
    if(NOT "${_rest}" MATCHES "^### ")
        message(FATAL_ERROR "run_transcript.cmake: a record does not start with '### '")
    endif()
    while(NOT "${_rest}" STREQUAL "")
        string(FIND "${_rest}" "\n### " _next)
        if(_next EQUAL -1)
            set(_block "${_rest}")
            set(_rest "")
        else()
            math(EXPR _cut "${_next} + 1")
            string(SUBSTRING "${_rest}" 0 ${_cut} _block)
            string(SUBSTRING "${_rest}" ${_cut} -1 _rest)
        endif()
        string(FIND "${_block}" ": exit " _lend)
        if(_lend EQUAL -1)
            message(FATAL_ERROR "run_transcript.cmake: a record block has no ': exit ' header")
        endif()
        math(EXPR _llen "${_lend} - 4")
        string(SUBSTRING "${_block}" 4 ${_llen} _lab)
        math(EXPR _count "${_count} + 1")
        set(${prefix}_LABEL_${_count} "${_lab}" PARENT_SCOPE)
        set(${prefix}_TEXT_${_count} "${_block}" PARENT_SCOPE)
    endwhile()
    set(${prefix}_COUNT ${_count} PARENT_SCOPE)
endfunction()

function(rslc_read_reference path out)
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "run_transcript.cmake: the reference ${path} does not exist (capture it on the unchanged tree)")
    endif()
    file(READ "${path}" _t)
    if("${_t}" STREQUAL "")
        message(FATAL_ERROR "run_transcript.cmake: the reference ${path} is empty")
    endif()
    set(${out} "${_t}" PARENT_SCOPE)
endfunction()

function(rslc_write_unless_present path text)
    if(EXISTS "${path}" AND NOT RECAPTURE)
        message(FATAL_ERROR "run_transcript.cmake: ${path} exists and is not replaced (configure with -DOR043_RECAPTURE=ON to replace it)")
    endif()
    get_filename_component(_d "${path}" DIRECTORY)
    file(MAKE_DIRECTORY "${_d}")
    file(WRITE "${path}" "${text}")
    message(STATUS "run_transcript.cmake: wrote ${path}")
endfunction()

rslc_join_records(_record)
if(MODE STREQUAL "emit")
    if(NOT OUT)
        message(FATAL_ERROR "run_transcript.cmake: MODE=emit needs OUT")
    endif()
    file(WRITE "${OUT}" "${_record}")
    message(STATUS "run_transcript.cmake: wrote ${OUT} (${RSLC_RECORD_COUNT} cases)")
elseif(MODE STREQUAL "capture")
    rslc_write_unless_present("${REFERENCE}" "${_record}")
elseif(MODE STREQUAL "capture-nojit")
    if(HAVE_LLVM)
        message(FATAL_ERROR "run_transcript.cmake: capture-nojit runs against an oshader built without the JIT")
    endif()
    rslc_write_unless_present("${REFERENCE_NOJIT}" "${_record}")
elseif(MODE STREQUAL "compare")
    rslc_read_reference("${REFERENCE}" _ref)
    rslc_split("${_ref}" REF)
    set(NJ_COUNT 0)
    if(NOT HAVE_LLVM)
        rslc_read_reference("${REFERENCE_NOJIT}" _nj)
        rslc_split("${_nj}" NJ)
    endif()
    # expected text per label
    foreach(_i RANGE 1 ${REF_COUNT})
        set(EXPECT_${REF_LABEL_${_i}} "${REF_TEXT_${_i}}")
    endforeach()
    if(NJ_COUNT GREATER 0)
        foreach(_i RANGE 1 ${NJ_COUNT})
            set(EXPECT_${NJ_LABEL_${_i}} "${NJ_TEXT_${_i}}")
        endforeach()
    endif()
    set(_failed 0)
    foreach(_i RANGE 1 ${RSLC_RECORD_COUNT})
        set(_lab "${RSLC_RECORD_LABEL_${_i}}")
        if(NOT DEFINED EXPECT_${_lab})
            message(SEND_ERROR "case '${_lab}' has no expected text in ${REFERENCE}")
            math(EXPR _failed "${_failed} + 1")
        elseif(NOT "${RSLC_RECORD_TEXT_${_i}}" STREQUAL "${EXPECT_${_lab}}")
            message(SEND_ERROR "case '${_lab}' differs from the reference ${REFERENCE}\n--- expected\n${EXPECT_${_lab}}\n--- got\n${RSLC_RECORD_TEXT_${_i}}")
            math(EXPR _failed "${_failed} + 1")
        endif()
        if(_failed GREATER 0)
            break()
        endif()
    endforeach()
    if(_failed EQUAL 0 AND NOT RSLC_RECORD_COUNT EQUAL REF_COUNT)
        message(SEND_ERROR "the reference ${REFERENCE} holds ${REF_COUNT} cases, this run ${RSLC_RECORD_COUNT}")
        set(_failed 1)
    endif()
    if(_failed GREATER 0)
        message(FATAL_ERROR "Oshader_Transcript: failed (first differing case named above)")
    endif()
    message(STATUS "Oshader_Transcript: ${RSLC_RECORD_COUNT} cases match ${REFERENCE}")
else()
    message(FATAL_ERROR "run_transcript.cmake: unknown MODE '${MODE}'")
endif()
