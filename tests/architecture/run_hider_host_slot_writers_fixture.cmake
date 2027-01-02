# HiderHost_SlotWriters_Fixture (spec 064, R11): the scan must fail on the fixture, and for the right reasons.
#
#   cmake -DSCAN=<check_hider_host_slot_writers.cmake> -DFIXTURE=<fixtures/hider_host_slots> -P run_hider_host_slot_writers_fixture.cmake
#
# The fixture seeds three violations: a write of the host slot and a write of the film slot in files outside the three that may name them, and a
# second definition of `installHiderHostForTest` in a test; and holds the three allowed files (hiderHost.h, hiderHost.cpp and rendererHost.cpp, which
# name the slots and, in hiderHost.cpp, define the seam) and a test that only calls the seam, none of which may be reported. The driver passes only if
# the scan exits with an error, prints a VIOLATION line for each seeded file, prints none for an allowed or clean file, and counts exactly three
# offences in the seven files.
execute_process(
    COMMAND ${CMAKE_COMMAND} -DSRC_DIR=${FIXTURE}/src -DTESTS_DIR=${FIXTURE}/tests -P ${SCAN}
    RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
set(_all "${_out}${_err}")
message("${_all}")
if(_rc EQUAL 0)
    message(FATAL_ERROR "HiderHost_SlotWriters_Fixture: the scan passed on the fixture")
endif()
foreach(_seeded src/ri/render/rogue_host.cpp:3 src/ri/render/rogue_film.cpp:3 tests/second_seam.cpp:2)
    if(NOT _all MATCHES "VIOLATION [^\n]*${_seeded}: ")
        message(FATAL_ERROR "HiderHost_SlotWriters_Fixture: no VIOLATION line for ${_seeded}")
    endif()
endforeach()
foreach(_clean hiderHost.h hiderHost.cpp rendererHost.cpp clean_test.cpp)
    if(_all MATCHES "VIOLATION [^\n:]*${_clean}:")
        message(FATAL_ERROR "HiderHost_SlotWriters_Fixture: a VIOLATION line names ${_clean}, which must not be reported")
    endif()
endforeach()
if(NOT _all MATCHES "3 offence\\(s\\) in 7 file\\(s\\)")
    message(FATAL_ERROR "HiderHost_SlotWriters_Fixture: the scan did not count exactly three offences in the seven files")
endif()
message(STATUS "HiderHost_SlotWriters_Fixture: the scan failed on the three seeded violations and on nothing else")
