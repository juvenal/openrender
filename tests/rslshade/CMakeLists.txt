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
rsls_test(Shade_CompileAndRun_FilledHost LABELS "us1;us2" TIMEOUT 300 EXECUTABLE rslshade_test_compile_and_run
    ARGS --source=${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_surface_params.sl --oracle=${RSLS_ORACLE_FILE} ENV RSLS_TEST_FILLED_HOST=1)
set_tests_properties(Shade_CompileAndRun_FilledHost PROPERTIES FIXTURES_REQUIRED rsls_oracle)

# GitHub #437
rsls_facade_executable(rslshade_test_continue test_continue.cpp)
rsls_test(Shade_ContinueSemantics LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_continue)

# GitHub #438
rsls_facade_executable(rslshade_test_break test_break.cpp)
rsls_test(Shade_BreakSemantics LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_break)

# GitHub #433
rsls_facade_executable(rslshade_test_break_levels test_break_levels.cpp)
rsls_test(Shade_BreakContinueLevels LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_break_levels)

# GitHub #444
rsls_facade_executable(rslshade_test_break_illuminance test_break_illuminance.cpp)
rsls_test(Shade_BreakIlluminance LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_break_illuminance)

# GitHub #439
rsls_facade_executable(rslshade_test_break_split_uniform test_break_split_uniform.cpp)
rsls_test(Shade_BreakSplitLaneUniform LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_break_split_uniform)

# GitHub #461
rsls_facade_executable(rslshade_test_shadowed_locals test_shadowed_locals.cpp)
rsls_test(Shade_ShadowedLocals LABELS "us1" TIMEOUT 300 EXECUTABLE rslshade_test_shadowed_locals)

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
# Phase 8 (T123): the same comparison with a host table whose five members answer "not found" to everything
rsls_test(Shade_EngineParity_FilledHost LABELS "us1;us2;parity" TIMEOUT 1200 EXECUTABLE rslshade_test_engine_parity
    ARGS parity --oracle=${RSLS_ORACLE_FILE} --shaders=${RSLS_ALL_SHADER_DIRS} ENV RSLS_TEST_FILLED_HOST=1)
set_tests_properties(Shade_EngineParity_FilledHost PROPERTIES FIXTURES_REQUIRED rsls_oracle)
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

# =====================================================================================================================================
# Phase 8 (tasks T110 to T123): the host services and the textures (US2). T110 to T117 are written first and seen red (T118, validation.md
# section 22); T123 removed the gating: everything below is registered unconditionally.
# The probe shaders (tests/rslshade/shaders/rsls_probe_*.sl, T110) are compiled into a directory of their own, build/tests/rslshade/probes,
# which is NOT in RSLS_ALL_SHADER_DIRS: the parity corpus (Shade_EngineParity, the oracle) is every shader of that list, and a probe that
# asks the host for an answer would join it with no host in the oracle.
# =====================================================================================================================================
set(RSLS_PROBE_DIR ${CMAKE_CURRENT_BINARY_DIR}/probes)
file(MAKE_DIRECTORY ${RSLS_PROBE_DIR})
set(RSLS_PROBE_OUTPUTS "")
foreach(_sh rsls_probe_attribute rsls_probe_option rsls_probe_rendererinfo rsls_probe_message_surface rsls_probe_message_disp
            rsls_probe_shadername rsls_probe_matrix rsls_probe_matrix_lit rsls_probe_attr_tex rsls_probe_texture rsls_probe_environment rsls_probe_trace
            rsls_probe_print rsls_det)
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_sh}.sl)
    add_custom_command(
        OUTPUT ${RSLS_PROBE_DIR}/${_sh}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${RSLS_PROBE_DIR}/${_sh}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${RSLS_PROBE_DIR} COMMENT "" VERBATIM)
    list(APPEND RSLS_PROBE_OUTPUTS ${RSLS_PROBE_DIR}/${_sh}.rslo)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${RSLS_PROBE_DIR}/${_sh}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${RSLS_PROBE_DIR}/${_sh}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${RSLS_PROBE_DIR} COMMENT "" VERBATIM)
        list(APPEND RSLS_PROBE_OUTPUTS ${RSLS_PROBE_DIR}/${_sh}.slo)
    endif()
endforeach()
add_custom_target(rslshade_probes DEPENDS ${RSLS_PROBE_OUTPUTS})
add_dependencies(rslshade_tests rslshade_probes)

