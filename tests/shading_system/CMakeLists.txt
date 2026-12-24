# Spec 033: the shading system's tests (tests/shading_system). Phase 1 holds only the loading benchmark program of
# research R12: it is not a ctest test, tools/timing_loading.sh runs it through cpujob. The tests of Phase 2 were
# written red first and are registered here unconditionally.

add_executable(bench_shader_load bench_load.cpp)
target_compile_features(bench_shader_load PRIVATE cxx_std_20)
target_include_directories(bench_shader_load PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/libshader/shading
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri
    ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_BINARY_DIR})
target_link_libraries(bench_shader_load PRIVATE openrender_common_flags ribRender libshader_shading openrendercommon)

# The same program through ShadingSystem::find() (Phase 9, tools/timing_loading.sh's second in-process figure)
add_executable(bench_shader_load_system bench_load.cpp)
target_compile_features(bench_shader_load_system PRIVATE cxx_std_20)
target_compile_definitions(bench_shader_load_system PRIVATE OR033_BENCH_USE_SHADING_SYSTEM)
target_include_directories(bench_shader_load_system PRIVATE
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/libshader/shading
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri
    ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_BINARY_DIR})
target_link_libraries(bench_shader_load_system PRIVATE openrender_common_flags ribRender libshader_shading openrendercommon)

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 2 (spec 033): the new tests, written red first (DEP-2); each is its own executable and each is registered unconditionally now.
# History: every one was red for the
# reason in tasks.md T026: shadingSystem.h, shaderBackend.h, shaderGroup.h, shaderPayload.h and ShaderMetadata.h do not exist, or
# EMatrixPhase, MatrixRequest::phase and libshader::initialiseInstance() do not exist (a build failure naming the missing piece).
# The phase that made a test compile moved its definition out of the red block (the Test gate).
#
#   ShadingSystem_ThirdBackend       SC-003                      Phase 4 (JIT trees)
#   ShadingSystem_Precedence         the format precedence       Phase 4
#   ShadingSystem_Cache              one load per name and format, #167  Phase 4
#   ShadingSystem_BindOrder          the bind order              Phase 4
#   ShadingSystem_GroupOneLayer      US4                         Phase 6
#   ShadingSystem_NoJitFallback      JIT-less trees only         Phase 5
#   ShadingSystem_BindUnknownSpace   P-Q2                        Phase 3: ENABLED (moved out of this block)
#   ShaderMetadata_Shipped           US6                         Phase 8
# ---------------------------------------------------------------------------------------------------------------------------------
set(SHADING_SYSTEM_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output
    ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer ${CMAKE_SOURCE_DIR}/src/libshader/shading
    ${CMAKE_SOURCE_DIR}/src/display ${CMAKE_SOURCE_DIR}/tests/shading_contract ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_BINARY_DIR})
set(SHADING_SYSTEM_DEFS "")
if(OPENRENDER_HAVE_LLVM)
    list(APPEND SHADING_SYSTEM_DEFS SHADING_CONTRACT_HAVE_JIT=1)
