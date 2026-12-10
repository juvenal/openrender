# Graphics State tests (spec 025, graphics-state-handles). Every add_test()
# here carries the "state" label, so `ctest -L state` selects them all.

# FR-025 / SC-010: lights keep RIB order across an attribute push, a
# copy-on-write clone and a ResourceRestore. Links the renderer (it drives the
# Ri calls), so it is not one of the State-only tests.
add_executable(test_state_light_order test_light_order.cpp)
target_link_libraries(test_state_light_order PRIVATE openrender_common_flags ribRender libshader_shading openrendercommon)
target_include_directories(test_state_light_order PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_BINARY_DIR}
)
target_compile_features(test_state_light_order PRIVATE cxx_std_20)
add_test(NAME State_LightOrder COMMAND test_state_light_order)
set_tests_properties(State_LightOrder PROPERTIES
    TIMEOUT 60
    LABELS "state"
    ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR}"
)

# GitHub #235: SolidBegin-End saves and restores the attributes (RISpec 3.2 section 4).
add_executable(test_state_solid_scope test_solid_scope.cpp)
target_link_libraries(test_state_solid_scope PRIVATE openrender_common_flags ribRender libshader_shading openrendercommon)
target_include_directories(test_state_solid_scope PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_BINARY_DIR}
)
target_compile_features(test_state_solid_scope PRIVATE cxx_std_20)
add_test(NAME State_SolidScope COMMAND test_state_solid_scope)
set_tests_properties(State_SolidScope PROPERTIES
    TIMEOUT 60
    LABELS "state"
    ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR}"
)

# ---------------------------------------------------------------------------
# State-only scaffolding (research R11; precedent tests/framebuffer/CMakeLists.txt).
#
# The State-only tests compile the State sources (src/ri/state/*.cpp) directly into
# a test library on a deliberately NARROW include path and link only openrendercommon,
# so they prove Graphics State depends on infrastructure and on itself alone:
#   - a bare #include "shader.h", "photonMap.h", "dsply.h" or "blobbyField.h" in State
#     must fail to compile here, and an undefined reference into any other domain
#     must fail to link;
#   - a domain-qualified spelling such as "display/dsply.h" still resolves through
#     src/, so it is caught by the architecture check and the SC-003 grep, not by
#     this test.
#
# Why this is behind an option (OFF while the State sources could not be built this way,
# ON since task T050): archcheck's loadMakefiles walks every DependInfo.cmake in the build
# tree, EXCLUDE_FROM_ALL targets included, and exits 2 "incomplete build tree" when
# an in-scope object (any source under src/) is missing. The library below compiles
# src/ri/state/*.cpp, so it must either be built or not exist. It is part of `all` now
# that it compiles, so archcheck finds every object; with the option OFF none of it is
# defined and `ctest -L architecture` sees only the production units.
# ---------------------------------------------------------------------------
option(OPENRENDER_STATE_ONLY_TESTS "Build the State-only isolation tests" ON)

# The camera and motion State-only tests (spec 028, research R16). The two State sources they need,
# frameParams.cpp and camera.cpp, are compiled a second time into state_only_sources behind this option,
# for the same archcheck reason as above: an in-scope object missing from the build tree is an
# "incomplete build tree", so the library must either build them or not exist. ON since task T045 (the
# foundation phase created the sources); the dependency makes it OFF whenever
# OPENRENDER_STATE_ONLY_TESTS is OFF, so no configuration needs a FATAL_ERROR.
include(CMakeDependentOption)
cmake_dependent_option(OPENRENDER_CAMERA_MOTION_ONLY_TESTS "Build the camera and motion State-only tests" ON
                       "OPENRENDER_STATE_ONLY_TESTS" OFF)