# T111, T112, T117: the services against a host that answers what the test says
rsls_facade_executable(rslshade_test_services test_services.cpp)
add_dependencies(rslshade_test_services rslshade_probes rslshade_shaders)
foreach(_pair "attribute:Shade_Services_Attribute" "option:Shade_Services_Option" "rendererinfo:Shade_Services_RendererInfo"
              "matrix:Shade_Services_Matrix" "matrixmotion:Shade_Services_MatrixMotion" "message:Shade_Services_Message"
              "shadername:Shade_Services_ShaderName" "mismatch:Shade_TypeMismatch" "reentry:Shade_Services_Reentry" "throws:Shade_Services_Throwing")
    string(REPLACE ":" ";" _p "${_pair}")
    list(GET _p 0 _mode)
    list(GET _p 1 _name)
    rsls_test(${_name} LABELS "us2;services" TIMEOUT 300 EXECUTABLE rslshade_test_services
        ARGS ${_mode} --probes=${RSLS_PROBE_DIR} --shaders=${RSLS_SHADER_DIR})
endforeach()

# T113: the matrix answer's mirror, and its two mutation runs (a member on either side only must fail, by the check's own text)
set(_mirror_args "-DINTERNAL_HEADER=${CMAKE_SOURCE_DIR}/src/libshader/shading/serviceTypes.h" "-DC_HEADER=${RSLS_PUBLIC_DIR}/RSLShade.h"
    "-DMAP=${RSLS_PUBLIC_DIR}/matrix-mirror.txt")
rsls_test(Shade_MatrixMirror LABELS "us2" TIMEOUT 60
    COMMAND ${CMAKE_COMMAND} ${_mirror_args} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_matrix_mirror.cmake)
rsls_test(Shade_MatrixMirror_MutateInternal LABELS "us2" TIMEOUT 60
    COMMAND ${CMAKE_COMMAND} ${_mirror_args} -DMUTATE_INTERNAL=extraMember -P ${CMAKE_CURRENT_SOURCE_DIR}/check_matrix_mirror.cmake)
set_tests_properties(Shade_MatrixMirror_MutateInternal PROPERTIES PASS_REGULAR_EXPRESSION "the internal member 'extraMember' has no entry in the map")
rsls_test(Shade_MatrixMirror_MutateC LABELS "us2" TIMEOUT 60
    COMMAND ${CMAKE_COMMAND} ${_mirror_args} -DMUTATE_C=extraMember -P ${CMAKE_CURRENT_SOURCE_DIR}/check_matrix_mirror.cmake)
set_tests_properties(Shade_MatrixMirror_MutateC PROPERTIES PASS_REGULAR_EXPRESSION "the C member 'extraMember' has no entry in the map")

# T114: the private declarations against the renderer's order (white-box: the internal archive, no renderer)
rsls_executable(rslshade_test_globals_mirror test_globals_mirror.cpp)
target_include_directories(rslshade_test_globals_mirror PRIVATE ${RSLS_ENGINE_INCLUDES} ${RSLS_SOURCE_DIR})
target_compile_definitions(rslshade_test_globals_mirror PRIVATE RSLS_TEST_INTERNAL=1)
target_link_libraries(rslshade_test_globals_mirror PRIVATE libRSLShade_internal openrendercommon Threads::Threads ${CMAKE_DL_LIBS})
rsls_test(Shade_GlobalsMirror LABELS "us2" TIMEOUT 120 EXECUTABLE rslshade_test_globals_mirror
    ARGS --rendererc=${CMAKE_SOURCE_DIR}/src/common/rendererc.h --declarations=${CMAKE_SOURCE_DIR}/src/ri/state/declarations.cpp)

# the mutation run of Shade_GlobalsMirror (T123): a copy of rendererc.h whose first two constants swap their NAMES (P and Ps trade places in the list)
# must fail with the ORDER text: the order is the test's one anchor that is not the table
file(READ ${CMAKE_SOURCE_DIR}/src/common/rendererc.h _rendererc)
string(REPLACE "VARIABLE_P = 0;" "VARIABLE_PS = 0;" _rendererc_mutated "${_rendererc}")
string(REPLACE "VARIABLE_PS = 1;" "VARIABLE_P = 1;" _rendererc_mutated "${_rendererc_mutated}")
file(WRITE ${RSLS_WORK_ROOT}/Shade_GlobalsMirror_Mutated/rendererc.h "${_rendererc_mutated}")
rsls_test(Shade_GlobalsMirror_Mutated LABELS "us2" TIMEOUT 120 EXECUTABLE rslshade_test_globals_mirror
    ARGS --rendererc=${RSLS_WORK_ROOT}/Shade_GlobalsMirror_Mutated/rendererc.h --declarations=${CMAKE_SOURCE_DIR}/src/ri/state/declarations.cpp)
