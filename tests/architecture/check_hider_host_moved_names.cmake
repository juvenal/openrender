# HiderHost_MovedNames (spec 064, FR-002, R13): the hiders reach the renderer core through the hider host and the film, never through
# CRenderer:: for one of the 23 moved members, and they include no renderer.h.
#
#   cmake -DHIDERS_DIR=<src/ri/hiders> -DNAMES_FILE=<hider_host_moved_names.txt> -P check_hider_host_moved_names.cmake
#
# 1. No file under HIDERS_DIR, comments included, names `CRenderer::<name>` for any of the 23 names of NAMES_FILE. The match is a whole
#    identifier, as spec 063's scan (check_hider_frame_moved_names.cmake) matches it: a bare word such as `commit` or `netClient` in prose, or
#    `CRenderer::worldToNDC`, is not a hit, and neither is `CRendererContext::commit` (`CRenderer` must itself be a whole identifier).
# 2. No file under HIDERS_DIR has a line `#include "renderer.h"` or `#include "ri/render/renderer.h"` (comments included: a commented
#    include is a line that names it, as archcheck's include edge would see the live one).
# An empty HIDERS_DIR and a missing or empty name list are errors, never a pass. Every offence is printed as `VIOLATION <file>:<line>: <what>`.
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

if(NOT HIDERS_DIR OR NOT IS_DIRECTORY "${HIDERS_DIR}")
    message(FATAL_ERROR "HiderHost_MovedNames: HIDERS_DIR is not a directory: '${HIDERS_DIR}'")
endif()
if(NOT NAMES_FILE OR NOT EXISTS "${NAMES_FILE}")
    message(FATAL_ERROR "HiderHost_MovedNames: NAMES_FILE does not exist: '${NAMES_FILE}'")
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
    message(FATAL_ERROR "HiderHost_MovedNames: no name in ${NAMES_FILE}")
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
    or_read_lines("${_f}" _lines)
    set(_n 0)
    foreach(_line IN LISTS _lines)
        math(EXPR _n "${_n} + 1")
        string(REGEX MATCHALL "(^|[^A-Za-z0-9_])CRenderer::[A-Za-z_][A-Za-z0-9_]*" _hits "${_line}")
        if(_line MATCHES "#[ \t]*include[ \t]*[\"<](ri/render/)?renderer\\.h[\">]")
            list(APPEND _offences "${_f}:${_n}: include of renderer.h")
        endif()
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
    message(FATAL_ERROR "HiderHost_MovedNames: no file under ${HIDERS_DIR}")
endif()

if(_offences)
    list(LENGTH _offences _count)
    foreach(_o IN LISTS _offences)
        message(STATUS "VIOLATION ${_o}")
    endforeach()
    message(FATAL_ERROR "HiderHost_MovedNames: ${_count} offence(s) in ${_scanned} file(s) under ${HIDERS_DIR}")
endif()
message(STATUS "HiderHost_MovedNames: ${_num_names} names, ${_scanned} file(s) under ${HIDERS_DIR}: no offence")
