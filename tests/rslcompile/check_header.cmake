# Compiler_HeaderStrictC17 and the header half of Compiler_CxxWrapper (spec 043, FR-006, FR-008, tasks.md T053).
#
#   cmake -DCOMPILER=<c compiler> -DCXX_COMPILER=<c++ compiler> -DPUBLIC_DIR=<src/libshader/compiler/public> -DORPLUGIN_DIR=<src/include>
#         -DWORK=<scratch dir> [-DMUTATE=cxx-in-c-header] -P check_header.cmake
#
# Stages the installed header list (RSLCompile.h, RSLCompile.hpp and orplugin.h, orplugin.hpp: what PluginAbi_InstallList installs)
# into a scratch directory and compiles, with that directory as the ONLY include path,
#   * RSLCompile.h alone as strict C17: -std=c17 -pedantic -Wall -Wextra -Werror (so it names no internal header),
#   * RSLCompile.hpp alone as C++20 with -Wall -Wextra -Werror.
# A compiler that fails to run, or an empty staged header, is a FATAL_ERROR, never a pass (gotcha 43).
# -DMUTATE=cxx-in-c-header stages a scratch RSLCompile.h with a C++ construct; the strict C17 compile must then FAIL.
cmake_minimum_required(VERSION 3.19)
foreach(_v COMPILER CXX_COMPILER PUBLIC_DIR ORPLUGIN_DIR WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "check_header: ${_v} is not set")
    endif()
endforeach()
set(_stage "${WORK}/stage")
file(REMOVE_RECURSE "${_stage}")
file(MAKE_DIRECTORY "${_stage}")
foreach(_h "${PUBLIC_DIR}/RSLCompile.h" "${PUBLIC_DIR}/RSLCompile.hpp" "${ORPLUGIN_DIR}/orplugin.h" "${ORPLUGIN_DIR}/orplugin.hpp")
    if(NOT EXISTS "${_h}")
        message(FATAL_ERROR "check_header: ${_h} does not exist")
    endif()
    file(READ "${_h}" _text)
    if("${_text}" STREQUAL "")
        message(FATAL_ERROR "check_header: ${_h} is empty")
    endif()
    file(COPY "${_h}" DESTINATION "${_stage}")
endforeach()
if(MUTATE STREQUAL "cxx-in-c-header")
    file(APPEND "${_stage}/RSLCompile.h" "\nclass NotC { public: int x; };\n")
elseif(NOT "${MUTATE}" STREQUAL "")
    message(FATAL_ERROR "check_header: unknown MUTATE '${MUTATE}'")
endif()

file(WRITE "${WORK}/c_only.c" "#include \"RSLCompile.h\"\nint main(void) { return (int)orRslcApiVersion() == 0; }\n")
execute_process(COMMAND "${COMPILER}" -std=c17 -pedantic -Wall -Wextra -Werror -fsyntax-only -I "${_stage}" "${WORK}/c_only.c"
    RESULT_VARIABLE _rc_c OUTPUT_VARIABLE _o_c ERROR_VARIABLE _e_c)
if(NOT _rc_c EQUAL 0)
    message(FATAL_ERROR "check_header: RSLCompile.h does not compile alone as strict C17:\n${_o_c}${_e_c}")
endif()

file(WRITE "${WORK}/cxx_only.cpp" "#include \"RSLCompile.hpp\"\nint main() { return openrender::rslc::apiVersion() == 0; }\n")
execute_process(COMMAND "${CXX_COMPILER}" -std=c++20 -Wall -Wextra -Werror -fsyntax-only -I "${_stage}" "${WORK}/cxx_only.cpp"
    RESULT_VARIABLE _rc_x OUTPUT_VARIABLE _o_x ERROR_VARIABLE _e_x)
if(NOT _rc_x EQUAL 0)
    message(FATAL_ERROR "check_header: RSLCompile.hpp does not compile alone as C++20:\n${_o_x}${_e_x}")
endif()
message(STATUS "check_header: RSLCompile.h compiles alone as strict C17 and RSLCompile.hpp as C++20, with only the installed headers on the path")
