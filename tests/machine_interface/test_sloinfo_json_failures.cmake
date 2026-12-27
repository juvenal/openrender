# Spec 067 (T028; FR-021, FR-022, O3): Sloinfo_JsonFailures. What `sloinfo --json` prints and returns when a file cannot be described, and when
# there is no file at all.
#
#   - a missing file: one object, status `notFound`, status 1, nothing on stderr (the object says why);
#   - a `.slo` with no embedded metadata: status `noMetadata` (a tree with the JIT) and, in a tree configured with -DOPENRENDER_ENABLE_JIT=OFF,
#     status `unsupported` (that row is registered only there and is run once, at converge, by T160; a JIT tree runs the other one);
#   - two files of which one is bad: an array in the order given, each object with its own status, status 1; two good files: an array and 0;
#     one file: an object, not an array; the option may come after the file names;
#   - no file argument, in an empty directory and in a directory with shaders: `[]` on stdout, the usage on stderr, status 1;
#   - without --json the usage and the status are what they were on the starting tree (reference/sloinfo-usage.txt, recorded from it).
# Every object is validated with mi_schema against sloinfo.schema.json. A check that reads nothing fails (CLAUDE.md gotcha 43).
#
#   - `--rslo` and `--slo` combine with `--json`, before or after it, and force the format as they do in the text form (the maintainer's decision
#     of 2026-12-22): the JSON of that format's reading of the file.
#
#   cmake -DSLOINFO=<exe> -DMI_SCHEMA=<exe> -DSCHEMA=<json> -DSHADER=<a .rslo file> -DSHADER2=<another .rslo file> -DSLOSHADER=<a .slo file,
#         which a JIT-less tree does not have> -DUSAGE=<reference text> -DWORK=<dir> -DJIT=ON|OFF -P test_sloinfo_json_failures.cmake
cmake_minimum_required(VERSION 3.19)

foreach(_v SLOINFO MI_SCHEMA SCHEMA SHADER SHADER2 SLOSHADER USAGE WORK JIT)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "JsonFailures: ${_v} is not set")
    endif()
    if(NOT _v STREQUAL "WORK" AND NOT _v STREQUAL "JIT" AND NOT (_v STREQUAL "SLOSHADER" AND NOT JIT) AND NOT EXISTS "${${_v}}")
        message(FATAL_ERROR "JsonFailures: ${${_v}} does not exist")
    endif()
endforeach()

set_property(GLOBAL PROPERTY JF_CHECKS 0)
set_property(GLOBAL PROPERTY JF_FAILURES 0)

# expect_eq(<what> <actual> <expected>) and expect_true(<what> <1 or 0>) count in global properties (a macro would parse a value that holds
# a quote or a backslash again)
function(jf_count property)
    get_property(n GLOBAL PROPERTY ${property})
    math(EXPR n "${n} + 1")
    set_property(GLOBAL PROPERTY ${property} ${n})
endfunction()
function(expect_eq what actual expected)
    jf_count(JF_CHECKS)
    if(NOT "${actual}" STREQUAL "${expected}")
        jf_count(JF_FAILURES)
        message(STATUS "FAIL: ${what}: got [${actual}], wanted [${expected}]")
    endif()
endfunction()
function(expect_true what flag)
    jf_count(JF_CHECKS)
    if(NOT flag)
        jf_count(JF_FAILURES)
        message(STATUS "FAIL: ${what}")
    endif()
endfunction()
# not_empty(<out> <text>): 1 when the text holds something
function(not_empty out text)
    if("${text}" STREQUAL "")
        set(${out} 0 PARENT_SCOPE)
    else()
        set(${out} 1 PARENT_SCOPE)
    endif()
endfunction()

# run(<label> <working directory> <arguments...>): sets <label>_OUT, <label>_ERR and <label>_RC in the caller
function(run label dir)
    file(MAKE_DIRECTORY "${dir}")
    execute_process(COMMAND "${SLOINFO}" ${ARGN}
        WORKING_DIRECTORY "${dir}"
        OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc)
    set(${label}_OUT "${out}" PARENT_SCOPE)
    set(${label}_ERR "${err}" PARENT_SCOPE)
    set(${label}_RC "${rc}" PARENT_SCOPE)
endfunction()

# json_member(<out> <json> <member or index>...): the value text, or <absent> when there is none
function(json_member out json)
    string(JSON value ERROR_VARIABLE err GET "${json}" ${ARGN})
    if(err)
        set(value "<absent>")
    endif()
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

