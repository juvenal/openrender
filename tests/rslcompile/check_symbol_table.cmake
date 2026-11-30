# Compiler_SymbolTable (spec 043, FR-026, research R4; tasks.md T026): what the compiler library exports, and what its static archive
# defines, over `nm`.
#
#   cmake -DNM=<nm> -DSHARED=<libRSLCompile shared> -DSTATIC=<libRSLCompile.a>
#         -DRUNTIME=<libRSLRuntime> -DINFO=<libRSLInfo> -DCOMMON=<libRIBCommon> -DSHADEOP=<libRIBShadeop>
#         [-DMUTATE=export-extra|collide|empty] -P check_symbol_table.cmake
#
# 1. every symbol the shared library exports (defined, external) matches ^_?orRslc, and the list is not empty;
# 2. the strong global definitions of the static archive do not meet the exported symbols of libRSLRuntime or libRSLInfo;
# 3. nor those of libRIBCommon or libRIBShadeop, which the archive links (O-2).
# Weak and vague-linkage definitions (an inline function's or a template's instance, std::piecewise_construct) are told by nm's own
# type column (macOS: "weak external" in `nm -m`; ELF: W, V, w, v, u), never from a hand list; they are not "strong globals".
#
# An unreadable library, a failing nm and an empty nm output are errors, never a pass (gotcha 43).
#
# -DMUTATE runs the same checks on a scratch copy of what nm read (the libraries are untouched) and must FAIL:
#   export-extra  adds the symbol "rslcparse" to the shared library's exports (check 1);
#   collide       adds "rslcparse" to the archive's strong globals and to libRSLRuntime's exports (check 2);
#   empty         empties the shared library's export list (the non-empty rule).

cmake_minimum_required(VERSION 3.19) # the project floor: CMP0054 (quoted arguments are not dereferenced) NEW on every platform

foreach(_v NM SHARED STATIC RUNTIME INFO COMMON SHADEOP)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "Compiler_SymbolTable: ${_v} is not set")
    endif()
    if(NOT _v STREQUAL "NM" AND NOT EXISTS "${${_v}}")
        message(FATAL_ERROR "Compiler_SymbolTable: ${${_v}} does not exist: build the tree first")
    endif()
endforeach()

