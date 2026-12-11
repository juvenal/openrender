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

# =====================================================================================================================================
# Phase 7 (tasks T090 to T109): the engine oracle and the first user story's tests. They were written first and seen red behind
# OPENRENDER_052_RED_TESTS (validation.md section 20), and T107 removed the gating. The oracle needs only the engine and the session of Phase 5:
# it is what the facade must equal, bit for bit.
# =====================================================================================================================================
set(RSLS_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(RSLS_SHIPPED_SHADER_DIR ${CMAKE_BINARY_DIR}/shaders)
set(RSLS_ORACLE_DIR ${RSLS_WORK_ROOT}/oracle)
file(MAKE_DIRECTORY ${RSLS_SHADER_DIR} ${RSLS_ORACLE_DIR})

# ---- T091: the test shaders (never in shaders/ or tests/shaders/probes/); rsls_edit_a/b are compiled in memory by the tests -------------
set(RSLS_SHADER_OUTPUTS "")
foreach(_sh rsls_surface_params rsls_displace rsls_presence rsls_anchor)
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_sh}.sl)
    add_custom_command(
        OUTPUT ${RSLS_SHADER_DIR}/${_sh}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${RSLS_SHADER_DIR}/${_sh}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${RSLS_SHADER_DIR} COMMENT "" VERBATIM)
    list(APPEND RSLS_SHADER_OUTPUTS ${RSLS_SHADER_DIR}/${_sh}.rslo)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${RSLS_SHADER_DIR}/${_sh}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${RSLS_SHADER_DIR}/${_sh}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${RSLS_SHADER_DIR} COMMENT "" VERBATIM)
        list(APPEND RSLS_SHADER_OUTPUTS ${RSLS_SHADER_DIR}/${_sh}.slo)
    endif()
endforeach()
add_custom_target(rslshade_shaders DEPENDS ${RSLS_SHADER_OUTPUTS})
add_dependencies(rslshade_tests rslshade_shaders)
set(RSLS_ALL_SHADER_DIRS "${RSLS_SHIPPED_SHADER_DIR}:${RSLS_SHADER_DIR}")

# ---- T090: the oracle: the engine driven directly, as a hider drives it (research R11) ------------------------------------------
set(RSLS_ENGINE_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/ri/state
    ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_SOURCE_DIR}/src/display ${CMAKE_SOURCE_DIR}/tests/shading_contract
    ${CMAKE_SOURCE_DIR}/src/libshader/tests ${CMAKE_SOURCE_DIR}/src/libshader/compiler/public ${CMAKE_BINARY_DIR})
rsls_executable(rslshade_engine_oracle oracle/engine_oracle.cpp)
target_include_directories(rslshade_engine_oracle PRIVATE ${RSLS_ENGINE_INCLUDES} ${RSLS_SOURCE_DIR})
target_link_libraries(rslshade_engine_oracle PRIVATE libRSLShade_internal openrendercommon Threads::Threads ${CMAKE_DL_LIBS})
if(OPENRENDER_HAVE_LLVM)
    target_compile_definitions(rslshade_engine_oracle PRIVATE SHADING_CONTRACT_HAVE_JIT=1)
endif()
add_dependencies(rslshade_engine_oracle openrender_shaders rslshade_shaders)

# the fixture: one oracle file of the whole corpus, written once and read by the parity tests
set(RSLS_ORACLE_FILE ${RSLS_ORACLE_DIR}/oracle.bin)
rsls_test(Shade_OracleRecord LABELS "oracle" TIMEOUT 1200
    COMMAND $<TARGET_FILE:rslshade_engine_oracle> --shaders=${RSLS_ALL_SHADER_DIRS} --out=${RSLS_ORACLE_FILE})
set_tests_properties(Shade_OracleRecord PROPERTIES FIXTURES_SETUP rsls_oracle)

# the oracle equals itself: two runs of the same oracle on a subset give byte-identical files (T099's own check; stays as a test)
rsls_test(Shade_OracleDeterministic LABELS "oracle" TIMEOUT 600
    COMMAND ${CMAKE_COMMAND} "-DORACLE=$<TARGET_FILE:rslshade_engine_oracle>" "-DSHADERS=${RSLS_ALL_SHADER_DIRS}"
        "-DWORK=${RSLS_ORACLE_DIR}/determinism" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_oracle_deterministic.cmake)