# json_type(<out> <json>): OBJECT, ARRAY, STRING, ... or <not json>
function(json_type out json)
    string(JSON value ERROR_VARIABLE err TYPE "${json}")
    if(err)
        set(value "<not json>")
    endif()
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

# json_object(<out> <json> <index>): the text of item <index> of an array
function(json_item out json index)
    string(JSON value ERROR_VARIABLE err GET "${json}" ${index})
    if(err)
        set(value "")
    endif()
    set(${out} "${value}" PARENT_SCOPE)
endfunction()

# check_object(<label> <json> <status word> <file as given>): one object of a failure or a success: the members every object has, and mi_schema
function(check_object label json status given)
    json_type(_kind "${json}")
    expect_eq("${label}: kind" "${_kind}" "OBJECT")
    json_member(_t "${json}" type)
    expect_eq("${label}: type" "${_t}" "shader")
    json_member(_s "${json}" schema)
    expect_eq("${label}: schema" "${_s}" "1.0.0")
    json_member(_f "${json}" file)
    expect_eq("${label}: file" "${_f}" "${given}")
    json_member(_st "${json}" status)
    expect_eq("${label}: status" "${_st}" "${status}")
    set(_instance "${WORK}/${label}.json")
    file(WRITE "${_instance}" "${json}\n")
    execute_process(COMMAND "${MI_SCHEMA}" "${SCHEMA}" "${_instance}" RESULT_VARIABLE _rc ERROR_VARIABLE _problems)
    expect_eq("${label}: mi_schema status (${_problems})" "${_rc}" "0")
endfunction()

# the usage the starting tree prints (recorded from it), with the program's own path where the program prints it
file(READ "${USAGE}" usage_text)
string(LENGTH "${usage_text}" usage_length)
if(usage_length GREATER 40)
    set(usage_ok 1)
else()
    set(usage_ok 0)
endif()
expect_true("the usage reference is not empty" "${usage_ok}")
string(REPLACE "@SLOINFO@" "${SLOINFO}" usage_text "${usage_text}")

get_filename_component(shader_dir "${SHADER}" DIRECTORY)
set(empty_dir "${WORK}/empty")
file(REMOVE_RECURSE "${empty_dir}")
file(MAKE_DIRECTORY "${empty_dir}")

# --- a missing file ----------------------------------------------------------------------------------------------------------------
run(missing "${WORK}" --json no_such_shader_067.rslo)
expect_eq("missing: status of the program" "${missing_RC}" "1")
expect_eq("missing: stderr" "${missing_ERR}" "")
not_empty(missing_has_text "${missing_OUT}")
expect_true("missing: stdout is not empty" "${missing_has_text}")
check_object(missing "${missing_OUT}" "notFound" "no_such_shader_067.rslo")
json_member(missing_name "${missing_OUT}" name)
json_member(missing_parameters "${missing_OUT}" parameters)
expect_eq("missing: no name" "${missing_name}" "<absent>")
expect_eq("missing: no parameters" "${missing_parameters}" "<absent>")

# --- a .slo with no metadata, a .slo in a build with no JIT: the file holds the magic of LLVM bitcode and nothing else ---------------------
# (an LLVM bitcode file starts with "BC": the reader answers NoMetadata for it, or Unsupported when the library has no .slo reader)
file(WRITE "${WORK}/not_a_shader_067.slo" "BC-not-a-module")
run(slo "${WORK}" --json not_a_shader_067.slo)
expect_eq("slo: status of the program" "${slo_RC}" "1")
expect_eq("slo: stderr" "${slo_ERR}" "")
if(JIT)
    check_object(slo "${slo_OUT}" "noMetadata" "not_a_shader_067.slo")
else()
    check_object(slo "${slo_OUT}" "unsupported" "not_a_shader_067.slo")
endif()
json_member(slo_format "${slo_OUT}" format)
expect_eq("slo: format" "${slo_format}" "slo")

# --- two files, one of them bad: an array, in the order given, each with its own status; status 1 -----------------------------------------
run(mixed "${WORK}" --json "${SHADER}" no_such_shader_067.rslo)
expect_eq("mixed: status of the program" "${mixed_RC}" "1")
expect_eq("mixed: stderr" "${mixed_ERR}" "")
json_type(mixed_kind "${mixed_OUT}")
expect_eq("mixed: kind" "${mixed_kind}" "ARRAY")
string(JSON mixed_length ERROR_VARIABLE mixed_err LENGTH "${mixed_OUT}")
expect_eq("mixed: length" "${mixed_length}" "2")
json_item(mixed_0 "${mixed_OUT}" 0)
json_item(mixed_1 "${mixed_OUT}" 1)
check_object(mixed_first "${mixed_0}" "found" "${SHADER}")
check_object(mixed_second "${mixed_1}" "notFound" "no_such_shader_067.rslo")
json_member(mixed_name "${mixed_0}" name)
if(mixed_name STREQUAL "<absent>")
    set(mixed_named 0)
