# Spec 052 (the shading runtime library, libRSLShade): the rslshade tests. Label `rslshade` on every test here (ctest -L rslshade).
#
# Phase 5 (tasks T063 to T086) holds the tests of the skeleton and the first public surface: the version, the struct sizes, the
# capabilities, the two headers, the symbol table, the sources' no-exit, no-environment and no-git scans, the diagnostics (the cap and
# the thread sink) and the limits. They were written first and seen red behind OPENRENDER_052_RED_TESTS (validation.md section 17); T084
# removed the gate, so they are registered unconditionally. A later phase's tests are gated until its own green task.
#
# Every test runs in its own working directory (build/tests/rslshade/work/<ctest name>). No shader is added to shaders/ or to
# tests/shaders/probes/: test-local shaders live in tests/rslshade/shaders/ (later phases).

if(OPENRENDER_HAVE_LLVM)
    set(RSLS_HAVE_LLVM 1)
else()
    set(RSLS_HAVE_LLVM 0)
endif()
set(RSLS_WORK_ROOT ${CMAKE_CURRENT_BINARY_DIR}/work)
set(RSLS_PUBLIC_DIR ${CMAKE_SOURCE_DIR}/src/libshader/shade/public)  # RSLShade.h, RSLShade.hpp (T079, T080)
set(RSLS_SOURCE_DIR ${CMAKE_SOURCE_DIR}/src/libshader/shade)         # the library's sources (T077 onward)
set(RSLS_ORPLUGIN_DIR ${CMAKE_SOURCE_DIR}/src/include)

# The custom target every rslshade test executable joins (it has no sources).
add_custom_target(rslshade_tests)

# rsls_executable(<target> <source>...): an rslshade test program. LINK_LIBRARIES is set by the caller: the shared library for a test that
# must run against the exported surface, the static internal archive for a white-box test (the seam of src/libshader/shade/api/testSeam.h).
function(rsls_executable target)
    add_executable(${target} ${ARGN})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE ${RSLS_PUBLIC_DIR} ${RSLS_ORPLUGIN_DIR} ${CMAKE_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR})
    add_dependencies(rslshade_tests ${target})
endfunction()

# rsls_test(<ctest name> [EXECUTABLE <target> | COMMAND <cmd>...] [ARGS a...] [TIMEOUT s] [LABELS l...] [ENV k=v...])
function(rsls_test name)
    cmake_parse_arguments(ARG "" "EXECUTABLE;TIMEOUT" "COMMAND;ARGS;LABELS;ENV" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    set(work ${RSLS_WORK_ROOT}/${name})
    file(MAKE_DIRECTORY ${work})
    if(ARG_EXECUTABLE)
        add_test(NAME ${name} COMMAND ${ARG_EXECUTABLE} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    else()
        add_test(NAME ${name} COMMAND ${ARG_COMMAND} WORKING_DIRECTORY ${work})
    endif()
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "rslshade;${ARG_LABELS}")
    if(ARG_ENV)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT "${ARG_ENV}")
    endif()
endfunction()

set(RSLS_SHARED_FILE $<TARGET_FILE:libRSLShade>)

# ---- T064 to T066, T071 (half): the C API, against the shared library and against the internal archive -----------------------
# One source, two programs. rslshade_test_api links the SHARED library and runs what a consumer can see (version, capabilities, the
# environment half). rslshade_test_api_internal links the static archive `libRSLShade_internal` (not installed; gotcha 51's
# "white-box" pattern) and adds what only the library's own seam can show (RSLS_TEST_INTERNAL: what a session kept of the structs
# it was given). Shade_ApiStructSize runs the internal one, which covers the public reads and writes as well.
rsls_executable(rslshade_test_api test_api.cpp)
target_link_libraries(rslshade_test_api PRIVATE libRSLShade)
rsls_executable(rslshade_test_api_internal test_api.cpp)
target_compile_definitions(rslshade_test_api_internal PRIVATE RSLS_TEST_INTERNAL=1)
target_include_directories(rslshade_test_api_internal PRIVATE ${RSLS_SOURCE_DIR})
target_link_libraries(rslshade_test_api_internal PRIVATE libRSLShade_internal openrendercommon Threads::Threads)