if(OPENRENDER_STATE_ONLY_TESTS)
    # A test-only staging directory holding a copy of ri_config.h. src/ri/core itself
    # is NOT on the include path: it also holds the Shading shims shader.h and shading.h.
    set(STATE_ONLY_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/state_only_include)
    configure_file(${CMAKE_SOURCE_DIR}/src/ri/core/ri_config.h
                   ${STATE_ONLY_INCLUDE_DIR}/ri_config.h COPYONLY)

    add_library(state_only_sources STATIC
        ${CMAKE_SOURCE_DIR}/src/ri/state/attributes.cpp
        ${CMAKE_SOURCE_DIR}/src/ri/state/channelRegistry.cpp
        ${CMAKE_SOURCE_DIR}/src/ri/state/options.cpp
        ${CMAKE_SOURCE_DIR}/src/ri/state/pl.cpp
        ${CMAKE_SOURCE_DIR}/src/ri/state/xform.cpp
        ${CMAKE_SOURCE_DIR}/src/ri/state/displayChannel.cpp
        ${CMAKE_SOURCE_DIR}/src/ri/state/variableLookup.cpp
        ${CMAKE_SOURCE_DIR}/src/ri/state/shaderParameterHooks.cpp
    )
    if(OPENRENDER_CAMERA_MOTION_ONLY_TESTS)
        # CRay (Infra), staged like ri_config.h so Motion_Isolation can include it without putting
        # src/ri/core (which holds the Shading shims shader.h and shading.h) on the path.
        configure_file(${CMAKE_SOURCE_DIR}/src/ri/core/ray.h
                       ${STATE_ONLY_INCLUDE_DIR}/ray.h COPYONLY)
        # The two State units of the camera layer, compiled a second time into the narrow library
        target_sources(state_only_sources PRIVATE
            ${CMAKE_SOURCE_DIR}/src/ri/state/frameParams.cpp
            ${CMAKE_SOURCE_DIR}/src/ri/state/camera.cpp)
    endif()
    target_link_libraries(state_only_sources PUBLIC openrender_common_flags openrendercommon)
    target_compile_features(state_only_sources PUBLIC cxx_std_20)
    target_include_directories(state_only_sources PUBLIC
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/src/ri/state
        ${CMAKE_BINARY_DIR}
        ${STATE_ONLY_INCLUDE_DIR}
    )

    # add_state_only_test(NAME EXE SOURCES... [ENABLED]): an executable linking state_only_sources.
    # Until the phase that provides its API enables it, the executable is EXCLUDE_FROM_ALL and
    # the test DISABLED; its red state is a build failure of the executable.
    function(add_state_only_test NAME EXE)
        cmake_parse_arguments(ARG "ENABLED" "" "" ${ARGN})
        if(ARG_ENABLED)
            add_executable(${EXE} ${ARG_UNPARSED_ARGUMENTS})
        else()
            add_executable(${EXE} EXCLUDE_FROM_ALL ${ARG_UNPARSED_ARGUMENTS})
        endif()
        target_link_libraries(${EXE} PRIVATE state_only_sources)
        target_compile_features(${EXE} PRIVATE cxx_std_20)
        add_test(NAME ${NAME} COMMAND ${EXE})
        set_tests_properties(${NAME} PROPERTIES LABELS "state" TIMEOUT 60)
        if(NOT ARG_ENABLED)
            set_tests_properties(${NAME} PROPERTIES DISABLED TRUE)
        endif()
    endfunction()

    # The tests (spec 025, tasks T009-T012 and T014). Each phase enables its own:
    #   State_Isolation          handles and reference counts (US1)
    #   State_LastBound          the last-bound record and the bxdf slot (US3)
    #   State_PatternTable       the scoped pattern-node table (US4)
    #   State_ChannelRegistry    the AOV/channel registry (US5)
    #   State_LightOrderRestore  direct restore()/copy order (FR-025), enabled in Phase 7
    add_state_only_test(State_Isolation test_state_isolation test_state_isolation.cpp ENABLED)
    add_state_only_test(State_LastBound test_state_last_bound test_state_last_bound.cpp ENABLED)
    add_state_only_test(State_PatternTable test_state_pattern_table test_state_pattern_table.cpp ENABLED)
    add_state_only_test(State_ChannelRegistry test_state_channel_registry test_state_channel_registry.cpp ENABLED)
    add_state_only_test(State_LightOrderRestore test_state_light_restore test_state_light_restore.cpp ENABLED)
    # Spec 060, Phase 7 (T105): the time globals a block's shaders name, through the hook's third member
    add_state_only_test(State_TimeGlobalsHook test_state_time_globals test_state_time_globals.cpp ENABLED)
endif()

# State_VocabularyConsistency (FR-008/FR-009, SC-007) is a Consumer: it includes
# stateVocabulary.h, dsply.h and blobbyField.h, so it uses the normal include path and
# is always defined. Enabled since the vocabulary phase (task T050) created the header.
add_executable(test_state_vocabulary test_state_vocabulary.cpp)
target_link_libraries(test_state_vocabulary PRIVATE openrender_common_flags openrendercommon)
target_include_directories(test_state_vocabulary PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/ri/state
    ${CMAKE_SOURCE_DIR}/src/display
    ${CMAKE_SOURCE_DIR}/src/ri/geometry
    ${CMAKE_BINARY_DIR}
)
target_compile_features(test_state_vocabulary PRIVATE cxx_std_20)
add_test(NAME State_VocabularyConsistency COMMAND test_state_vocabulary)
set_tests_properties(State_VocabularyConsistency PROPERTIES LABELS "state" TIMEOUT 60)

# GitHub #295: RiEnd releases the world's default surface before its end-of-session check. The test's own shader backend supplies the default
# surface and its instance records whether the shading system still existed when it died. One session per process, so each case is its own test.
add_executable(test_state_session_release test_session_release.cpp)
target_link_libraries(test_state_session_release PRIVATE openrender_common_flags ribRender libshader_shading openrendercommon)
target_include_directories(test_state_session_release PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/ri
    ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state
    ${CMAKE_SOURCE_DIR}/src/ri/render
    ${CMAKE_SOURCE_DIR}/src/libshader/shading
    ${CMAKE_BINARY_DIR}
)
target_compile_features(test_state_session_release PRIVATE cxx_std_20)
foreach(_case plain no_world two_frames user_surface bxdf)
    add_test(NAME State_SessionRelease_${_case} COMMAND test_state_session_release ${_case})
    set_tests_properties(State_SessionRelease_${_case} PROPERTIES
        TIMEOUT 60
        LABELS "state"
        ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR}"
    )
endforeach()
