# HiderHost_SlotWriters (spec 064, R11): only the hider host's own files name its two slots, and only hiderHost.cpp defines the two test-seam functions.
#
#   cmake -DSRC_DIR=<src> -DTESTS_DIR=<tests> -P check_hider_host_slot_writers.cmake
#
# 1. No file under SRC_DIR or TESTS_DIR, whatever its extension, names the identifier `hiderHostSlot` or `hiderFilmSlot` (the slots of
#    src/ri/hiders/hiderHost.h: the host and the film) other than SRC_DIR/ri/hiders/hiderHost.h, SRC_DIR/ri/hiders/hiderHost.cpp,
#    SRC_DIR/ri/render/rendererHost.cpp and anything under TESTS_DIR/architecture/ (this script, its driver and the fixture).
# 2. No file other than SRC_DIR/ri/hiders/hiderHost.cpp and the files under TESTS_DIR/architecture/ defines `installHiderHostForTest` or
#    `uninstallHiderHostForTest` (a line that begins `void <name>(` and ends in `{`): a second definition would be a second writer.
# A missing SRC_DIR or TESTS_DIR, and a tree with no file, are errors, never a pass. Every offence is printed as `VIOLATION <file>:<line>: <what>`.
# The lines of a file, one list element each, none dropped (a list drops an empty element, which would move every later line number): each line
# gets a leading `|`, and the characters a list treats as its own (`;`, `[`, `]`, and a `\` that would escape the separator) are replaced, as the text is only matched, never compiled.
function(or_read_lines file out)
    file(READ "${file}" _t)
    string(REPLACE "\\" "<BS>" _t "${_t}")
    string(REPLACE ";" "<SEMI>" _t "${_t}")
    string(REPLACE "[" "<LB>" _t "${_t}")
    string(REPLACE "]" "<RB>" _t "${_t}")
    string(REPLACE "\n" ";|" _t "${_t}")
    set(${out} "|${_t}" PARENT_SCOPE)
endfunction()

if(NOT SRC_DIR OR NOT IS_DIRECTORY "${SRC_DIR}" OR NOT TESTS_DIR OR NOT IS_DIRECTORY "${TESTS_DIR}")
    message(FATAL_ERROR "HiderHost_SlotWriters: SRC_DIR and TESTS_DIR must both be directories: '${SRC_DIR}', '${TESTS_DIR}'")
endif()

file(GLOB_RECURSE _all_files "${SRC_DIR}/*" "${TESTS_DIR}/*")
list(SORT _all_files)
set(_scanned 0)
set(_offences "")
foreach(_f IN LISTS _all_files)
    if(IS_DIRECTORY "${_f}" OR _f MATCHES "^${TESTS_DIR}/architecture/")
        continue()
    endif()
    math(EXPR _scanned "${_scanned} + 1")
    set(_may_name FALSE)
    if(_f STREQUAL "${SRC_DIR}/ri/hiders/hiderHost.h" OR _f STREQUAL "${SRC_DIR}/ri/hiders/hiderHost.cpp"
       OR _f STREQUAL "${SRC_DIR}/ri/render/rendererHost.cpp")
        set(_may_name TRUE)
    endif()
    set(_may_define FALSE)
    if(_f STREQUAL "${SRC_DIR}/ri/hiders/hiderHost.cpp")
        set(_may_define TRUE)
    endif()
    file(READ "${_f}" _text)
    string(FIND "${_text}" "Slot" _pos1)
    string(FIND "${_text}" "HostForTest" _pos2)
    if(_pos1 EQUAL -1 AND _pos2 EQUAL -1)
        continue()
    endif()
    or_read_lines("${_f}" _lines)
    set(_n 0)
    foreach(_line IN LISTS _lines)
        math(EXPR _n "${_n} + 1")
        if(NOT _may_name AND _line MATCHES "(^|[^A-Za-z0-9_])(hiderHostSlot|hiderFilmSlot)($|[^A-Za-z0-9_])")
            list(APPEND _offences "${_f}:${_n}: ${CMAKE_MATCH_2} (only the hider host's own files name a slot)")
        endif()
        if(NOT _may_define AND _line MATCHES "^[|]void[ \t]+(un)?installHiderHostForTest[ \t]*\\(.*\\)[ \t]*{")
            list(APPEND _offences "${_f}:${_n}: a definition of a test-seam function (only hiderHost.cpp defines them)")
        endif()
    endforeach()
endforeach()
if(_scanned EQUAL 0)
    message(FATAL_ERROR "HiderHost_SlotWriters: no file under ${SRC_DIR} and ${TESTS_DIR}")
endif()

if(_offences)
    list(LENGTH _offences _count)
    foreach(_o IN LISTS _offences)
        message(STATUS "VIOLATION ${_o}")
    endforeach()
    message(FATAL_ERROR "HiderHost_SlotWriters: ${_count} offence(s) in ${_scanned} file(s)")
endif()
message(STATUS "HiderHost_SlotWriters: ${_scanned} file(s) under ${SRC_DIR} and ${TESTS_DIR}: no offence")