rsls_test(Shade_ApiVersion EXECUTABLE rslshade_test_api
    ARGS version --header=${RSLS_PUBLIC_DIR}/RSLShade.h)
rsls_test(Shade_ApiStructSize EXECUTABLE rslshade_test_api_internal
    ARGS structsize --header=${RSLS_PUBLIC_DIR}/RSLShade.h)
rsls_test(Shade_Capabilities EXECUTABLE rslshade_test_api
    ARGS capabilities --have-llvm=${RSLS_HAVE_LLVM})

# ---- T067: the two headers, compiled alone with the installed headers only on the include path ----------------------------------
rsls_test(Shade_HeaderStrictC17
    COMMAND ${CMAKE_COMMAND} "-DMODE=c" "-DCOMPILER=${CMAKE_C_COMPILER}" "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DPUBLIC_DIR=${RSLS_PUBLIC_DIR}" "-DORPLUGIN_DIR=${RSLS_ORPLUGIN_DIR}"
        "-DWORK=${RSLS_WORK_ROOT}/Shade_HeaderStrictC17/run" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_header.cmake)
rsls_test(Shade_CxxWrapper
    COMMAND ${CMAKE_COMMAND} "-DMODE=cxx" "-DCOMPILER=${CMAKE_C_COMPILER}" "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DPUBLIC_DIR=${RSLS_PUBLIC_DIR}" "-DORPLUGIN_DIR=${RSLS_ORPLUGIN_DIR}"
        "-DWORK=${RSLS_WORK_ROOT}/Shade_CxxWrapper/run" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_header.cmake)

# ---- T068: the symbol table of the shared library ------------------------------------------------------------------------------
find_program(RSLS_NM nm)
rsls_test(Shade_SymbolTable LABELS "link"
    COMMAND ${CMAKE_COMMAND} "-DNM=${RSLS_NM}" "-DSHARED=${RSLS_SHARED_FILE}"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_symbol_table.cmake)

# ---- T070: the library's sources never end the process or write to a standard stream (043's program, this spec's allow-list) --------
# rslc_noexit_grep is built by tests/rslcompile, which is added before this directory. The generated light probe source of the build tree
# (a byte array, Phase 9) joins with a --file when it exists; a root that cannot be read is an error (exit 2), never a pass.
rsls_test(Shade_NoExitGrep LABELS "architecture"
    COMMAND $<TARGET_FILE:rslc_noexit_grep> --allowlist ${CMAKE_CURRENT_SOURCE_DIR}/noexit_allowlist.txt
        --root ${RSLS_SOURCE_DIR}
    TIMEOUT 120)

# ---- T071: no getenv in the sources, and a run with an empty environment equals a normal run -----------------------------------
rsls_test(Shade_NoEnvironment LABELS "architecture"
    COMMAND ${CMAKE_COMMAND} "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" "-DEXE=$<TARGET_FILE:rslshade_test_api>"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_no_environment.cmake
    TIMEOUT 120)

# ---- T072: no CMake file of this spec runs git ------------------------------------------------------------------------------------
rsls_test(Shade_NoGit
    COMMAND ${CMAKE_COMMAND} "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_no_git.cmake
    TIMEOUT 60)

# ---- T073, T074: the diagnostics (white box: the per-call scope and the engine's own reports) -----------------------------------
rsls_executable(rslshade_test_diagnostics test_diagnostics.cpp)
target_include_directories(rslshade_test_diagnostics PRIVATE ${RSLS_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src/common)
target_link_libraries(rslshade_test_diagnostics PRIVATE libRSLShade_internal openrendercommon Threads::Threads)
rsls_test(Shade_DiagnosticCap EXECUTABLE rslshade_test_diagnostics ARGS cap)
rsls_test(Shade_SinkRestore EXECUTABLE rslshade_test_diagnostics ARGS sinkrestore)

# ---- T075: the limits (white box: what a session kept) ---------------------------------------------------------------------------
rsls_executable(rslshade_test_limits test_limits.cpp)
target_include_directories(rslshade_test_limits PRIVATE ${RSLS_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/src/common)
target_link_libraries(rslshade_test_limits PRIVATE libRSLShade_internal openrendercommon Threads::Threads)
rsls_test(Shade_Limits EXECUTABLE rslshade_test_limits ARGS limits)