endif()
set(SHADING_SYSTEM_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(SHADING_SYSTEM_ENV
    "SHADING_SYSTEM_FIXTURES=${CMAKE_BINARY_DIR}/tests/shaderformat/fixtures"
    "SHADING_CONTRACT_SHADERS=${CMAKE_BINARY_DIR}/tests/shading_contract/shaders")

# standalone executable: libshader_shading + libRIBCommon + the State-only library, no ribRender (SC-003)
if(TARGET state_only_sources)
    function(add_system_test_exe TARGET)
        add_executable(${TARGET} ${ARGN})
        target_compile_features(${TARGET} PRIVATE cxx_std_20)
        target_compile_definitions(${TARGET} PRIVATE ${SHADING_SYSTEM_DEFS})
        target_include_directories(${TARGET} PRIVATE ${SHADING_SYSTEM_INCLUDES})
        target_link_libraries(${TARGET} PRIVATE openrender_common_flags libshader_shading openrendercommon state_only_sources Threads::Threads)
        add_dependencies(${TARGET} shading_contract_replay_shaders shaderformat_fixtures)
    endfunction()

    # Enabled in Phase 5 (the Test gate): the facade tests
    if(OPENRENDER_HAVE_LLVM)
        add_system_test_exe(test_shading_system_third_backend test_third_backend.cpp)
        add_system_test_exe(test_shading_system_precedence test_precedence.cpp)
        add_system_test_exe(test_shading_system_cache test_cache.cpp)
        add_system_test_exe(test_shading_system_cache_format test_cache_format.cpp)
        # Enabled in Phase 6 (the Test gate): the group builder tests
        add_system_test_exe(test_shading_system_bind_order test_bind_order.cpp)
        add_system_test_exe(test_shading_system_group_one_layer test_group_one_layer.cpp)
        add_system_test_exe(test_shading_system_light_category test_light_category.cpp)
    else()
        add_system_test_exe(test_shading_system_nojit_fallback test_nojit_fallback.cpp)
    endif()
endif()

# Enabled in Phase 8 (the Test gate)
if(OPENRENDER_HAVE_LLVM)
    # libRSLInfo only: never libshader_shading / libRSLRuntime (the two share the flex/bison globals)
    add_executable(test_shading_system_metadata_shipped test_metadata_shipped.cpp)
    target_compile_features(test_shading_system_metadata_shipped PRIVATE cxx_std_20)
    target_include_directories(test_shading_system_metadata_shipped PRIVATE ${CMAKE_SOURCE_DIR}/src)
    target_link_libraries(test_shading_system_metadata_shipped PRIVATE openrender_common_flags libRSLInfo)
    add_dependencies(test_shading_system_metadata_shipped openrender_shaders)
endif()

# GitHub #442: the inspection reader reads a file correctly after one it gave up on (libRSLInfo only, like the test above)
add_executable(test_shading_system_rslo_reread test_rslo_reread_after_failure.cpp)
target_compile_features(test_shading_system_rslo_reread PRIVATE cxx_std_20)
target_include_directories(test_shading_system_rslo_reread PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_shading_system_rslo_reread PRIVATE openrender_common_flags libRSLInfo)
add_test(NAME Rslo_RereadAfterFailure
    COMMAND $<TARGET_FILE:test_shading_system_rslo_reread> ${CMAKE_SOURCE_DIR}/tests/shaders/references/somewood.rslo ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(Rslo_RereadAfterFailure PROPERTIES TIMEOUT 60 LABELS "libshader;shading_system;sloinfo")

if(OPENRENDER_HAVE_LLVM)
    # Enabled in Phase 5
    add_test(NAME ShadingSystem_ThirdBackend COMMAND $<TARGET_FILE:test_shading_system_third_backend>)
    add_test(NAME ShadingSystem_Precedence COMMAND $<TARGET_FILE:test_shading_system_precedence>)
    add_test(NAME ShadingSystem_Cache COMMAND $<TARGET_FILE:test_shading_system_cache>)
    add_test(NAME ShadingSystem_CacheFormat COMMAND $<TARGET_FILE:test_shading_system_cache_format>)
    set_tests_properties(ShadingSystem_ThirdBackend ShadingSystem_Precedence ShadingSystem_Cache ShadingSystem_CacheFormat PROPERTIES
        TIMEOUT 120 ENVIRONMENT "${SHADING_SYSTEM_ENV}")
    set_tests_properties(ShadingSystem_ThirdBackend ShadingSystem_Cache ShadingSystem_CacheFormat PROPERTIES LABELS "shading_system")
    set_tests_properties(ShadingSystem_Precedence PROPERTIES LABELS "shading_system;shaderformat")
    # Enabled in Phase 6
    add_test(NAME ShadingSystem_BindOrder COMMAND $<TARGET_FILE:test_shading_system_bind_order>)
    add_test(NAME ShadingSystem_GroupOneLayer COMMAND $<TARGET_FILE:test_shading_system_group_one_layer>)
    set_tests_properties(ShadingSystem_BindOrder ShadingSystem_GroupOneLayer PROPERTIES
        TIMEOUT 120 LABELS "shading_system" ENVIRONMENT "${SHADING_SYSTEM_ENV}")
    # GitHub #199: a light's __category from the RIB
    add_test(NAME ShadingSystem_LightCategoryFromRib COMMAND $<TARGET_FILE:test_shading_system_light_category>)
    set_tests_properties(ShadingSystem_LightCategoryFromRib PROPERTIES
        TIMEOUT 120 LABELS "shading_system" ENVIRONMENT "${SHADING_SYSTEM_ENV}")
    # Enabled in Phase 8
    or033_test(ShaderMetadata_Shipped
        COMMAND $<TARGET_FILE:test_shading_system_metadata_shipped> ${CMAKE_BINARY_DIR}/shaders ${CMAKE_SOURCE_DIR}/tests/shaders/references/sloinfo137 rslo,slo
            ${OPENRENDER_PROBE_SHADER_DIR}
        LABELS "libshader;shading_system")
else()
    # Enabled in Phase 5 (JIT-less trees)
    add_test(NAME ShadingSystem_NoJitFallback COMMAND $<TARGET_FILE:test_shading_system_nojit_fallback>)
    set_tests_properties(ShadingSystem_NoJitFallback PROPERTIES TIMEOUT 120 LABELS "shading_system"
        ENVIRONMENT "SHADING_SYSTEM_FIXTURES=${CMAKE_BINARY_DIR}/tests/shaderformat/fixtures;SHADING_CONTRACT_SHADERS=${CMAKE_BINARY_DIR}/tests/shading_contract/shaders")
endif()

# ---------------------------------------------------------------------------------------------------------------------------------
# Enabled in Phase 3 (the Test gate): ShadingSystem_BindUnknownSpace (P-Q2). Red by build failure until libshader::initialiseInstance()
# and EMatrixPhase existed; now an ordinary test, one process per backend (the .slo run only with the JIT).
# ---------------------------------------------------------------------------------------------------------------------------------
if(TARGET state_only_sources AND OPENRENDER_HAVE_LLVM)
    # the shader of ShadingSystem_BindUnknownSpace, compiled as a build step in both formats
    set(_nosuch ${CMAKE_CURRENT_SOURCE_DIR}/shaders/cm_nosuch.sl)
    file(MAKE_DIRECTORY ${SHADING_SYSTEM_SHADER_DIR})
    set(_nosuch_outputs "")
    foreach(_fmt rslo slo)
        set(_jit_arg "")
        if(_fmt STREQUAL "slo")
            set(_jit_arg -DJIT=ON)
        endif()
        add_custom_command(
            OUTPUT ${SHADING_SYSTEM_SHADER_DIR}/cm_nosuch.${_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_nosuch}
                    -DOUT=${SHADING_SYSTEM_SHADER_DIR}/cm_nosuch.${_fmt} -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit_arg}
                    -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_nosuch} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${SHADING_SYSTEM_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND _nosuch_outputs ${SHADING_SYSTEM_SHADER_DIR}/cm_nosuch.${_fmt})
    endforeach()
    add_custom_target(shading_system_nosuch_shaders DEPENDS ${_nosuch_outputs})
    add_executable(test_shading_system_bind_unknown_space test_bind_unknown_space.cpp)
    target_compile_features(test_shading_system_bind_unknown_space PRIVATE cxx_std_20)
    target_compile_definitions(test_shading_system_bind_unknown_space PRIVATE ${SHADING_SYSTEM_DEFS})
    target_include_directories(test_shading_system_bind_unknown_space PRIVATE ${SHADING_SYSTEM_INCLUDES})
    target_link_libraries(test_shading_system_bind_unknown_space PRIVATE openrender_common_flags libshader_shading openrendercommon state_only_sources)
    add_dependencies(test_shading_system_bind_unknown_space shading_contract_replay_shaders)
    add_dependencies(test_shading_system_bind_unknown_space shading_system_nosuch_shaders)
    add_test(NAME ShadingSystem_BindUnknownSpace
        COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:test_shading_system_bind_unknown_space> -DMODES=rslo,slo
                -P ${CMAKE_SOURCE_DIR}/tests/shading_contract/check_all_modes.cmake)
    set_tests_properties(ShadingSystem_BindUnknownSpace PROPERTIES TIMEOUT 300 LABELS "shading_system"
        ENVIRONMENT "SHADING_CONTRACT_SHADERS=${SHADING_SYSTEM_SHADER_DIR}")
endif()

# ---------------------------------------------------------------------------------------------------------------------------------
# ShadingSystem_RsloCallSiteLast (GitHub #268, #173): the .rslo loader must not write a stochastic instruction's call-site operand
# past the end of the argument array (onto the first constants) when that instruction is the last one that takes operands.
# Interpreter only, so no JIT is needed.
# ---------------------------------------------------------------------------------------------------------------------------------
if(TARGET state_only_sources)
    file(MAKE_DIRECTORY ${SHADING_SYSTEM_SHADER_DIR})
    set(_callsite_outputs "")
    foreach(_sh ss_last_texture ss_last_random ss_last_gi ss_string_array)
        add_custom_command(
            OUTPUT ${SHADING_SYSTEM_SHADER_DIR}/${_sh}.rslo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_sh}.sl
                    -DOUT=${SHADING_SYSTEM_SHADER_DIR}/${_sh}.rslo -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes
                    -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_sh}.sl oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${SHADING_SYSTEM_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND _callsite_outputs ${SHADING_SYSTEM_SHADER_DIR}/${_sh}.rslo)
    endforeach()
    add_custom_target(shading_system_callsite_shaders DEPENDS ${_callsite_outputs})
    add_system_test_exe(test_shading_system_rslo_callsite_last test_rslo_callsite_last.cpp)
    add_dependencies(test_shading_system_rslo_callsite_last shading_system_callsite_shaders)
    add_test(NAME ShadingSystem_RsloCallSiteLast COMMAND $<TARGET_FILE:test_shading_system_rslo_callsite_last>)
    set_tests_properties(ShadingSystem_RsloCallSiteLast PROPERTIES TIMEOUT 120 LABELS "shading_system"
        ENVIRONMENT "SHADING_CONTRACT_SHADERS=${SHADING_SYSTEM_SHADER_DIR};SHADING_SYSTEM_FIXTURES=${CMAKE_BINARY_DIR}/tests/shaderformat/fixtures")
