# HiderFrame_MovedNames (spec 063, FR-014 (d), R9): the hiders read the frame's options through hiderFrameValue() and
# frameParams(), never through CRenderer::, and nothing but the renderer core's three install functions writes the slot.
#
#   cmake -DHIDERS_DIR=<src/ri/hiders> -DNAMES_FILE=<hider_frame_moved_names.txt>
#         [-DSRC_DIR=<src> -DTESTS_DIR=<tests>] -P check_hider_frame_moved_names.cmake
#
# 1. No file under HIDERS_DIR, comments included, names `CRenderer::<name>` for any of the 45 names of NAMES_FILE. The
#    match is a whole identifier: the name is read to the end of its identifier, so `CRenderer::worldToNDC` (a member
#    that stays, whose name begins with the moved name `world`) and `CRenderer::clipMaxFoo` are not hits, and
#    `CRendererContext::clipMax` is not one either (`CRenderer` must itself be a whole identifier).
# 2. With SRC_DIR and TESTS_DIR given: no file under either of them names the identifier `hiderFrameSlot`, other than
#    SRC_DIR/ri/hiders/hiderFrameValue.h and .cpp and anything under TESTS_DIR/architecture/ (this script, the list and
#    the fixture). Every file is read, whatever its extension.
# An empty HIDERS_DIR, a missing or empty name list and a given-but-missing SRC_DIR or TESTS_DIR are errors, never a pass.
# Every offence is printed as `VIOLATION <file>:<line>: <what>`.
if(NOT HIDERS_DIR OR NOT IS_DIRECTORY "${HIDERS_DIR}")
    message(FATAL_ERROR "HiderFrame_MovedNames: HIDERS_DIR is not a directory: '${HIDERS_DIR}'")
endif()
if(NOT NAMES_FILE OR NOT EXISTS "${NAMES_FILE}")
    message(FATAL_ERROR "HiderFrame_MovedNames: NAMES_FILE does not exist: '${NAMES_FILE}'")
endif()
if((SRC_DIR OR TESTS_DIR) AND NOT (IS_DIRECTORY "${SRC_DIR}" AND IS_DIRECTORY "${TESTS_DIR}"))
    message(FATAL_ERROR "HiderFrame_MovedNames: SRC_DIR and TESTS_DIR must both be directories: '${SRC_DIR}', '${TESTS_DIR}'")
endif()

file(STRINGS "${NAMES_FILE}" _name_lines)
set(_names "")
foreach(_l IN LISTS _name_lines)
    string(STRIP "${_l}" _l)
    if(_l STREQUAL "" OR _l MATCHES "^#")
        continue()
    endif()
    list(APPEND _names "${_l}")
endforeach()
list(LENGTH _names _num_names)
if(_num_names EQUAL 0)
    message(FATAL_ERROR "HiderFrame_MovedNames: no name in ${NAMES_FILE}")
endif()

file(GLOB_RECURSE _hider_files "${HIDERS_DIR}/*")
list(SORT _hider_files)
set(_scanned 0)
set(_offences "")
foreach(_f IN LISTS _hider_files)
    if(IS_DIRECTORY "${_f}")
        continue()
    endif()
    math(EXPR _scanned "${_scanned} + 1")
    file(STRINGS "${_f}" _lines)
    set(_n 0)
    foreach(_line IN LISTS _lines)
        math(EXPR _n "${_n} + 1")
        string(REGEX MATCHALL "(^|[^A-Za-z0-9_])CRenderer::[A-Za-z_][A-Za-z0-9_]*" _hits "${_line}")
        foreach(_h IN LISTS _hits)
            string(REGEX REPLACE "^.*CRenderer::" "" _member "${_h}")
            list(FIND _names "${_member}" _i)
            if(NOT _i EQUAL -1)
                list(APPEND _offences "${_f}:${_n}: CRenderer::${_member}")
            endif()
        endforeach()
    endforeach()
endforeach()
if(_scanned EQUAL 0)
    message(FATAL_ERROR "HiderFrame_MovedNames: no file under ${HIDERS_DIR}")
endif()

set(_slot_scanned 0)
if(SRC_DIR)
    file(GLOB_RECURSE _all_files "${SRC_DIR}/*" "${TESTS_DIR}/*")
    list(SORT _all_files)
    foreach(_f IN LISTS _all_files)
        if(IS_DIRECTORY "${_f}")
            continue()
        endif()
        if(_f STREQUAL "${SRC_DIR}/ri/hiders/hiderFrameValue.h" OR _f STREQUAL "${SRC_DIR}/ri/hiders/hiderFrameValue.cpp"
           OR _f MATCHES "^${TESTS_DIR}/architecture/")
            continue()
        endif()
        math(EXPR _slot_scanned "${_slot_scanned} + 1")
        file(READ "${_f}" _text)
        string(FIND "${_text}" "hiderFrameSlot" _pos)
        if(_pos EQUAL -1)
            continue()
        endif()
        file(STRINGS "${_f}" _lines)
        set(_n 0)
        foreach(_line IN LISTS _lines)
            math(EXPR _n "${_n} + 1")
            if(_line MATCHES "(^|[^A-Za-z0-9_])hiderFrameSlot($|[^A-Za-z0-9_])")
                list(APPEND _offences "${_f}:${_n}: hiderFrameSlot (only the three install functions of hiderFrameValue.cpp write it)")
            endif()
        endforeach()
    endforeach()
endif()

if(_offences)
    list(LENGTH _offences _count)
    foreach(_o IN LISTS _offences)
        message(STATUS "VIOLATION ${_o}")
    endforeach()
    message(FATAL_ERROR "HiderFrame_MovedNames: ${_count} offence(s) in ${_scanned} file(s) under ${HIDERS_DIR}")
endif()
message(STATUS "HiderFrame_MovedNames: ${_num_names} names, ${_scanned} file(s) under ${HIDERS_DIR}, ${_slot_scanned} other file(s) read for hiderFrameSlot: no offence")
