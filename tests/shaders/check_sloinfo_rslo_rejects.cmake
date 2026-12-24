# GitHub #442: `sloinfo --rslo` on a file that is not a readable .rslo reports a failure and prints nothing on stdout.
#
# Usage: cmake -DSLOINFO=<sloinfo> -DOSHADER=<oshader> -DSHADERS_DIR=<shaders> -DREFERENCES_DIR=<references> -DWORKDIR=<scratch>
#        -P check_sloinfo_rslo_rejects.cmake
#
# The inspection reader (src/libshader/runtime/rslo.{l,y}) used to print its parse error, a character no lexer rule matched
# and the ".sdr fallback" notice on stdout, ignore the parse result and report the file as a shader named after it. A tool that
# reads sloinfo's stdout (spec 067's --json) got corrupt output and exit status 0. Required now:
#
#   case        input                                          exit     stdout          stderr
#   text        a text file                                    nonzero  empty           not empty
#   bitcode     a .slo made by `oshader --jit` (skipped when   nonzero  empty           not empty
#               the build has no JIT)
#   version     a .rslo of a format version it cannot read     nonzero  empty           not empty
#   valid       a shipped .rslo reference                      0        names the shader  empty
#   fallback    the same file reached through its .sdr name    0        as `valid`       notice about .sdr
#
# A "valid" or "fallback" case that changes its stdout fails: well-formed input is unchanged.

cmake_policy(VERSION 3.19)

foreach(var SLOINFO OSHADER SHADERS_DIR REFERENCES_DIR WORKDIR)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "check_sloinfo_rslo_rejects: -D${var}=... is required")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORKDIR}")
file(MAKE_DIRECTORY "${WORKDIR}")

set(failures "")

function(run_case name path)
    execute_process(COMMAND "${SLOINFO}" --rslo "${path}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    set(${name}_rc "${rc}" PARENT_SCOPE)
    set(${name}_out "${out}" PARENT_SCOPE)
    set(${name}_err "${err}" PARENT_SCOPE)
endfunction()

function(expect_rejected name)
    if(${name}_rc EQUAL 0)
        string(APPEND failures "  ${name}: exit status 0, expected a failure\n")
    endif()
    if(NOT "${${name}_out}" STREQUAL "")
        string(APPEND failures "  ${name}: stdout is not empty: [${${name}_out}]\n")
    endif()
    if("${${name}_err}" STREQUAL "")
        string(APPEND failures "  ${name}: stderr is empty, the failure is not reported\n")
    endif()
    set(failures "${failures}" PARENT_SCOPE)
endfunction()

# text
file(WRITE "${WORKDIR}/notashader.txt" "{ this is not a shader }\n")
run_case(text "${WORKDIR}/notashader.txt")
expect_rejected(text)

# bitcode
execute_process(COMMAND "${OSHADER}" --jit "-I${SHADERS_DIR}/includes" "${SHADERS_DIR}/matte.sl" -o "${WORKDIR}/matte.slo"
                RESULT_VARIABLE jit_rc OUTPUT_QUIET ERROR_QUIET)
if(jit_rc EQUAL 0 AND EXISTS "${WORKDIR}/matte.slo")
    run_case(bitcode "${WORKDIR}/matte.slo")
    expect_rejected(bitcode)
else()
    message(STATUS "bitcode case skipped: this build cannot JIT-compile a .slo")
endif()

# version
file(READ "${REFERENCES_DIR}/somewood.rslo" somewood)
string(REPLACE "#!version 2.0.0" "#!version 99.0.0" newer "${somewood}")
if(newer STREQUAL somewood)
    string(APPEND failures "  version: the fixture's version line changed, update this test\n")
endif()
file(WRITE "${WORKDIR}/newer.rslo" "${newer}")
run_case(version "${WORKDIR}/newer.rslo")
expect_rejected(version)

# valid
file(COPY "${REFERENCES_DIR}/somewood.rslo" DESTINATION "${WORKDIR}")
run_case(valid "${WORKDIR}/somewood.rslo")
if(NOT valid_rc EQUAL 0)
    string(APPEND failures "  valid: exit status ${valid_rc}\n")
endif()
if(NOT valid_out MATCHES "^surface \"somewood\"\n")
    string(APPEND failures "  valid: stdout does not start with the shader's name: [${valid_out}]\n")
endif()
if(NOT "${valid_err}" STREQUAL "")
    string(APPEND failures "  valid: stderr is not empty: [${valid_err}]\n")
endif()

# fallback: only a .sdr exists under the name asked for
file(COPY "${REFERENCES_DIR}/somewood.rslo" DESTINATION "${WORKDIR}/sdr")
file(RENAME "${WORKDIR}/sdr/somewood.rslo" "${WORKDIR}/sdr/legacy.sdr")
run_case(fallback "${WORKDIR}/sdr/legacy")
if(NOT fallback_rc EQUAL 0)
    string(APPEND failures "  fallback: exit status ${fallback_rc}\n")
endif()
if(NOT "${fallback_out}" STREQUAL "${valid_out}")
    string(APPEND failures "  fallback: stdout differs from the .rslo's: [${fallback_out}]\n")
endif()
if(NOT fallback_err MATCHES "\\.sdr")
    string(APPEND failures "  fallback: the .sdr notice is not on stderr: [${fallback_err}]\n")
endif()

if(failures)
    message(FATAL_ERROR "sloinfo --rslo does not reject a non-.rslo cleanly (GitHub #442):\n${failures}")
endif()
message(STATUS "sloinfo --rslo rejects non-.rslo input on stderr with a nonzero status, stdout stays clean")