# ---- the facade programs (the shared library, and the compiler for those that compile) -------------------------------------------
function(rsls_facade_executable target)
    rsls_executable(${target} ${ARGN})
    target_link_libraries(${target} PRIVATE libRSLShade libRSLCompile Threads::Threads)
    target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/src/libshader/compiler/public ${CMAKE_SOURCE_DIR}/tests)
endfunction()

# T092
rsls_facade_executable(rslshade_test_compile_and_run test_compile_and_run.cpp)
rsls_test(Shade_CompileAndRun LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_compile_and_run
    ARGS --source=${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_surface_params.sl --oracle=${RSLS_ORACLE_FILE})
set_tests_properties(Shade_CompileAndRun PROPERTIES FIXTURES_REQUIRED rsls_oracle)

# T093
rsls_facade_executable(rslshade_test_phase7 test_phase7.cpp)
foreach(_mode rerun editloop displacement compileerror wrapper keyrule)
    set(_name Shade_ParameterRerun)
    if(_mode STREQUAL editloop)
        set(_name Shade_EditLoop)
    elseif(_mode STREQUAL displacement)
        set(_name Shade_Displacement)
    elseif(_mode STREQUAL compileerror)
        set(_name Shade_CompileErrorNoLoad)
    elseif(_mode STREQUAL wrapper)
        set(_name Shade_CxxWrapperRun)
    elseif(_mode STREQUAL keyrule)
        set(_name Shade_InstanceKeyRule)
    endif()
    rsls_test(${_name} LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_phase7
        ARGS ${_mode} --shaders=${RSLS_ALL_SHADER_DIRS} --oracle=${RSLS_ORACLE_FILE} --sources=${CMAKE_CURRENT_SOURCE_DIR}/shaders)
    set_tests_properties(${_name} PROPERTIES FIXTURES_REQUIRED rsls_oracle)
endforeach()

# T094
rsls_facade_executable(rslshade_test_engine_parity test_engine_parity.cpp)
rsls_test(Shade_EngineParity LABELS "us1;parity" TIMEOUT 1200 EXECUTABLE rslshade_test_engine_parity
    ARGS parity --oracle=${RSLS_ORACLE_FILE} --shaders=${RSLS_ALL_SHADER_DIRS})
set_tests_properties(Shade_EngineParity PROPERTIES FIXTURES_REQUIRED rsls_oracle)
rsls_test(Shade_Limits_Oversized LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_engine_parity
    ARGS oversized --shaders=${RSLS_ALL_SHADER_DIRS})
rsls_test(Shade_BatchFields LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_engine_parity
    ARGS fields --shaders=${RSLS_ALL_SHADER_DIRS})
add_dependencies(rslshade_test_engine_parity rslshade_shaders)

# T095
rsls_facade_executable(rslshade_test_parameters test_parameters.cpp)
rsls_test(Shade_ParametersEqualCompiler LABELS "us1" TIMEOUT 600 EXECUTABLE rslshade_test_parameters
    ARGS --sources=${CMAKE_SOURCE_DIR}/shaders --includes=${CMAKE_SOURCE_DIR}/shaders/includes)

# T096
rsls_facade_executable(rslshade_test_presence test_presence.cpp)
rsls_test(Shade_PresenceDefaults LABELS "us1" TIMEOUT 600 EXECUTABLE rslshade_test_presence
    ARGS --oracle-exe=$<TARGET_FILE:rslshade_engine_oracle> --shaders=${RSLS_ALL_SHADER_DIRS} --work=${RSLS_ORACLE_DIR})
add_dependencies(rslshade_test_presence rslshade_engine_oracle)

# T097
rsls_facade_executable(rslshade_test_edit_loop_memory test_edit_loop_memory.cpp)
rsls_test(Shade_EditLoopMemory LABELS "us1;memory" TIMEOUT 1200 EXECUTABLE rslshade_test_edit_loop_memory
    ARGS --sources=${CMAKE_CURRENT_SOURCE_DIR}/shaders --iterations=1000 --growth-kb=4096)
rsls_test(Shade_EditLoopMemory_LoadOnly LABELS "us1;memory" TIMEOUT 1200 EXECUTABLE rslshade_test_edit_loop_memory
    ARGS --sources=${CMAKE_CURRENT_SOURCE_DIR}/shaders --iterations=1000 --growth-kb=4096 --load-only)
