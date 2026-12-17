# Spec 042, Phase 6 (T114): the matrix driver's own failure capability. run_cell.cmake must fail a row that is neither its image property nor its stated diagnostics, and a row that
# expects `image:lit` of a black render; a driver that passes everything would make the whole matrix vacuous. This script writes a scratch table, runs the driver on one of its
# rows and requires that the driver exits non-zero AND prints the reason the fixture is about (so a crash, a typo or a missing file does not count as the driver working).
# It is a check of the fixtures, not a disabled test: the ctest entry itself passes only when the driver failed the right way.
#
#   cmake -DWHICH=<black|neither|absent> -DDRIVER=<run_cell.cmake> -DORENDER=<orender> -DIMG=<test_matrix_image> -DSCENEDIR=<tests/direct> -P test_driver_fixture.cmake
#
#   black    reyes direct Bxdf, matrix/fixture-black.rib (a Bxdf plane and no light, so only the default ambient light, which direct skips and says so: the row states that notice), expects image:lit: the render is black
#   neither  reyes classic Bxdf, matrix/bxdf.rib, expects image:equal-classic and states no diagnostic: classic + Bxdf prints IR-026's warning, which the row does not state
#   absent   reyes classic Bxdf, matrix/bxdf.rib, states the IR-026 warning and a second warning that never prints: the stated diagnostic is absent
foreach(_v WHICH DRIVER ORENDER IMG SCENEDIR)
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "test_driver_fixture.cmake: ${_v} is not set")
    endif()
endforeach()

set(_header "# hider integrator material extension scene expect\n")
if(WHICH STREQUAL "black")
    set(_row "reyes direct Bxdf - matrix/fixture-black.rib image:lit notice:\"skips ambient lights\" exit:0")
    set(_name DirectMatrix_reyes_direct_Bxdf)
    set(_reason "FAIL: the image is black")
elseif(WHICH STREQUAL "neither")
    set(_row "reyes classic Bxdf - matrix/bxdf.rib image:equal-classic exit:0")
    set(_name DirectMatrix_reyes_classic_Bxdf)
    set(_reason "neither an image property nor a stated diagnostic")
elseif(WHICH STREQUAL "absent")
    set(_row "reyes classic Bxdf - matrix/bxdf.rib image:substitute warn:\"Bxdf .diffuse. is bound and no closure consumer is installed\" warn:\"this warning is never printed\" exit:0")
    set(_name DirectMatrix_reyes_classic_Bxdf)
    set(_reason "matched 0 line")
else()
    message(FATAL_ERROR "test_driver_fixture.cmake: WHICH must be black, neither or absent")
endif()
file(WRITE "fixture-cells.txt" "${_header}${_row}\n")

execute_process(COMMAND "${CMAKE_COMMAND}" -DTABLE=fixture-cells.txt -DROW=${_name} -DORENDER=${ORENDER} -DIMG=${IMG} -DSCENEDIR=${SCENEDIR} -P "${DRIVER}"
                RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
set(_all "${_out}${_err}")
message("${_all}")
if(_rc EQUAL 0)
    message(FATAL_ERROR "the driver PASSED the fixture row '${_row}': it has no failure capability")
endif()
string(FIND "${_all}" "${_reason}" _at)
if(_at EQUAL -1)
    message(FATAL_ERROR "the driver failed the fixture row but not for the expected reason '${_reason}'")
endif()
message("the driver failed the ${WHICH} fixture as it must: exit ${_rc}, reason '${_reason}'")