endif()

# ShadingSystem_RsloStringArrayDefault (GitHub #268, the same loader): the initializer of a string array parameter must store its
# strings whether or not a float array parameter came before it.
if(TARGET state_only_sources)
    add_system_test_exe(test_shading_system_rslo_string_array_default test_rslo_string_array_default.cpp)
    add_dependencies(test_shading_system_rslo_string_array_default shading_system_callsite_shaders)
    add_test(NAME ShadingSystem_RsloStringArrayDefault COMMAND $<TARGET_FILE:test_shading_system_rslo_string_array_default>)
    set_tests_properties(ShadingSystem_RsloStringArrayDefault PROPERTIES TIMEOUT 120 LABELS "shading_system"
        ENVIRONMENT "SHADING_CONTRACT_SHADERS=${SHADING_SYSTEM_SHADER_DIR};SHADING_SYSTEM_FIXTURES=${CMAKE_BINARY_DIR}/tests/shaderformat/fixtures")
endif()

# ---------------------------------------------------------------------------------------------------------------------------------
# Shading_TimeGlobalsLoaders (spec 060, Phase 7, T105): CShader::timeGlobals as the .rslo and .slo loaders fill it, and the rule for a module without the node.
# ---------------------------------------------------------------------------------------------------------------------------------
if(TARGET state_only_sources)
    file(MAKE_DIRECTORY ${SHADING_SYSTEM_SHADER_DIR})
    set(_tg_outputs "")
    foreach(_sh tg_plain tg_shadow_only tg_environment_only tg_transmission_only tg_visibility_only tg_reads_time tg_reads_dtime tg_reads_dpdtime tg_reads_time_and_shadow)
        foreach(_fmt rslo slo)
            if(_fmt STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
                continue()
            endif()
            set(_jit_arg "")
            if(_fmt STREQUAL "slo")
                set(_jit_arg -DJIT=ON)
            endif()
            add_custom_command(
                OUTPUT ${SHADING_SYSTEM_SHADER_DIR}/${_sh}.${_fmt}
                COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_sh}.sl
                        -DOUT=${SHADING_SYSTEM_SHADER_DIR}/${_sh}.${_fmt} -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit_arg}
                        -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
                DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_sh}.sl oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
                WORKING_DIRECTORY ${SHADING_SYSTEM_SHADER_DIR}
                COMMENT ""
                VERBATIM)
            list(APPEND _tg_outputs ${SHADING_SYSTEM_SHADER_DIR}/${_sh}.${_fmt})
        endforeach()
    endforeach()
    add_custom_target(shading_system_time_globals_shaders DEPENDS ${_tg_outputs})
    add_system_test_exe(test_shading_system_time_globals_loaders test_time_globals_loaders.cpp)
    add_dependencies(test_shading_system_time_globals_loaders shading_system_time_globals_shaders)
    set(_tg_modes rslo)
    if(OPENRENDER_HAVE_LLVM)
        set(_tg_modes rslo,slo)
    endif()
    add_test(NAME Shading_TimeGlobalsLoaders
        COMMAND ${CMAKE_COMMAND} -DEXE=$<TARGET_FILE:test_shading_system_time_globals_loaders> -DMODES=${_tg_modes}
                -P ${CMAKE_SOURCE_DIR}/tests/shading_contract/check_all_modes.cmake)
    set_tests_properties(Shading_TimeGlobalsLoaders PROPERTIES TIMEOUT 300 LABELS "shading_system;libshader"
        ENVIRONMENT "SHADING_CONTRACT_SHADERS=${SHADING_SYSTEM_SHADER_DIR}")
