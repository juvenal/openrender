# Spec 042 (direct integrator): the direct tests. Label `direct` on every test here (ctest -L '^direct$'), plus the part label a test names
# (direct_matrix, direct_d20, direct_mis, direct_parity) and the suite labels it shares with the older suites (shading_parity, closures,
# determinism, determinism-sweep). Names as in specs/042-direct-integrator/contracts/tests.md.
#
# Red-first convention (tasks.md "Conventions"), kept as specs 035, 041 and 057 kept it: a test that cannot compile yet, or that fails until
# its code lands, is registered with the RED keyword of direct_test()/direct_executable()/direct_ctest(), which defines it ONLY when the option
# below is ON (default OFF), so the tree stays buildable and green at every checkpoint. Its red evidence is the build failure (or the failing
# run) of that target with the option ON: reconfigure the same build tree with -DOPENRENDER_042_RED_TESTS=ON, build the new targets, run them,
# then reconfigure with OFF. The last test task of a phase removes that phase's RED keywords. The option is ON only in a red-evidence configure,
# never at a checkpoint.
#
# The cost runs (label direct-cost only, tasks.md T093) are registered only when the tree is configured with -DOPENRENDER_042_COST_TESTS=ON
# (default OFF, the way OPENRENDER_RSLCOMPILE_PACKAGE_TEST guards an opt-in suite), so no everyday, determinism or sweep command ever runs them.
#
# Every test runs in its own working directory (build/tests/direct/work/<ctest name>). Scratch files go through ScopedTempDir
# (tests/support/scopedTempDir.h) or that directory: no source under tests/direct names mkdtemp, mkstemp or a "/tmp path (TestTmp_NoRawTmp).
# The test shaders live in tests/direct/shaders and are build steps here: nothing is added to shaders/ or tests/shaders/probes/, so the
# 138-shader checks do not move (GitHub #290; spec 034 O-4's rule).

option(OPENRENDER_042_RED_TESTS "Spec 042: configure the direct tests that are red until their phase (build failures are their red evidence)" OFF)
option(OPENRENDER_042_COST_TESTS "Spec 042: configure the opt-in cost runs (label direct-cost; the gate runs and the SC-010 cost task only)" OFF)

set(DR_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/include ${CMAKE_SOURCE_DIR}/src/libshader/lights ${CMAKE_SOURCE_DIR}/src/libshader/closures
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_SOURCE_DIR}/src/common ${CMAKE_SOURCE_DIR}/tests
    # spec 041's Monte Carlo helper (mcStats.h) and harness are used as they are, never copied or edited
    ${CMAKE_SOURCE_DIR}/tests/lights
    # the in-process session tests include renderer-core, state and hider headers as tests/closures and tests/lights do
    ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render
    ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry
    ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core
    ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_CURRENT_SOURCE_DIR})
set(DR_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${DR_SHADER_DIR})
# A test that renders sets SHADERS to the shipped build directory, then the probes (OPENRENDER_TEST_SHADERPATH), then this suite's directory
set(DR_SHADERPATH "${OPENRENDER_TEST_SHADERPATH}:${DR_SHADER_DIR}")

