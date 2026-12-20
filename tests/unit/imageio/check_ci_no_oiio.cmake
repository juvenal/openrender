# ImageIO_CiHasNoOiio (spec 048, T035, P-Q11, FR-003): no CI job enables OIIO, so every CI build is one without it.
# It reads the workflows, the actions and the scripts they run. A cmake -P script, no git.
#
#   cmake -DROOT=<source tree> -P check_ci_no_oiio.cmake
cmake_minimum_required(VERSION 3.19) # IN_LIST (CMP0057): a script run with -P has no policies unless it asks

file(GLOB_RECURSE files "${ROOT}/.github/workflows/*.yml" "${ROOT}/.github/actions/*.yml" "${ROOT}/scripts/ci/*.sh")

# The files that configure the builds: if one is missing, this check is reading the wrong things.
foreach(required .github/workflows/test-suite.yml .github/workflows/package.yml scripts/ci/configure-build.sh scripts/ci/package.sh)
    if(NOT "${ROOT}/${required}" IN_LIST files)
        message(FATAL_ERROR "ImageIO_CiHasNoOiio: ${required} not found under '${ROOT}'")
    endif()
endforeach()

set(failures 0)
foreach(file IN LISTS files)
    file(READ "${file}" text)
    string(TOLOWER "${text}" lower)
    foreach(needle "openrender_enable_oiio" "openimageio")
        string(FIND "${lower}" "${needle}" pos)
        if(NOT pos EQUAL -1)
            message(STATUS "FAIL: ${file} mentions '${needle}'")
            math(EXPR failures "${failures}+1")
        endif()
    endforeach()
endforeach()

list(LENGTH files n)
if(failures GREATER 0)
    message(FATAL_ERROR "ImageIO_CiHasNoOiio: ${failures} check(s) failed")
endif()
message(STATUS "ok:   none of the ${n} CI files enables OIIO")