endif()

# Spec 052 (engine changes E8 and E3; red first, D1): the tests below did not compile before their change.
if(TARGET state_only_sources)
    # T037, E8: ShadingSystem::adopt
    add_system_test_exe(test_shading_system_adopt test_adopt.cpp)
    add_test(NAME ShadingSystem_Adopt COMMAND test_shading_system_adopt)
    set_tests_properties(ShadingSystem_Adopt PROPERTIES TIMEOUT 120 LABELS "shading_system" ENVIRONMENT "${SHADING_SYSTEM_ENV}")

    # T039, E3: the arena lock, its seam and the three users (a .rslo parse, ShadingSystem::bind's init, a texture synthesis). It needs
    # the Texturing sources as well as the State ones, so it lives here and not in tests/unit/common.
    if(TARGET texturing_only_sources)
        add_system_test_exe(test_common_arena_lock_order test_arena_lock_order.cpp)
        target_link_libraries(test_common_arena_lock_order PRIVATE texturing_only_sources)
        add_dependencies(test_common_arena_lock_order openrender_shaders)
        add_test(NAME Common_ArenaLockOrder COMMAND test_common_arena_lock_order
                 ${CMAKE_BINARY_DIR}/shaders ${CMAKE_SOURCE_DIR}/tests/unit/image_input/fixtures)
        set_tests_properties(Common_ArenaLockOrder PROPERTIES TIMEOUT 180 LABELS "common;unit" ENVIRONMENT "${SHADING_SYSTEM_ENV}")
    endif()
endif()
