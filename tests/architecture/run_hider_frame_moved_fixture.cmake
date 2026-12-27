# HiderFrame_MovedNames_Fixture (spec 063, FR-014 (d)): the scan must fail on the fixture, and for the right reasons.
#
#   cmake -DSCAN=<check_hider_frame_moved_names.cmake> -DFIXTURE=<fixtures/hider_frame_moved> -DNAMES_FILE=<list>
#         -P run_hider_frame_moved_fixture.cmake
#
# The fixture seeds four violations: a restored `CRenderer::` read in a source, one in a header, one in a trimmed copy of
# the generated header, and a write of `hiderFrameSlot` in a file outside src/ri/hiders/hiderFrameValue.*; and two
# lines that must not be reported (`CRenderer::worldToNDC`, a member that stays whose name begins with the moved name
# `world`, and the slot named in the fixture's own hiderFrameValue.h). The driver passes only if the scan exits with an
# error, prints a VIOLATION line for each of the four seeded files, prints none for the unseeded file or for the allowed
# hiderFrameValue.h, and counts exactly four offences. A scan that stops at its first offence, or that misses one of the
# four kinds, or that reports the prefix line, fails this test.
execute_process(
    COMMAND ${CMAKE_COMMAND}
        -DHIDERS_DIR=${FIXTURE}/src/ri/hiders -DNAMES_FILE=${NAMES_FILE}
        -DSRC_DIR=${FIXTURE}/src -DTESTS_DIR=${FIXTURE}/tests
        -P ${SCAN}
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
set(_all "${_out}${_err}")
message("${_all}")
if(_rc EQUAL 0)
    message(FATAL_ERROR "HiderFrame_MovedNames_Fixture: the scan passed on the fixture")
endif()
foreach(_seeded src/ri/hiders/seeded_source.cpp:5 src/ri/hiders/seeded_header.h:5 src/ri/hiders/stochasticPrimitives.h:7 src/ri/render/rogue.cpp:3)
    if(NOT _all MATCHES "VIOLATION [^\n]*${_seeded}: ")
        message(FATAL_ERROR "HiderFrame_MovedNames_Fixture: no VIOLATION line for ${_seeded}")
    endif()
endforeach()
foreach(_clean unseeded.cpp hiderFrameValue.h clean_test.cpp)
    if(_all MATCHES "VIOLATION [^\n]*${_clean}")
        message(FATAL_ERROR "HiderFrame_MovedNames_Fixture: a VIOLATION line names ${_clean}, which must not be reported")
    endif()
endforeach()
if(NOT _all MATCHES "4 offence\\(s\\) in 5 file\\(s\\)")
    message(FATAL_ERROR "HiderFrame_MovedNames_Fixture: the scan did not count exactly four offences in the five files of src/ri/hiders")
endif()
message(STATUS "HiderFrame_MovedNames_Fixture: the scan failed on the four seeded violations and on nothing else")