else()
    set(mixed_named 1)
endif()
expect_true("mixed: the first object has a name" "${mixed_named}")

run(reversed "${WORK}" --json no_such_shader_067.rslo "${SHADER}")
expect_eq("reversed: status of the program" "${reversed_RC}" "1")
json_item(reversed_0 "${reversed_OUT}" 0)
json_item(reversed_1 "${reversed_OUT}" 1)
check_object(reversed_first "${reversed_0}" "notFound" "no_such_shader_067.rslo")
check_object(reversed_second "${reversed_1}" "found" "${SHADER}")

# --- two good files: an array and status 0; one good file: an object and status 0; the option after the file names ---------------------
run(both "${WORK}" --json "${SHADER}" "${SHADER2}")
expect_eq("both: status of the program" "${both_RC}" "0")
expect_eq("both: stderr" "${both_ERR}" "")
json_type(both_kind "${both_OUT}")
expect_eq("both: kind" "${both_kind}" "ARRAY")
json_item(both_0 "${both_OUT}" 0)
json_item(both_1 "${both_OUT}" 1)
check_object(both_first "${both_0}" "found" "${SHADER}")
check_object(both_second "${both_1}" "found" "${SHADER2}")

run(one "${WORK}" --json "${SHADER}")
expect_eq("one: status of the program" "${one_RC}" "0")
expect_eq("one: stderr" "${one_ERR}" "")
check_object(one "${one_OUT}" "found" "${SHADER}")

run(after "${WORK}" "${SHADER}" --json)
expect_eq("after: status of the program" "${after_RC}" "0")
expect_eq("after: stderr" "${after_ERR}" "")
expect_eq("after: the same output as --json first" "${after_OUT}" "${one_OUT}")

# --- --rslo and --slo with --json: the format is forced, as in the text form --------------------------------------------------------------
# the same file, with the flag before --json, after it, and after the file name: the same object as without the flag
foreach(arrangement IN ITEMS "--json;--rslo;SHADER" "--rslo;--json;SHADER" "SHADER;--rslo;--json" "--json;SHADER;--rslo")
    string(REPLACE "SHADER" "${SHADER}" arrangement_args "${arrangement}")
    string(REPLACE ";" "_" arrangement_name "${arrangement}")
    string(REPLACE "SHADER" "file" arrangement_name "${arrangement_name}")
    run(forced_rslo "${WORK}" ${arrangement_args})
    expect_eq("rslo forced (${arrangement_name}): status" "${forced_rslo_RC}" "0")
    expect_eq("rslo forced (${arrangement_name}): stderr" "${forced_rslo_ERR}" "")
    expect_eq("rslo forced (${arrangement_name}): the object of --json alone" "${forced_rslo_OUT}" "${one_OUT}")
