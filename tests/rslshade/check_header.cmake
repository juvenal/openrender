# Shade_HeaderStrictC17 and Shade_CxxWrapper (spec 052, FR-004, FR-007, FR-008, tasks.md T067; model: tests/rslcompile/check_header.cmake).
#
#   cmake -DMODE=c|cxx -DCOMPILER=<c compiler> -DCXX_COMPILER=<c++ compiler> -DPUBLIC_DIR=<src/libshader/shade/public>
#         -DORPLUGIN_DIR=<src/include> -DWORK=<scratch dir> [-DMUTATE=cxx-in-c-header|engine-include|engine-type|filename] -P check_header.cmake
#
# Stages the header list that is installed (RSLShade.h, RSLShade.hpp and orplugin.h, orplugin.hpp) into a scratch directory and checks, with that
# directory as the ONLY include path,
#   MODE=c    RSLShade.h alone compiles as -std=c17 -pedantic-errors -Wall -Wextra -Werror (so it names no internal header and no C++), and
#   MODE=cxx  RSLShade.hpp alone compiles as -std=c++20 -Wall -Wextra -Werror;
# and, for the header of the mode, the text rules of FR-004:
#   * it includes nothing but orplugin.h, <stddef.h> and <stdint.h> (RSLShade.h), or "RSLShade.h" and the standard library's headers
#     (RSLShade.hpp: <name> with no extension, or <cname> of the C library);
#   * it names no engine type (CShadingContext, CRendererServices, CVariable, CTextureSystem, CAttributes);
#   * it names no file that is not its own to name (rslo.h, RSLCompile.h, RSLCompile.hpp, RSLShading.h, RSLShadingState.h: case-insensitive).
# An unreadable or empty header, and a compiler that fails to run, are a FATAL_ERROR, never a pass (gotcha 43).
#
# -DMUTATE plants one defect in the scratch copy that the MODE checks, and the check must then FAIL:
#   cxx-in-c-header  a C++ class in RSLShade.h (the strict C17 compile);
#   engine-include   an include of an engine header (the include rule);
#   engine-type      the name of an engine type in a comment (the type rule);
#   filename         the name of RSLCompile.h in a comment (the file-name rule).
cmake_minimum_required(VERSION 3.19)
foreach(_v MODE COMPILER CXX_COMPILER PUBLIC_DIR ORPLUGIN_DIR WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "check_header: ${_v} is not set")
    endif()
endforeach()
if(NOT MODE STREQUAL "c" AND NOT MODE STREQUAL "cxx")
    message(FATAL_ERROR "check_header: MODE must be c or cxx, not '${MODE}'")
endif()
set(_stage "${WORK}/stage")
file(REMOVE_RECURSE "${_stage}")
file(MAKE_DIRECTORY "${_stage}")
foreach(_h "${PUBLIC_DIR}/RSLShade.h" "${PUBLIC_DIR}/RSLShade.hpp" "${ORPLUGIN_DIR}/orplugin.h" "${ORPLUGIN_DIR}/orplugin.hpp")
    if(NOT EXISTS "${_h}")
        message(FATAL_ERROR "check_header: ${_h} does not exist")
    endif()
    file(READ "${_h}" _text)
    if("${_text}" STREQUAL "")
        message(FATAL_ERROR "check_header: ${_h} is empty")
    endif()
    file(COPY "${_h}" DESTINATION "${_stage}")
endforeach()

if(MODE STREQUAL "c")
    set(_name "RSLShade.h")
else()
    set(_name "RSLShade.hpp")
endif()
if(MUTATE STREQUAL "cxx-in-c-header")
    file(APPEND "${_stage}/RSLShade.h" "\nclass NotC { public: int x; };\n")
elseif(MUTATE STREQUAL "engine-include")
    file(APPEND "${_stage}/${_name}" "\n#include \"libshader/shading/shading.h\"\n")
elseif(MUTATE STREQUAL "engine-type")
    file(APPEND "${_stage}/${_name}" "\n/* a CShadingContext is not part of this interface */\n")