set_tests_properties(Shade_GlobalsMirror_Mutated PROPERTIES PASS_REGULAR_EXPRESSION "ORDER \\(anchor: rendererc.h VARIABLE_")

# T115, T116: textures and rays, against the oracle's engine
rsls_facade_executable(rslshade_test_textures test_textures.cpp)
target_link_libraries(rslshade_test_textures PRIVATE PNG::PNG)
add_dependencies(rslshade_test_textures rslshade_probes rslshade_engine_oracle)
foreach(_pair "file:Shade_TextureFile" "memory:Shade_TextureMemoryParity" "stable:Shade_TextureNameStable" "missing:Shade_TextureMissing"
              "envmem:Shade_TextureEnvMemory" "absurd:Shade_TextureAbsurdImage" "throws:Shade_TextureHostThrows" "reuse:Shade_TextureInstanceReuse")
    string(REPLACE ":" ";" _p "${_pair}")
    list(GET _p 0 _mode)
    list(GET _p 1 _name)
    rsls_test(${_name} LABELS "us2;textures" TIMEOUT 600 EXECUTABLE rslshade_test_textures
        ARGS ${_mode} --probes=${RSLS_PROBE_DIR} --oracle-exe=$<TARGET_FILE:rslshade_engine_oracle> --work=${RSLS_WORK_ROOT}/${_name})
endforeach()
rsls_facade_executable(rslshade_test_no_tracer test_no_tracer.cpp)
add_dependencies(rslshade_test_no_tracer rslshade_probes rslshade_engine_oracle)
rsls_test(Shade_NoTracer LABELS "us2;services" TIMEOUT 300 EXECUTABLE rslshade_test_no_tracer
    ARGS --probes=${RSLS_PROBE_DIR} --oracle-exe=$<TARGET_FILE:rslshade_engine_oracle> --work=${RSLS_WORK_ROOT}/Shade_NoTracer)

# E11 (the review of SEngine::retired): the list of retired instance addresses stays bounded under churn, and the idle contexts still read the right texture.
# White box: the internal archive and the seam of api/testSeam.h.
rsls_executable(rslshade_test_retired test_retired.cpp)
target_compile_definitions(rslshade_test_retired PRIVATE RSLS_TEST_INTERNAL=1)
target_include_directories(rslshade_test_retired PRIVATE ${RSLS_SOURCE_DIR} ${RSLS_ENGINE_INCLUDES})
target_link_libraries(rslshade_test_retired PRIVATE libRSLShade_internal openrendercommon Threads::Threads ${CMAKE_DL_LIBS})
add_dependencies(rslshade_test_retired rslshade_probes)
rsls_test(Shade_RetiredAddressesBounded LABELS "us2;services" TIMEOUT 600 EXECUTABLE rslshade_test_retired ARGS --probes=${RSLS_PROBE_DIR})

# =====================================================================================================================================
# Phase 9 (tasks T125 to T132): lights, scenes and named outputs (US4). T125 to T128 were written first and seen red (validation.md section 24), and T131 removed the gating:
# everything below is registered unconditionally. The test lights and surfaces (tests/rslshade/shaders/rsls_light_*,
# rsls_lit_*, rsls_outputs) and the light probe (src/libshader/shade/probe/rsls_lightprobe.sl: the oracle loads it by path; the library embeds it, T130) are
# compiled into the same directory as Phase 8's probes, which is outside the parity corpus.
# =====================================================================================================================================
set(RSLS_P9_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_light_point.sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_light_shadow.sl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_light_two.sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_lit_attr.sl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_lit_order.sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_lit_diffuse.sl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_lit_category.sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_lit_count.sl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_lit_lightsource.sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_lit_shadow.sl
    ${CMAKE_CURRENT_SOURCE_DIR}/shaders/rsls_outputs.sl ${RSLS_SOURCE_DIR}/probe/rsls_lightprobe.sl)
