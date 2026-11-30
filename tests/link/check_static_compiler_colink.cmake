# Link_CompilerStaticCoLink (spec 043, FR-026, contracts/targets-and-package.md "Link checks"; tasks.md T028): the program that
# links the compiler's static archive and the shared libRSLRuntime runs, compiles a probe shader and loads it, and `nm` of the
# program shows
#   * no definition of an "rslo" parser global of its own (they belong to libRSLRuntime, which the program only references; the
#     archive's thread_local context pointer, still named rslo, is not one of them),
#   * at least one definition of the compiler's "rslcparse" (the check is not vacuous: the archive's parser is in the program),
#   * every "rslc" symbol defined once (a duplicate would be a link error, and is read from nm as well).
#
#   cmake -DPROGRAM=<exe> -DNM=<nm> -DPROBE=<probe.sl> -DWORK=<scratch dir> [-DMUTATE=define-rslcparse|define-rslo] -P check_static_compiler_colink.cmake
#
# -DMUTATE reads a scratch copy of nm's output with one symbol added (a program that defines "rslcparse" itself, or an "rslo" global
# of its own); the check must then FAIL.
cmake_minimum_required(VERSION 3.19) # the project floor: CMP0054 (quoted arguments are not dereferenced) NEW on every platform

foreach(_v PROGRAM NM PROBE WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "Link_CompilerStaticCoLink: ${_v} is not set")
    endif()
endforeach()
foreach(_f PROGRAM PROBE)
    if(NOT EXISTS "${${_f}}")
        message(FATAL_ERROR "Link_CompilerStaticCoLink: ${${_f}} does not exist")
    endif()
endforeach()

file(MAKE_DIRECTORY "${WORK}")
if(NOT MUTATE)
    execute_process(COMMAND "${PROGRAM}" "${PROBE}" "${WORK}/colinkprobe.rslo" WORKING_DIRECTORY "${WORK}"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _o ERROR_VARIABLE _e TIMEOUT 120)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "Link_CompilerStaticCoLink: the program failed (${_rc}):\n${_o}${_e}")
    endif()
endif()

execute_process(COMMAND "${NM}" "${PROGRAM}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _nm ERROR_VARIABLE _err)
if(NOT _rc EQUAL 0 OR "${_nm}" STREQUAL "")
    message(FATAL_ERROR "Link_CompilerStaticCoLink: nm failed or printed nothing for ${PROGRAM}: ${_err}")
endif()
if(MUTATE STREQUAL "define-rslcparse")
    string(APPEND _nm "\n0000000100001000 T _rslcparse\n")
elseif(MUTATE STREQUAL "define-rslo")
    string(APPEND _nm "\n0000000100001000 D _rslolval\n")
elseif(NOT "${MUTATE}" STREQUAL "")
    message(FATAL_ERROR "Link_CompilerStaticCoLink: unknown MUTATE '${MUTATE}'")
endif()

string(REPLACE "\n" ";" _lines "${_nm}")
set(_rslo "")
set(_rslc_defs "")
set(_rslcparse 0)
foreach(_l IN LISTS _lines)
    # defined: "<address> <type> <name>" with a type other than U (undefined) and without "(undefined"
    if(_l MATCHES "^[0-9a-fA-F]+ ([A-Za-z]) (.+)$")
        set(_t "${CMAKE_MATCH_1}")
        set(_n "${CMAKE_MATCH_2}")
        if(_t STREQUAL "U" OR _t STREQUAL "u" OR _t STREQUAL "w" OR _t STREQUAL "v")
            continue()
        endif()
        # GCC's partitions of one function (name.cold, name.part.N, name.constprop.N, name.isra.N) are not second definitions
        if(_n MATCHES "\\.(cold|part\\.[0-9]+|constprop\\.[0-9]+|isra\\.[0-9]+)$")
            continue()
        endif()
        # The one "rslo" the archive keeps is the thread_local CScriptContext pointer (its name did not change, and libRSLRuntime does
        # not export it): the variable, its TLS wrapper and its TLS initializer. Any other symbol with "rslo" in it is a parser global.
        if(_n MATCHES "rslo" AND NOT _n MATCHES "^_*(ZT[WH]4)?rslo(\\$tlv\\$init)?$")
            list(APPEND _rslo "${_n}")
        endif()
        if(_n MATCHES "rslc")
            list(APPEND _rslc_defs "${_n}")
            if(_n MATCHES "rslcparse")
                math(EXPR _rslcparse "${_rslcparse} + 1")
            endif()
        endif()
    endif()
endforeach()

set(_problems "")
list(LENGTH _rslo _n_rslo)
if(_n_rslo GREATER 0)
    list(SUBLIST _rslo 0 6 _first)
    string(APPEND _problems "\n  the program defines ${_n_rslo} \"rslo\" symbols of its own, for instance: ${_first}")
endif()
if(_rslcparse EQUAL 0)
    string(APPEND _problems "\n  the program defines no rslcparse: the archive's parser is not in it (a vacuous check)")
elseif(_rslcparse GREATER 1)
    string(APPEND _problems "\n  rslcparse is defined ${_rslcparse} times")
endif()
set(_sorted ${_rslc_defs})
list(SORT _sorted)
set(_dups "")
set(_prev "")
foreach(_s IN LISTS _sorted)
    if(_s STREQUAL _prev)
        list(APPEND _dups "${_s}")
    endif()
    set(_prev "${_s}")
endforeach()
if(_dups)
    string(APPEND _problems "\n  defined more than once: ${_dups}")
endif()

if(NOT "${_problems}" STREQUAL "")
    message(FATAL_ERROR "Link_CompilerStaticCoLink:${_problems}")
endif()
list(LENGTH _rslc_defs _n_rslc)
message(STATUS "Link_CompilerStaticCoLink: the program ran; it defines ${_n_rslc} rslc symbols once and no rslo symbol")
