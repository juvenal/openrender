# HiderHost_MovedNames_Fixture (spec 064, FR-002): the scan must fail on the fixture, and for the right reasons.
#
#   cmake -DSCAN=<check_hider_host_moved_names.cmake> -DFIXTURE=<fixtures/hider_host_moved> -DNAMES_FILE=<list>
#         -P run_hider_host_moved_fixture.cmake
#
# The fixture seeds one `CRenderer::<name>` per name of the list (23: in a source, in a header and in a trimmed copy of the generated header,
# the last in comment lines) and the two forms of an include of renderer.h, 25 offences in all, and holds one file of lines that must not be
# reported (a bare word in prose, `CRenderer::worldToNDC`, two other identifiers that begin with a moved name, `CRendererContext::commit`, another
# include). The driver passes only if the scan exits with an error, prints a VIOLATION line for every one of the 23 names and for both
# includes, prints none for the unseeded file, and counts exactly 25 offences in the five files. A scan that stops at its first offence, that
# misses a name or an include form, or that reports a prefix, fails this test.
execute_process(
    COMMAND ${CMAKE_COMMAND} -DHIDERS_DIR=${FIXTURE}/src/ri/hiders -DNAMES_FILE=${NAMES_FILE} -P ${SCAN}
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
set(_all "${_out}${_err}")
message("${_all}")
if(_rc EQUAL 0)
    message(FATAL_ERROR "HiderHost_MovedNames_Fixture: the scan passed on the fixture")
endif()
file(STRINGS "${NAMES_FILE}" _name_lines)
set(_count 0)
foreach(_l IN LISTS _name_lines)
    string(STRIP "${_l}" _l)
    if(_l STREQUAL "" OR _l MATCHES "^#")
        continue()
    endif()
    math(EXPR _count "${_count} + 1")
    if(NOT _all MATCHES "VIOLATION [^\n]*: CRenderer::${_l}\n")
        message(FATAL_ERROR "HiderHost_MovedNames_Fixture: no VIOLATION line for CRenderer::${_l}")
    endif()
endforeach()
if(NOT _count EQUAL 23)
    message(FATAL_ERROR "HiderHost_MovedNames_Fixture: the list holds ${_count} names, not 23")
endif()
if(NOT _all MATCHES "VIOLATION [^\n]*seeded_includes\\.cpp:2: include of renderer\\.h")
    message(FATAL_ERROR "HiderHost_MovedNames_Fixture: no VIOLATION line for the include \"renderer.h\"")
endif()
if(NOT _all MATCHES "VIOLATION [^\n]*seeded_includes\\.cpp:3: include of renderer\\.h")
    message(FATAL_ERROR "HiderHost_MovedNames_Fixture: no VIOLATION line for the include \"ri/render/renderer.h\"")
endif()
if(_all MATCHES "VIOLATION [^\n]*unseeded\\.cpp")
    message(FATAL_ERROR "HiderHost_MovedNames_Fixture: a VIOLATION line names unseeded.cpp, which must not be reported")
endif()
if(NOT _all MATCHES "25 offence\\(s\\) in 5 file\\(s\\)")
    message(FATAL_ERROR "HiderHost_MovedNames_Fixture: the scan did not count exactly 25 offences in the five files")
endif()
message(STATUS "HiderHost_MovedNames_Fixture: the scan failed on the 23 names and the two includes, and on nothing else")