set(RSLS_P9_OUTPUTS "")
foreach(_sl ${RSLS_P9_SOURCES})
    get_filename_component(_sh ${_sl} NAME_WE)
    add_custom_command(
        OUTPUT ${RSLS_PROBE_DIR}/${_sh}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${RSLS_PROBE_DIR}/${_sh}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${RSLS_PROBE_DIR} COMMENT "" VERBATIM)
    list(APPEND RSLS_P9_OUTPUTS ${RSLS_PROBE_DIR}/${_sh}.rslo)
    if(OPENRENDER_HAVE_LLVM AND NOT _sh STREQUAL "rsls_lightprobe")
        add_custom_command(
            OUTPUT ${RSLS_PROBE_DIR}/${_sh}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${RSLS_PROBE_DIR}/${_sh}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${RSLS_PROBE_DIR} COMMENT "" VERBATIM)
        list(APPEND RSLS_P9_OUTPUTS ${RSLS_PROBE_DIR}/${_sh}.slo)
    endif()
endforeach()
add_custom_target(rslshade_light_shaders DEPENDS ${RSLS_P9_OUTPUTS})
add_dependencies(rslshade_tests rslshade_light_shaders)

# T126, T127: the lights, the scenes and the light parity, against the oracle's engine
rsls_facade_executable(rslshade_test_lights test_lights.cpp)
add_dependencies(rslshade_test_lights rslshade_light_shaders rslshade_engine_oracle)
foreach(_pair "order:Shade_Lights_Order" "mixed:Shade_Lights_MixedFormats" "category:Shade_Lights_Category" "flags:Shade_Lights_NonDiffuseSpecular"
              "ambient:Shade_Lights_Ambient" "none:Shade_NoLights" "alone:Shade_LightAlone" "errors:Shade_Scene_Refusals"
              "concurrent:Shade_Scene_ConcurrentLight" "release:Shade_Scene_ReleaseWhileHeld" "lightsource:Shade_Lights_Lightsource"
              "shadow:Shade_Lights_ShadowNoTracer" "flip:Shade_Phase9_NoUnsupported" "transform:Shade_Lights_Transform"
              "twoblocks:Shade_LightAlone_TwoBlocks" "inuse:Shade_Scene_ChangeWhileInUse")
    string(REPLACE ":" ";" _p "${_pair}")
    list(GET _p 0 _mode)
    list(GET _p 1 _name)
    rsls_test(${_name} LABELS "us4;lights" TIMEOUT 600 EXECUTABLE rslshade_test_lights
        ARGS ${_mode} --probes=${RSLS_PROBE_DIR} --shipped=${RSLS_SHIPPED_SHADER_DIR} --oracle-exe=$<TARGET_FILE:rslshade_engine_oracle> --work=${RSLS_WORK_ROOT}/${_name})
endforeach()
rsls_test(Shade_EngineParity_Lights LABELS "us4;lights;parity" TIMEOUT 1800 EXECUTABLE rslshade_test_lights
    ARGS parity --probes=${RSLS_PROBE_DIR} --shipped=${RSLS_SHIPPED_SHADER_DIR} --oracle-exe=$<TARGET_FILE:rslshade_engine_oracle> --work=${RSLS_WORK_ROOT}/Shade_EngineParity_Lights)

# the named outputs
rsls_facade_executable(rslshade_test_outputs test_outputs.cpp)
add_dependencies(rslshade_test_outputs rslshade_light_shaders rslshade_engine_oracle)
foreach(_pair "values:Shade_Outputs_Values" "untouched:Shade_Outputs_Untouched" "refused:Shade_Outputs_Refused" "buffers:Shade_Outputs_Buffers")
    string(REPLACE ":" ";" _p "${_pair}")
    list(GET _p 0 _mode)
    list(GET _p 1 _name)
    rsls_test(${_name} LABELS "us4;outputs" TIMEOUT 600 EXECUTABLE rslshade_test_outputs
        ARGS ${_mode} --probes=${RSLS_PROBE_DIR} --oracle-exe=$<TARGET_FILE:rslshade_engine_oracle> --work=${RSLS_WORK_ROOT}/${_name})
endforeach()