endforeach()
# --slo on an .rslo file reads it as bitcode (it is not): noMetadata. The reverse, --rslo on a .slo file, is the .rslo reader's `notFound`
# (GitHub #442, fixed by #454): stdout is that one object and nothing else, and the reader's own "syntax error" goes to stderr, which is not checked.
if(JIT)
    run(slo_on_rslo "${WORK}" --slo --json "${SHADER}")
    expect_eq("slo on an .rslo: status" "${slo_on_rslo_RC}" "1")
    expect_eq("slo on an .rslo: stderr" "${slo_on_rslo_ERR}" "")
    check_object(slo_on_rslo "${slo_on_rslo_OUT}" "noMetadata" "${SHADER}")
    json_member(slo_on_rslo_format "${slo_on_rslo_OUT}" format)
    expect_eq("slo on an .rslo: format" "${slo_on_rslo_format}" "slo")

    # --rslo on a real .slo: the .rslo reader does not know the file. stdout is the one notFound object (check_object parses it whole, so any
    # text before or after it fails), format rslo, status 1. stderr is not checked: the reader's own parse message is its own (maintainer, 2026-12-24)
    run(rslo_on_slo "${WORK}" --json --rslo "${SLOSHADER}")
    expect_eq("rslo on a .slo: status" "${rslo_on_slo_RC}" "1")
    check_object(rslo_on_slo "${rslo_on_slo_OUT}" "notFound" "${SLOSHADER}")
    json_member(rslo_on_slo_format "${rslo_on_slo_OUT}" format)
    expect_eq("rslo on a .slo: format" "${rslo_on_slo_format}" "rslo")

    # --slo on a real .slo: the same object as without the flag (found, format slo, hasJitEntry)
    run(slo_plain "${WORK}" --json "${SLOSHADER}")
    expect_eq("slo plain: status" "${slo_plain_RC}" "0")
    expect_eq("slo plain: stderr" "${slo_plain_ERR}" "")
    check_object(slo_plain "${slo_plain_OUT}" "found" "${SLOSHADER}")
    json_member(slo_plain_format "${slo_plain_OUT}" format)
    expect_eq("slo plain: format" "${slo_plain_format}" "slo")
    json_member(slo_plain_jit "${slo_plain_OUT}" hasJitEntry)
    expect_eq("slo plain: hasJitEntry" "${slo_plain_jit}" "ON")
    foreach(arrangement IN ITEMS "--json;--slo" "--slo;--json")
        run(forced_slo "${WORK}" ${arrangement} "${SLOSHADER}")
        expect_eq("slo forced (${arrangement}): status" "${forced_slo_RC}" "0")
        expect_eq("slo forced (${arrangement}): stderr" "${forced_slo_ERR}" "")
        expect_eq("slo forced (${arrangement}): the object of --json alone" "${forced_slo_OUT}" "${slo_plain_OUT}")
    endforeach()
else()
    # a tree with no JIT has no .slo reader: forcing the format says so
    run(forced_slo "${WORK}" --json --slo "${SHADER}")
    expect_eq("slo forced, no JIT: status" "${forced_slo_RC}" "1")
    expect_eq("slo forced, no JIT: stderr" "${forced_slo_ERR}" "")
    check_object(forced_slo "${forced_slo_OUT}" "unsupported" "${SHADER}")
endif()

# --- no file argument: [] on stdout, the usage on stderr, status 1, in an empty directory and in one with shaders -----------------------
foreach(where IN ITEMS empty shaders)
    if(where STREQUAL "empty")
        set(dir "${empty_dir}")
    else()
        set(dir "${shader_dir}")
    endif()
    run(none_${where} "${dir}" --json)
    string(STRIP "${none_${where}_OUT}" none_stdout)
    expect_eq("no file, ${where}: stdout" "${none_stdout}" "[]")
    expect_eq("no file, ${where}: status" "${none_${where}_RC}" "1")
    string(FIND "${none_${where}_ERR}" "Usage: " usage_at)
    expect_eq("no file, ${where}: stderr starts with the usage" "${usage_at}" "0")
    string(FIND "${none_${where}_ERR}" "<shader_file>" usage_names_file)
    if(usage_names_file EQUAL -1)
        set(names_ok 0)
    else()
        set(names_ok 1)
    endif()
    expect_true("no file, ${where}: the usage names the file argument" "${names_ok}")

    # without --json: the starting tree's usage, exactly, and its status
    run(plain_${where} "${dir}")
    expect_eq("plain, ${where}: stdout" "${plain_${where}_OUT}" "")
    expect_eq("plain, ${where}: stderr" "${plain_${where}_ERR}" "${usage_text}")
    expect_eq("plain, ${where}: status" "${plain_${where}_RC}" "1")
endforeach()

# without --json a missing file is what it was: the message on stderr, nothing on stdout, status 1
run(plain_missing "${WORK}" no_such_shader_067.rslo)
expect_eq("plain missing: stdout" "${plain_missing_OUT}" "")
expect_eq("plain missing: stderr" "${plain_missing_ERR}" "Failed to find shader \"no_such_shader_067.rslo\"\n")
expect_eq("plain missing: status" "${plain_missing_RC}" "1")

get_property(checks GLOBAL PROPERTY JF_CHECKS)
get_property(failures GLOBAL PROPERTY JF_FAILURES)
message(STATUS "JsonFailures: ${checks} checks, ${failures} failed")
if(checks LESS 40)
    message(FATAL_ERROR "JsonFailures: only ${checks} checks ran")
endif()
if(failures GREATER 0)
    message(FATAL_ERROR "JsonFailures: ${failures} of ${checks} checks failed")
endif()