# The harness: a static library every test executable links, built unconditionally (never behind the red guard), so a test links it whether or
# not its own registration is guarded. It adds the direct tests' own helpers to spec 041's light_harness (session, recorder, checks, the
# per-hider and -t:N selection), which it links.
add_library(direct_harness STATIC directHarness.cpp)
target_compile_features(direct_harness PUBLIC cxx_std_20)
target_include_directories(direct_harness PUBLIC ${DR_INCLUDES})
target_link_libraries(direct_harness PUBLIC light_harness openrender_common_flags ribRender libRSLRuntime openrendercommon)
# the tests that read a header, a source or a scene (the site list, the version history) find the tree through this
target_compile_definitions(direct_harness PUBLIC DR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# direct_executable(<target> [RED] <source>...): an executable that links the harness; with RED it exists only when OPENRENDER_042_RED_TESTS is ON
function(direct_executable target)
    cmake_parse_arguments(ARG "RED" "" "SOURCES" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_042_RED_TESTS)
        return()
    endif()
    add_executable(${target} ${ARG_SOURCES} ${ARG_UNPARSED_ARGUMENTS})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_link_libraries(${target} PRIVATE direct_harness)
    add_dependencies(${target} direct_shaders openrender_shaders)
endfunction()

# direct_ctest(<ctest name> <executable> [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): registers one ctest entry of an executable. Every test
# carries `direct`; LABELS adds the part and suite labels.
function(direct_ctest name exe)
    cmake_parse_arguments(ARG "RED" "TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_042_RED_TESTS)
        return()
    endif()
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "direct;${ARG_LABELS}"
        ENVIRONMENT "SHADERS=${DR_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
endfunction()

# direct_test(<ctest name> SOURCES <source>... [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): one executable (test_<ctest name>) and one test
function(direct_test name)
    cmake_parse_arguments(ARG "RED" "TIMEOUT" "SOURCES;LABELS;ARGS" ${ARGN})
    set(red "")
    if(ARG_RED)
        set(red RED)
    endif()
    direct_executable(test_${name} ${red} SOURCES ${ARG_SOURCES})
    if(ARG_TIMEOUT)
        direct_ctest(${name} test_${name} ${red} TIMEOUT ${ARG_TIMEOUT} LABELS ${ARG_LABELS} ARGS ${ARG_ARGS})
    else()
        direct_ctest(${name} test_${name} ${red} LABELS ${ARG_LABELS} ARGS ${ARG_ARGS})
    endif()
endfunction()

# direct_scene_test(<ctest name> SCENE <rib file under tests/direct> [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): runs orender (from its build
# directory, as the visual tests do) on a scene of this suite, with the shader path above; the test's own script or a later argument checks the image
function(direct_scene_test name)
    cmake_parse_arguments(ARG "RED" "SCENE;TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_042_RED_TESTS)
        return()
    endif()
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND $<TARGET_FILE:orender> ${ARG_ARGS} ${CMAKE_CURRENT_SOURCE_DIR}/${ARG_SCENE} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "direct;${ARG_LABELS}"
        ENVIRONMENT "SHADERS=${DR_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
endfunction()

# dr_shader(<name>): compiles tests/direct/shaders/<name>.sl into ${DR_SHADER_DIR}: <name>.rslo always, <name>.slo with the JIT (as lt_shader of
# tests/lights does). Collected in the direct_shaders target.
set_property(GLOBAL PROPERTY DR_SHADER_OUTPUTS "")
function(dr_shader name)
    set(sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.sl)
    set(outs ${DR_SHADER_DIR}/${name}.rslo)
    add_custom_command(
        OUTPUT ${DR_SHADER_DIR}/${name}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${DR_SHADER_DIR}/${name}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${DR_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${DR_SHADER_DIR}/${name}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${DR_SHADER_DIR}/${name}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${DR_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND outs ${DR_SHADER_DIR}/${name}.slo)
    endif()
    set_property(GLOBAL APPEND PROPERTY DR_SHADER_OUTPUTS ${outs})
endfunction()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 1: the infrastructure (the harness, the Monte Carlo seed driver, the scene generator's output directory, the first shader) and the
# sample sites. The directories matrix/, parity/ and scenes/ hold what the later phases generate (specs/042-direct-integrator/tools/gen_scenes.py).
# ---------------------------------------------------------------------------------------------------------------------------------

dr_shader(dr_receiver)

# The test-local shaders: one target the executables depend on
get_property(DR_SHADER_OUTPUTS GLOBAL PROPERTY DR_SHADER_OUTPUTS)
add_custom_target(direct_shaders DEPENDS ${DR_SHADER_OUTPUTS})

# Direct_SamplingSites (registered unconditionally since T025): the four sites 0xFF50 to 0xFF53 of sampling.h and its comment list (spec 042 owns 0xFF50-0xFF5F, spec 062 0xFF40-0xFF4F)
direct_test(Direct_SamplingSites SOURCES test_sampling_sites.cpp LABELS common)
