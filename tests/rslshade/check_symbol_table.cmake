# Shade_SymbolTable (spec 052, FR-034, research R18 item 1, tasks.md T068; model: tests/rslcompile/check_symbol_table.cmake): what the shared
# library libRSLShade exports, over `nm`.
#
#   cmake -DNM=<nm> -DSHARED=<libRSLShade shared> [-DMUTATE=export-extra|empty|leak-state] -P check_symbol_table.cmake
#
# 1. every symbol the shared library exports (defined, external) matches ^_?orRsls, and the list is not empty;
# 2. none of them contains CAttributes, CXform, CTextureSystem, CDeclarations or rslo, in any mangling (the private State and Texturing
#    copies and the engine's parser stay inside the image, spec 052 R4, R5 and R18).
# Weak and vague-linkage definitions count as exports like any other: a symbol that leaves the image leaves it, whatever its linkage.
#
# An unreadable library, a failing nm and an empty nm output are errors, never a pass (gotcha 43).
#
# -DMUTATE runs the same checks on a scratch copy of what nm read (the library is untouched) and must FAIL:
#   export-extra  adds the symbol "rslcparse" to the exports (check 1);
#   empty         empties the export list (the non-empty rule);
#   leak-state    adds the mangled name of CAttributes::CAttributes() (check 2: "_ZN11CAttributesC1Ev", "__ZN11CAttributesC1Ev" on macOS) to the
#                 exports. It also fails check 1; the message of check 2 must be there too.
cmake_minimum_required(VERSION 3.19) # the project floor: CMP0054 (quoted arguments are not dereferenced) NEW on every platform
foreach(_v NM SHARED)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "Shade_SymbolTable: ${_v} is not set")
    endif()
endforeach()
if(NOT EXISTS "${SHARED}")
    message(FATAL_ERROR "Shade_SymbolTable: ${SHARED} does not exist: build the tree first")
endif()

if(APPLE)
    execute_process(COMMAND "${NM}" -gUm "${SHARED}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
else()
    execute_process(COMMAND "${NM}" -D --defined-only "${SHARED}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
endif()
if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "Shade_SymbolTable: nm failed on ${SHARED}: ${_err}")
endif()
string(REPLACE "\n" ";" _lines "${_out}")
set(_exports "")
foreach(_l IN LISTS _lines)
    if(APPLE)
        # 0000000000004a10 (__TEXT,__text) external _name   |  ... weak external _name   (a "private external" symbol does not leave the image)
        if(_l MATCHES "^[0-9a-f]+ \\([^)]*\\) (weak )?external (.+)$")
            list(APPEND _exports "${CMAKE_MATCH_2}")
        endif()
    else()
        # 0000000000004a10 T name[@@VERSION]
        if(_l MATCHES "^[0-9a-f]+ ([A-Za-z]) ([^ ]+)$")
            string(REGEX REPLACE "@.*$" "" _sym "${CMAKE_MATCH_2}")
            list(APPEND _exports "${_sym}")
        endif()
    endif()
endforeach()
list(REMOVE_DUPLICATES _exports)
list(LENGTH _exports _n_read)
if(_n_read EQUAL 0 AND NOT MUTATE STREQUAL "empty")
    message(FATAL_ERROR "Shade_SymbolTable: nm read no exported symbol from ${SHARED}")
endif()

if(MUTATE STREQUAL "export-extra")
    list(APPEND _exports rslcparse)
elseif(MUTATE STREQUAL "empty")
    set(_exports "")
elseif(MUTATE STREQUAL "leak-state")
    if(APPLE)
        list(APPEND _exports __ZN11CAttributesC1Ev)
    else()
        list(APPEND _exports _ZN11CAttributesC1Ev)
    endif()
elseif(NOT "${MUTATE}" STREQUAL "")
    message(FATAL_ERROR "Shade_SymbolTable: unknown MUTATE '${MUTATE}'")
endif()

set(_problems "")
list(LENGTH _exports _n)
if(_n EQUAL 0)
    string(APPEND _problems "\n  ${SHARED} exports nothing (the export list must hold at least orRslsApiVersion)")
endif()
set(_bad "")
set(_state "")
foreach(_s IN LISTS _exports)
    if(NOT _s MATCHES "^_?orRsls")
        list(APPEND _bad "${_s}")
    endif()
    if(_s MATCHES "CAttributes|CXform|CTextureSystem|CDeclarations|rslo")
        list(APPEND _state "${_s}")
    endif()
endforeach()
list(LENGTH _bad _n_bad)
if(_n_bad GREATER 0)
    list(SUBLIST _bad 0 8 _first)
    string(APPEND _problems "\n  ${SHARED} exports ${_n_bad} of ${_n} symbols that are not orRsls*, for instance: ${_first}")
endif()
list(LENGTH _state _n_state)
if(_n_state GREATER 0)
    list(SUBLIST _state 0 8 _first)
    string(APPEND _problems "\n  ${SHARED} exports ${_n_state} symbols of the private State, Texturing or parser copies (CAttributes, CXform, CTextureSystem, CDeclarations, rslo), for instance: ${_first}")
endif()
if(NOT "${_problems}" STREQUAL "")
    message(FATAL_ERROR "Shade_SymbolTable:${_problems}")
endif()
message(STATUS "Shade_SymbolTable: ${_n} exports, all orRsls*, none of the private State, Texturing or parser names")