elseif(MUTATE STREQUAL "filename")
    file(APPEND "${_stage}/${_name}" "\n/* see RSLCompile.h */\n")
elseif(NOT "${MUTATE}" STREQUAL "")
    message(FATAL_ERROR "check_header: unknown MUTATE '${MUTATE}'")
endif()

# ---- the text rules, on the staged copy of the header of this mode ----------------------------------------------------------------------
file(READ "${_stage}/${_name}" _header)
set(_problems "")
string(REGEX MATCHALL "#[ \t]*include[ \t]*[<\"][^>\"]+[>\"]" _includes "${_header}")
list(LENGTH _includes _n_includes)
if(_n_includes EQUAL 0)
    string(APPEND _problems "\n  ${_name} has no #include at all (it includes orplugin.h or RSLShade.h): the scan read nothing")
endif()
foreach(_inc IN LISTS _includes)
    string(REGEX REPLACE "^#[ \t]*include[ \t]*[<\"]([^>\"]+)[>\"]$" "\\1" _target "${_inc}")
    set(_ok FALSE)
    if(MODE STREQUAL "c")
        if(_target STREQUAL "orplugin.h" OR _target STREQUAL "stddef.h" OR _target STREQUAL "stdint.h")
            set(_ok TRUE)
        endif()
    else()
        # the C header, or a standard library header: <name> with no extension (<string>, <span>) or <cname> (<cstdint>)
        if(_target STREQUAL "RSLShade.h" OR _target MATCHES "^[a-z_]+$")
            set(_ok TRUE)
        endif()
    endif()
    if(NOT _ok)
        string(APPEND _problems "\n  ${_name} includes ${_target}, which it may not (FR-004)")
    endif()
endforeach()
foreach(_t CShadingContext CRendererServices CVariable CTextureSystem CAttributes)
    if(_header MATCHES "(^|[^A-Za-z0-9_])${_t}([^A-Za-z0-9_]|$)")
        string(APPEND _problems "\n  ${_name} names the engine type ${_t} (FR-004)")
    endif()
endforeach()
string(TOLOWER "${_header}" _lower)
foreach(_f rslo.h rslcompile.h rslcompile.hpp rslshading.h rslshadingstate.h)
    string(FIND "${_lower}" "${_f}" _pos)
    if(NOT _pos EQUAL -1)
        string(APPEND _problems "\n  ${_name} names the file ${_f} (FR-004: not even in a comment)")
    endif()
endforeach()
if(NOT "${_problems}" STREQUAL "")
    message(FATAL_ERROR "check_header:${_problems}")
endif()

# ---- the compile ----------------------------------------------------------------------------------------------------------------------------
if(MODE STREQUAL "c")
    file(WRITE "${WORK}/c_only.c" "#include \"RSLShade.h\"\nint main(void) { return (int)orRslsApiVersion() == 0; }\n")
    execute_process(COMMAND "${COMPILER}" -std=c17 -pedantic-errors -Wall -Wextra -Werror -fsyntax-only -I "${_stage}" "${WORK}/c_only.c"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _o ERROR_VARIABLE _e)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "check_header: RSLShade.h does not compile alone as strict C17:\n${_o}${_e}")
    endif()
    message(STATUS "check_header: RSLShade.h compiles alone as strict C17, includes only orplugin.h, <stddef.h> and <stdint.h>, names no engine type or foreign file")
else()
    file(WRITE "${WORK}/cxx_only.cpp"
        "#include \"RSLShade.hpp\"\nint main() { return openrender::rsls::apiVersion() == 0 || openrender::rsls::capabilities().formats == 0; }\n")
    execute_process(COMMAND "${CXX_COMPILER}" -std=c++20 -Wall -Wextra -Werror -fsyntax-only -I "${_stage}" "${WORK}/cxx_only.cpp"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _o ERROR_VARIABLE _e)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "check_header: RSLShade.hpp does not compile alone as C++20:\n${_o}${_e}")
    endif()
    message(STATUS "check_header: RSLShade.hpp compiles alone as C++20, includes only RSLShade.h and the standard library, names no engine type or foreign file")
endif()
