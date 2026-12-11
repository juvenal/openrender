# Spec 041 (light service): the light_service tests. Label `light_service` on every test here (ctest -L light_service), plus the
# suite label a test names (common, shading, shading_parity, determinism). Names as in specs/041-light-service/contracts/tests.md.
#
# Red-first convention (tasks.md "Conventions"), kept as specs 035 and 057 kept it: a test that cannot compile yet, or that fails until
# its code lands, is registered with the RED keyword of light_test()/light_executable(), which defines it ONLY when the option below
# is ON (default OFF), so the tree stays buildable and green at every checkpoint. Its red evidence is the build failure (or the failing
# run) of that target with the option ON: reconfigure the same build tree with -DOPENRENDER_041_RED_TESTS=ON, build the new targets,
# run them, then reconfigure with OFF. The task that makes a test green removes its RED keyword. The option is ON only in a red-evidence
# configure, never at a checkpoint.
#
# Every test runs in its own working directory (build/tests/lights/work/<ctest name>). Scratch files go through ScopedTempDir
# (tests/support/scopedTempDir.h) or that directory: no source under tests/lights names mkdtemp, mkstemp or a "/tmp path (TestTmp_NoRawTmp).
# The test shaders live in tests/lights/shaders and are build steps here: nothing is added to shaders/ or tests/shaders/probes/, so the
# 138-shader checks do not move (GitHub #290; spec 034 O-4's rule).

option(OPENRENDER_041_RED_TESTS "Spec 041: configure the light_service tests that are red until their phase (build failures are their red evidence)" OFF)

set(LT_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/include ${CMAKE_SOURCE_DIR}/src/libshader/lights ${CMAKE_SOURCE_DIR}/src/libshader/closures
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_SOURCE_DIR}/src/common ${CMAKE_SOURCE_DIR}/tests
    # the in-process session tests include renderer-core, state and hider headers as tests/closures and tests/arealight do
    ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render
    ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry
    ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core
    ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_CURRENT_SOURCE_DIR})
set(LT_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${LT_SHADER_DIR})
# A test that renders sets SHADERS to the shipped build directory, then the probes (OPENRENDER_TEST_SHADERPATH), then this suite's directory
set(LT_SHADERPATH "${OPENRENDER_TEST_SHADERPATH}:${LT_SHADER_DIR}")

find_program(LT_PYTHON NAMES python3 python)