# rslc_nm(<file> <kind: exported|archive> <strong-out> <all-out>): the defined external symbols of a library, de-versioned,
# as two lists: the strong ones and all of them.
function(rslc_nm file kind strong_out all_out)
    if(APPLE)
        execute_process(COMMAND "${NM}" -gUm "${file}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    elseif(kind STREQUAL "exported")
        execute_process(COMMAND "${NM}" -D --defined-only "${file}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    else()
        execute_process(COMMAND "${NM}" -g --defined-only "${file}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    endif()
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "Compiler_SymbolTable: nm failed on ${file}: ${_err}")
    endif()
    string(REPLACE "\n" ";" _lines "${_out}")
    set(_strong "")
    set(_all "")
    foreach(_l IN LISTS _lines)
        if(APPLE)
            # 0000000000004a10 (__TEXT,__text) external _name        |  ... weak external _name  |  ... private external _name
            # An archive's object files are compiled with hidden visibility ("private external"): they do not leave the
            # shared library, but a static link puts them in the program, so the archive's list keeps them. An image's exported list
            # does not.
            if(_l MATCHES "^[0-9a-f]+ \\([^)]*\\) (weak )?(private )?external (.+)$")
                if(NOT "${CMAKE_MATCH_2}" STREQUAL "" AND kind STREQUAL "exported")
                    continue()
                endif()
                set(_weak "${CMAKE_MATCH_1}")
                set(_sym "${CMAKE_MATCH_3}")
                list(APPEND _all "${_sym}")
                if("${_weak}" STREQUAL "")
                    list(APPEND _strong "${_sym}")
                endif()
            endif()
        else()
            # 0000000000004a10 T name[@@VERSION]
            if(_l MATCHES "^[0-9a-f]+ ([A-Za-z]) ([^ ]+)$")
                set(_t "${CMAKE_MATCH_1}")
                set(_sym "${CMAKE_MATCH_2}")
                string(REGEX REPLACE "@.*$" "" _sym "${_sym}")
                list(APPEND _all "${_sym}")
                if(NOT _t MATCHES "^[WVwvu]$")
                    list(APPEND _strong "${_sym}")
                endif()
            endif()
        endif()
    endforeach()
    list(REMOVE_DUPLICATES _strong)
    list(REMOVE_DUPLICATES _all)
    set(${strong_out} "${_strong}" PARENT_SCOPE)
    set(${all_out} "${_all}" PARENT_SCOPE)
endfunction()

rslc_nm("${SHARED}" exported _shared_strong _shared_all)
rslc_nm("${STATIC}" archive _static_strong _static_all)
rslc_nm("${RUNTIME}" exported _runtime_strong _runtime_all)
rslc_nm("${INFO}" exported _info_strong _info_all)
rslc_nm("${COMMON}" exported _common_strong _common_all)
rslc_nm("${SHADEOP}" exported _shadeop_strong _shadeop_all)

foreach(_pair "shared;SHARED" "static;STATIC" "runtime;RUNTIME" "info;INFO" "common;COMMON" "shadeop;SHADEOP")
    list(GET _pair 0 _n)
    list(GET _pair 1 _v)
    list(LENGTH _${_n}_all _len)
    if(_len EQUAL 0 AND NOT (_n STREQUAL "shared" AND MUTATE STREQUAL "empty"))
        message(FATAL_ERROR "Compiler_SymbolTable: nm read no symbol from ${${_v}}")
    endif()
endforeach()

if(MUTATE STREQUAL "export-extra")
    list(APPEND _shared_all rslcparse)
elseif(MUTATE STREQUAL "collide")
    list(APPEND _static_strong rslcparse)
    list(APPEND _runtime_all rslcparse)
elseif(MUTATE STREQUAL "empty")
    set(_shared_all "")
elseif(NOT "${MUTATE}" STREQUAL "")
    message(FATAL_ERROR "Compiler_SymbolTable: unknown MUTATE '${MUTATE}'")
endif()

set(_problems "")

# 1
list(LENGTH _shared_all _n_shared)
if(_n_shared EQUAL 0)
    string(APPEND _problems "\n  ${SHARED} exports nothing (the export list must hold at least orRslcApiVersion)")
endif()
set(_bad "")
foreach(_s IN LISTS _shared_all)
    if(NOT _s MATCHES "^_?orRslc")
        list(APPEND _bad "${_s}")
    endif()
endforeach()
list(LENGTH _bad _n_bad)
if(_n_bad GREATER 0)
    list(SUBLIST _bad 0 8 _first)
    string(APPEND _problems "\n  ${SHARED} exports ${_n_bad} of ${_n_shared} symbols that are not orRslc*, for instance: ${_first}")
endif()

# 2, 3: the strong globals of the archive against the exports of the other libraries
foreach(_pair "runtime;libRSLRuntime" "info;libRSLInfo" "common;libRIBCommon" "shadeop;libRIBShadeop")
    list(GET _pair 0 _n)
    list(GET _pair 1 _name)
    foreach(_s IN LISTS _${_n}_all)
        set(_E_${_n}_${_s} 1)
    endforeach()
    set(_meet "")
    foreach(_s IN LISTS _static_strong)
        if(DEFINED _E_${_n}_${_s})
            list(APPEND _meet "${_s}")
        endif()
    endforeach()
    list(LENGTH _meet _n_meet)
    if(_n_meet GREATER 0)
        list(SUBLIST _meet 0 8 _first)
        string(APPEND _problems "\n  the static archive defines ${_n_meet} strong globals that ${_name} exports, for instance: ${_first}")
    endif()
endforeach()

if(NOT "${_problems}" STREQUAL "")
    message(FATAL_ERROR "Compiler_SymbolTable:${_problems}")
endif()
list(LENGTH _static_strong _n_static)
message(STATUS "Compiler_SymbolTable: ${_n_shared} exports (all orRslc*), ${_n_static} strong globals in the archive, none shared with libRSLRuntime, libRSLInfo, libRIBCommon or libRIBShadeop")