# =====================================================================================================================================
# Phase 10 (tasks T133 to T145): failures, sessions and lifetimes (US5). T133 to T139 were written first and seen red (T140, validation.md section 26), and
# T144 removed the gating: everything below is registered unconditionally. The two probe shaders they add (rsls_probe_print: printf() and debug();
# rsls_det: random() and noise()) are compiled into the probe directory above, outside the parity corpus.
# =====================================================================================================================================
# T133, T134: the corpus, the unloadable shaders and the engine's own printing
rsls_facade_executable(rslshade_test_bad_inputs test_bad_inputs.cpp)
target_link_libraries(rslshade_test_bad_inputs PRIVATE openrendercommon) # threadSinkClean() reads the thread's diagnostic sink
add_dependencies(rslshade_test_bad_inputs rslshade_probes rslshade_shaders rslshade_light_shaders)
set(_bad_args "")
if(OPENRENDER_HAVE_LLVM)
    # the helper that makes a .slo of a future format from a good one, with the project's own LLVM (no crafted binary)
    find_package(LLVM REQUIRED CONFIG)
    llvm_map_components_to_libnames(_rsls_patch_llvm_libs core bitreader bitwriter support)
    add_executable(rslshade_slo_patch slo_patch.cpp)
    target_compile_features(rslshade_slo_patch PRIVATE cxx_std_20)
    target_include_directories(rslshade_slo_patch SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
    target_compile_definitions(rslshade_slo_patch PRIVATE ${LLVM_DEFINITIONS})
    target_link_libraries(rslshade_slo_patch PRIVATE ${_rsls_patch_llvm_libs})
    add_dependencies(rslshade_test_bad_inputs rslshade_slo_patch)
    list(APPEND _bad_args --slo-patch=$<TARGET_FILE:rslshade_slo_patch>)
endif()
# the missing shadeop module: spec 037's probe shader calls an operand of a module this library's session never has
add_dependencies(rslshade_test_bad_inputs plugin_shadeop_probe)
list(APPEND _bad_args --dso-shader=${CMAKE_BINARY_DIR}/tests/plugins/shadeop/shaders/probe.rslo)
foreach(_pair "corpus:Shade_BadInputs" "unloadable:Shade_UnloadableShaders" "streams:Shade_NoStdStreams")
    string(REPLACE ":" ";" _p "${_pair}")
    list(GET _p 0 _mode)
    list(GET _p 1 _name)
    rsls_test(${_name} LABELS "us5;failures" TIMEOUT 600 EXECUTABLE rslshade_test_bad_inputs
        ARGS ${_mode} --shaders=${RSLS_SHADER_DIR} --probes=${RSLS_PROBE_DIR} ${_bad_args})
endforeach()

# allocation failure (operator new replaced in the program: where it can be provoked)
rsls_facade_executable(rslshade_test_oom test_oom.cpp)
target_link_libraries(rslshade_test_oom PRIVATE openrendercommon)
add_dependencies(rslshade_test_oom rslshade_probes rslshade_shaders rslshade_light_shaders)
rsls_test(Shade_OutOfMemory LABELS "us5;failures" TIMEOUT 900 EXECUTABLE rslshade_test_oom
    ARGS --shaders=${RSLS_SHADER_DIR} --probes=${RSLS_PROBE_DIR})

# T135: two sessions with two hosts
rsls_facade_executable(rslshade_test_sessions test_sessions.cpp)
target_link_libraries(rslshade_test_sessions PRIVATE openrendercommon)
add_dependencies(rslshade_test_sessions rslshade_probes rslshade_shaders rslshade_light_shaders)
rsls_test(Shade_Sessions LABELS "us5;sessions" TIMEOUT 1800 EXECUTABLE rslshade_test_sessions
    ARGS compare --shaders=${RSLS_SHADER_DIR} --probes=${RSLS_PROBE_DIR} --shipped=${RSLS_SHIPPED_SHADER_DIR} --work=${RSLS_WORK_ROOT}/Shade_Sessions)
rsls_test(Shade_Sessions_Churn LABELS "us5;sessions" TIMEOUT 600 EXECUTABLE rslshade_test_sessions
    ARGS churn --shaders=${RSLS_SHADER_DIR} --probes=${RSLS_PROBE_DIR} --shipped=${RSLS_SHIPPED_SHADER_DIR})

# T136: threads
rsls_facade_executable(rslshade_test_concurrency test_concurrency.cpp)
target_link_libraries(rslshade_test_concurrency PRIVATE openrendercommon)
add_dependencies(rslshade_test_concurrency rslshade_probes rslshade_shaders rslshade_light_shaders)
foreach(_pair "eight:Shade_Concurrency" "shared:Shade_Concurrency_SharedInstance" "slots:Shade_Concurrency_Slots" "slots:Shade_Limits_Wait"
              "churn:Shade_Concurrency_SessionChurn")
    string(REPLACE ":" ";" _p "${_pair}")
    list(GET _p 0 _mode)
    list(GET _p 1 _name)
    rsls_test(${_name} LABELS "us5;concurrency" TIMEOUT 600 EXECUTABLE rslshade_test_concurrency
        ARGS ${_mode} --shaders=${RSLS_SHADER_DIR} --probes=${RSLS_PROBE_DIR})
endforeach()

# T137: lifetimes (the engine's object counters are read directly, so the program links libRIBCommon, which holds them)
rsls_facade_executable(rslshade_test_lifetimes test_lifetimes.cpp)
target_link_libraries(rslshade_test_lifetimes PRIVATE openrendercommon)
add_dependencies(rslshade_test_lifetimes rslshade_probes rslshade_shaders rslshade_light_shaders)
foreach(_pair "orders:Shade_Lifetimes" "shuffled:Shade_Lifetimes_Shuffled" "generation:Shade_Lifetimes_Generation")
    string(REPLACE ":" ";" _p "${_pair}")
    list(GET _p 0 _mode)
    list(GET _p 1 _name)
    rsls_test(${_name} LABELS "us5;lifetimes" TIMEOUT 900 EXECUTABLE rslshade_test_lifetimes
        ARGS ${_mode} --shaders=${RSLS_SHADER_DIR} --probes=${RSLS_PROBE_DIR})
endforeach()
# the leak check: macOS `leaks` over the orders run (best effort: it reports unreachable memory only); on Linux it is NOT RUN here (an ASan tree is needed).
# run_leaks.sh keeps leaks off ctest's pipe and, when leaks has not exited after 120 s, prints the processes and their samples and fails (GitHub #338)
if(APPLE)
    find_program(RSLS_LEAKS_TOOL leaks)
    if(RSLS_LEAKS_TOOL)
        rsls_test(Shade_Lifetimes_Leaks LABELS "us5;lifetimes;leaks" TIMEOUT 300
            COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run_leaks.sh 120 $<TARGET_FILE:rslshade_test_lifetimes> orders --shaders=${RSLS_SHADER_DIR} --probes=${RSLS_PROBE_DIR})
    endif()
endif()

# T141: the handle table (white box: the internal archive, api/handles.h)
rsls_executable(rslshade_test_handles test_handles.cpp)
target_compile_definitions(rslshade_test_handles PRIVATE RSLS_TEST_INTERNAL=1)
target_include_directories(rslshade_test_handles PRIVATE ${RSLS_SOURCE_DIR} ${RSLS_ENGINE_INCLUDES} ${CMAKE_SOURCE_DIR}/src/libshader/compiler/public)
target_link_libraries(rslshade_test_handles PRIVATE libRSLShade_internal libRSLCompile openrendercommon Threads::Threads ${CMAKE_DL_LIBS})
add_dependencies(rslshade_test_handles rslshade_shaders)
foreach(_mode forged nogrowth values)
    rsls_test(Shade_Handles_${_mode} LABELS "us5;handles" TIMEOUT 600 EXECUTABLE rslshade_test_handles ARGS ${_mode} --shaders=${RSLS_SHADER_DIR})
endforeach()

# E12: the engine-text sink of common/diagnostics (the renderer's output is what it was; the process sink is never asked)
rsls_facade_executable(rslshade_test_engine_text test_engine_text.cpp)
target_link_libraries(rslshade_test_engine_text PRIVATE openrendercommon)
foreach(_mode nosink taken declined processsink)
    rsls_test(Shade_EngineText_${_mode} LABELS "us5;enginetext" TIMEOUT 60 EXECUTABLE rslshade_test_engine_text ARGS ${_mode})
endforeach()

# T138: determinism
rsls_facade_executable(rslshade_test_determinism test_determinism.cpp)
target_link_libraries(rslshade_test_determinism PRIVATE openrendercommon)
add_dependencies(rslshade_test_determinism rslshade_probes)
rsls_test(Shade_Determinism LABELS "us5;determinism" TIMEOUT 600 EXECUTABLE rslshade_test_determinism ARGS --probes=${RSLS_PROBE_DIR})

# T139: the RTTI boundary, and the scan of the facade's own sources with its mutation run
rsls_facade_executable(rslshade_test_rtti_boundary test_rtti_boundary.cpp)
target_link_libraries(rslshade_test_rtti_boundary PRIVATE openrendercommon)
add_dependencies(rslshade_test_rtti_boundary rslshade_probes rslshade_shaders rslshade_light_shaders)
rsls_test(Shade_RttiBoundary LABELS "us5;rtti" TIMEOUT 300 EXECUTABLE rslshade_test_rtti_boundary
    ARGS --shaders=${RSLS_SHADER_DIR} --probes=${RSLS_PROBE_DIR})
rsls_test(Shade_RttiBoundary_Scan LABELS "us5;rtti;guard" TIMEOUT 60
    COMMAND ${CMAKE_COMMAND} -DDIR=${RSLS_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_rtti_scan.cmake)
rsls_test(Shade_RttiBoundary_ScanMutation LABELS "us5;rtti;guard" TIMEOUT 60
    COMMAND ${CMAKE_COMMAND} -DDIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/rtti_mutated -DEXPECT_HIT=ON -P ${CMAKE_CURRENT_SOURCE_DIR}/check_rtti_scan.cmake)


if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(RSLC_PACKAGE_JOBS 4)
else()
    set(RSLC_PACKAGE_JOBS 2)
endif()
option(OPENRENDER_RSLSHADE_PACKAGE_TEST "Spec 052: register Shade_PackageConsumerFHS (opt-in; builds and installs a second tree)" OFF)

# ---- T146 to T148: the consumer, and its in-tree reference ------------------------------------------------------------------------------------------------
# The same two sources built against THIS tree (the build directory's libraries and the source tree's public headers) give the reference the package test compares
# the installed run with: what a consumer of the package prints equals what the in-tree library prints (SC-001). T153 installed the library and T154 removed the
# gating: everything below is registered unconditionally.
# The free disk space the package run needs before it starts: twice what one run was measured to use, plus 2 GB, never under 4 GB on macOS or 3 GB on Linux
# (where /home must keep 2 GB free); validation.md section 29 has the measurement. The opposite-layout (FHS) run builds a second tree: its own floor.
if(APPLE)
    set(RSLS_PACKAGE_MIN_FREE_GB 4) # provisional until the macOS run is measured (validation.md section 29)
else()
    set(RSLS_PACKAGE_MIN_FREE_GB 3) # measured: the DESTDIR holds 74 MB, 2 x 0.07 + 2 = 2.2 GB, raised to the Linux floor of 3 GB
endif()
# the opposite-layout run builds a second tree: measured on Linux (Shade_PackageConsumerFHS, 864 s) it used 333,314 kB under its work directory, DESTDIR included,
# so 2 x 0.33 + 2 = 2.7 GB, raised to the Linux floor of 3 GB. NOT measured on macOS (the run was made once, T155): the floor there is 2 x 1.3 GB (the size of
# this tree's own build directory, an upper bound of a second tree of the same sources) + 2 GB, rounded up to 5 GB.
if(APPLE)
    set(RSLS_PACKAGE_FHS_MIN_FREE_GB 5)
else()
    set(RSLS_PACKAGE_FHS_MIN_FREE_GB 3)
endif()
foreach(_lang c cpp)
    add_executable(rslshade_consume_intree_${_lang} consumer/consume.${_lang})
    target_compile_features(rslshade_consume_intree_${_lang} PRIVATE cxx_std_20)
    target_include_directories(rslshade_consume_intree_${_lang} PRIVATE ${RSLS_PUBLIC_DIR} ${CMAKE_SOURCE_DIR}/src/libshader/compiler/public ${RSLS_ORPLUGIN_DIR})
    target_link_libraries(rslshade_consume_intree_${_lang} PRIVATE libRSLShade libRSLCompile)
endforeach()
set(RSLS_PACKAGE_ARGS
    -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
    -DBUILD_DIR=${CMAKE_BINARY_DIR}
    -DCONSUMER_DIR=${CMAKE_CURRENT_SOURCE_DIR}/consumer
    -DINTREE_C=$<TARGET_FILE:rslshade_consume_intree_c>
    -DINTREE_CPP=$<TARGET_FILE:rslshade_consume_intree_cpp>
    -DINSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
    -DHAVE_LLVM=$<BOOL:${OPENRENDER_HAVE_LLVM}>
    -DJOBS=${RSLC_PACKAGE_JOBS}
    -DMIN_FREE_GB=${RSLS_PACKAGE_MIN_FREE_GB})
if(CMAKE_GENERATOR)
    list(APPEND RSLS_PACKAGE_ARGS "-DGENERATOR=${CMAKE_GENERATOR}")
endif()
rsls_test(Shade_PackageConsumer LABELS "package" TIMEOUT 1200
    COMMAND ${CMAKE_COMMAND} -DMODE=everyday ${RSLS_PACKAGE_ARGS} -DWORK_DIR=${RSLS_WORK_ROOT}/Shade_PackageConsumer/run
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_package_consumer.cmake)
set_tests_properties(Shade_PackageConsumer PROPERTIES RESOURCE_LOCK or052-package) # the install of the build tree runs one at a time
# the mutation runs: each must FAIL FOR ITS OWN REASON (the runner's own message names it), never because something else is wrong: the test passes only when
# the output says so (PASS_REGULAR_EXPRESSION replaces the exit code), so a base that is red for another reason makes the mutation tests red too
set(_mut_empty_libdir_text "the consumer did not configure.*libRSLShade")
set(_mut_wrong_header_text "consumer-build failed.*RSLShade\\.h")
foreach(_mut empty-libdir wrong-header)
    string(REPLACE "-" "" _mutname ${_mut})
    string(REPLACE "-" "_" _muttext ${_mut})
    rsls_test(Shade_PackageConsumer_Mutation_${_mutname} LABELS "package" TIMEOUT 1200
        COMMAND ${CMAKE_COMMAND} -DMODE=everyday ${RSLS_PACKAGE_ARGS} -DMUTATE=${_mut} -DDESTDIR_NAME=or052-install-${_mutname} -DWORK_DIR=${RSLS_WORK_ROOT}/Shade_PackageConsumer_Mutation_${_mutname}/run
                -P ${CMAKE_CURRENT_SOURCE_DIR}/run_package_consumer.cmake)
    set_tests_properties(Shade_PackageConsumer_Mutation_${_mutname} PROPERTIES RESOURCE_LOCK or052-package PASS_REGULAR_EXPRESSION "${_mut_${_muttext}_text}")
endforeach()
if(OPENRENDER_RSLSHADE_PACKAGE_TEST)
    rsls_test(Shade_PackageConsumerFHS LABELS "rslshade-package" TIMEOUT 14400
        COMMAND ${CMAKE_COMMAND} -DMODE=opposite ${RSLS_PACKAGE_ARGS} -DMIN_FREE_GB=${RSLS_PACKAGE_FHS_MIN_FREE_GB} -DWORK_DIR=${CMAKE_BINARY_DIR}/or052-package-fhs
                -P ${CMAKE_CURRENT_SOURCE_DIR}/run_package_consumer.cmake)
endif()


# =====================================================================================================================================
# Phase 12 (tasks T157 to T162): the documents. T157 was written first and seen red (T157a, validation.md section 30); T161 removed the gating: both are registered unconditionally.
#   Shade_DocPaths            the guide (DEVNOTES_DETAILS/SHADING_LIBRARY.md) and the project documents agree with the header and the contract and say what the
#                             contract says and nothing more (check_doc_paths.cmake); red until the documents exist
#   Shade_DocPaths_Mutation   the check goes green on a scratch guide composed from the header and the contract and red, for its own reason, on each of 19 mutations
#                             (run_doc_paths_mutation.cmake); it does not read the real guide, so it is green already
# =====================================================================================================================================
set(RSLS_DOC_ARGS -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -DHEADER=${RSLS_PUBLIC_DIR}/RSLShade.h -DCONTRACTS=${CMAKE_SOURCE_DIR}/specs/052-shading-runtime-library/contracts)
rsls_test(Shade_DocPaths LABELS "docs" TIMEOUT 120
    COMMAND ${CMAKE_COMMAND} ${RSLS_DOC_ARGS} -DMODE=all -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths.cmake)
rsls_test(Shade_DocPaths_Mutation LABELS "docs" TIMEOUT 600
    COMMAND ${CMAKE_COMMAND} ${RSLS_DOC_ARGS} -DCHECK=${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths.cmake -DWORK=${RSLS_WORK_ROOT}/Shade_DocPaths_Mutation/run
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_doc_paths_mutation.cmake)