# The harness: a static library every test executable links, built unconditionally (never behind the red guard), so a test links it
# whether or not its own registration is guarded.
add_library(light_harness STATIC lightHarness.cpp)
target_compile_features(light_harness PUBLIC cxx_std_20)
target_include_directories(light_harness PUBLIC ${LT_INCLUDES})
target_link_libraries(light_harness PUBLIC openrender_common_flags ribRender libRSLRuntime openrendercommon)
# the tests that read a header or a source (the version history, the site list) find the tree through this
target_compile_definitions(light_harness PUBLIC LT_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# light_executable(<target> [RED] <source>...): an executable that links the harness; with RED it exists only when OPENRENDER_041_RED_TESTS is ON
function(light_executable target)
    cmake_parse_arguments(ARG "RED" "" "SOURCES" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_041_RED_TESTS)
        return()
    endif()
    add_executable(${target} ${ARG_SOURCES} ${ARG_UNPARSED_ARGUMENTS})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_link_libraries(${target} PRIVATE light_harness)
    add_dependencies(${target} lights_shaders openrender_shaders)
endfunction()

# light_ctest(<ctest name> <executable> [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): registers one ctest entry of an executable
function(light_ctest name exe)
    cmake_parse_arguments(ARG "RED" "TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_041_RED_TESTS)
        return()
    endif()
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "light_service;${ARG_LABELS}"
        ENVIRONMENT "SHADERS=${LT_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
endfunction()

# light_test(<ctest name> SOURCES <source>... [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): one executable (test_<ctest name>) and one test
function(light_test name)
    cmake_parse_arguments(ARG "RED" "TIMEOUT" "SOURCES;LABELS;ARGS" ${ARGN})
    set(red "")
    if(ARG_RED)
        set(red RED)
    endif()
    light_executable(test_${name} ${red} SOURCES ${ARG_SOURCES})
    if(ARG_TIMEOUT)
        light_ctest(${name} test_${name} ${red} TIMEOUT ${ARG_TIMEOUT} LABELS ${ARG_LABELS} ARGS ${ARG_ARGS})
    else()
        light_ctest(${name} test_${name} ${red} LABELS ${ARG_LABELS} ARGS ${ARG_ARGS})
    endif()
endfunction()

# lt_shader(<name>): compiles tests/lights/shaders/<name>.sl into ${LT_SHADER_DIR}: <name>.rslo always, <name>.slo with the JIT (as
# cl_shader of tests/closures does). Collected in the lights_shaders target.
set_property(GLOBAL PROPERTY LT_SHADER_OUTPUTS "")
function(lt_shader name)
    set(sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.sl)
    set(outs ${LT_SHADER_DIR}/${name}.rslo)
    add_custom_command(
        OUTPUT ${LT_SHADER_DIR}/${name}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${LT_SHADER_DIR}/${name}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${LT_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${LT_SHADER_DIR}/${name}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${LT_SHADER_DIR}/${name}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${LT_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND outs ${LT_SHADER_DIR}/${name}.slo)
    endif()
    set_property(GLOBAL APPEND PROPERTY LT_SHADER_OUTPUTS ${outs})
endfunction()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 2: the infrastructure only (the harness, the Monte Carlo helper, the scene generator, the first shader). No test is registered yet.
# ---------------------------------------------------------------------------------------------------------------------------------

lt_shader(lt_receiver)

# The test-local shaders: one target the executables depend on
get_property(LT_SHADER_OUTPUTS GLOBAL PROPERTY LT_SHADER_OUTPUTS)
add_custom_target(lights_shaders DEPENDS ${LT_SHADER_OUTPUTS})

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 3 (US8, FR-006, FR-007, FR-013, FR-022, FR-023): the interface, the registry, the sites and the keys. Written red first (their red evidence is
# in validation.md "Phase 3": each target failed to build on its first missing header); T034 moved them out of the red guard, so they are registered
# unconditionally now.
# ---------------------------------------------------------------------------------------------------------------------------------

# LightRegistry_*: one program, one section per process (a registry nobody else touched). light_registry_testkind.cpp defines a kind outside the core.
light_executable(test_light_registry SOURCES test_light_registry.cpp light_registry_testkind.cpp)
foreach(section Builtins NewerMinor WrongMajor SmallTable Collision AliasCollision TestKind Rsl2Refuses)
    light_ctest(LightRegistry_${section} test_light_registry LABELS shading ARGS ${section})
endforeach()

# LightAbi_Layout: lightAbi.h as strict C17 (light_layout_c17.c) and as C++20
set_source_files_properties(light_layout_c17.c PROPERTIES COMPILE_OPTIONS "-std=c17;-Wall;-Wextra;-Wpedantic;-Werror")
light_test(LightAbi_Layout SOURCES test_light_abi_layout.cpp light_layout_c17.c LABELS shading)

# LightService_SamplingSites and LightService_SubpathKeys: the call sites of sampling.h and the keyed helpers of lightKeys.h
light_executable(test_light_sites SOURCES test_light_sites.cpp)
light_ctest(LightService_SamplingSites test_light_sites LABELS common ARGS Sites)
light_ctest(LightService_SubpathKeys test_light_sites LABELS common ARGS SubpathKeys)

# LightService_NoServicesStep: green on arrival (kRendererServicesVersion is 2.9.0); its evidence is the mutation of tasks.md T035
light_test(LightService_NoServicesStep SOURCES test_light_no_services_step.cpp LABELS shading)

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 4 (US1, US4 analytic part; FR-009, FR-010, FR-012, SC-001, SC-002, SC-005): the six analytic kinds, direct and emission, no renderer. Registered with
# until T048 moves them out of the guard: they build against the stubs of Phase 3 and fail by assertion until the math of tasks.md Phase 4 is written.
# ---------------------------------------------------------------------------------------------------------------------------------
set(LT_KIND_TIMEOUT 300)

light_executable(test_kind_rect SOURCES test_kind_rect.cpp)
foreach(section Irradiance PdfIntegral PdfAgreement Behind Degenerate Parallelogram)
    light_ctest(LightKind_Rect_${section} test_kind_rect TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${section})
endforeach()

light_executable(test_kind_sphere SOURCES test_kind_sphere.cpp)
foreach(section OutsideIrradiance Inside PdfIntegral PdfAgreement ZeroRadius)
    light_ctest(LightKind_Sphere_${section} test_kind_sphere TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${section})
endforeach()

light_executable(test_kind_environment SOURCES test_kind_environment.cpp)
foreach(section Irradiance PdfIntegral Distance)
    light_ctest(LightKind_Environment_${section} test_kind_environment TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${section})
endforeach()

light_executable(test_kind_delta SOURCES test_kind_delta.cpp)
foreach(kind Point Spot Distant)
    light_ctest(LightKind_${kind}_ClosedForm test_kind_delta TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${kind})
endforeach()

light_executable(test_kind_emission_power SOURCES test_kind_emission_power.cpp)
foreach(kind Point Spot Distant Rect Sphere Environment)
    light_ctest(LightKind_${kind}_EmittedPower test_kind_emission_power TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${kind})
endforeach()

# LightKind_Params: light-abi.md rule 5 (unknown parameter, wrong type, wrong count, out of range) for the six analytic kinds
light_test(LightKind_Params SOURCES test_kind_params.cpp TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading)
