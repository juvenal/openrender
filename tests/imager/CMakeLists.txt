# Test suite for imager shader support

# Compiled shaders live under the build tree, not next to the .sl sources --
# see CLAUDE.md's "Where the compiled shaders actually live". DISPLAYS mirrors
# tests/visual/CMakeLists.txt's pattern: point straight at each display
# plugin's build-tree output directory rather than the (uninstalled-by-default)
# deploy tree at ${CMAKE_SOURCE_DIR}/openrender.
set(IMAGER_DISPLAY_PATH "$<TARGET_FILE_DIR:file>")

# Unit test: option storage (Tests 1–3, 12)
add_executable(test_imager_options test_imager_options.cpp)
target_link_libraries(test_imager_options PRIVATE openrender_common_flags ribRender libshader_shading openrendercommon)
target_include_directories(test_imager_options PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_BINARY_DIR}
)
target_compile_features(test_imager_options PRIVATE cxx_std_20)
add_test(NAME ImagerOptionTests COMMAND test_imager_options)
set_tests_properties(ImagerOptionTests PROPERTIES
    TIMEOUT 30
    LABELS "imager;unit;options"
    ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=${IMAGER_DISPLAY_PATH}"
)

# Unit test: WorldBegin guard (Tests 4–5b)
add_executable(test_imager_guard test_imager_guard.cpp)
target_link_libraries(test_imager_guard PRIVATE openrender_common_flags ribRender libshader_shading openrendercommon)
target_include_directories(test_imager_guard PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_BINARY_DIR}
)
target_compile_features(test_imager_guard PRIVATE cxx_std_20)
# Test 5b renders with no Display statement, so the default display writes "ri.tif" into the
# working directory. ImagerExecutionTests does the same; under ctest -j both used to write
# build/tests/imager/ri.tif and the last writer won. Give this test its own directory.
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/guard)
add_test(NAME ImagerGuardTests COMMAND test_imager_guard)
set_tests_properties(ImagerGuardTests PROPERTIES
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/guard
    TIMEOUT 30
    LABELS "imager;unit;guard"
    ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=${IMAGER_DISPLAY_PATH}"
)

# Unit test: CImagerExecutor (Tests 6–9, including P and ncomps/time/dtime)
add_executable(test_imager_execution test_imager_execution.cpp)
target_link_libraries(test_imager_execution PRIVATE openrender_common_flags ribRender libshader_shading openrendercommon)
target_include_directories(test_imager_execution PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_BINARY_DIR}
)
target_compile_features(test_imager_execution PRIVATE cxx_std_20)
add_test(NAME ImagerExecutionTests COMMAND test_imager_execution)
set_tests_properties(ImagerExecutionTests PROPERTIES
    TIMEOUT 30
    LABELS "imager;unit;execution"
    ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=${IMAGER_DISPLAY_PATH}"
)


# GitHub #146: the builtins that read the shaded object's attribute set, in an imager (which has no shaded object). The test
# imagers live in tests/imager/shaders (none is added to shaders/ or tests/shaders/probes/, so the 138-shader checks do not
# move) and are build steps here: <name>.rslo always, <name>.slo with the JIT.
set(IMAGER_NOOBJ_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${IMAGER_NOOBJ_SHADER_DIR})
set(IMAGER_NOOBJ_NAMES ni_occlusion ni_indirect ni_gather ni_photonmap ni_calcnormal)
set(_noobj_outputs "")
foreach(_n ${IMAGER_NOOBJ_NAMES})
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_n}.sl)
    add_custom_command(
        OUTPUT ${IMAGER_NOOBJ_SHADER_DIR}/${_n}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${IMAGER_NOOBJ_SHADER_DIR}/${_n}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${IMAGER_NOOBJ_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    list(APPEND _noobj_outputs ${IMAGER_NOOBJ_SHADER_DIR}/${_n}.rslo)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${IMAGER_NOOBJ_SHADER_DIR}/${_n}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${IMAGER_NOOBJ_SHADER_DIR}/${_n}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${IMAGER_NOOBJ_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND _noobj_outputs ${IMAGER_NOOBJ_SHADER_DIR}/${_n}.slo)
    endif()
endforeach()
add_custom_target(imager_noobject_shaders ALL DEPENDS ${_noobj_outputs})

add_executable(test_imager_noobject test_imager_noobject.cpp)
target_link_libraries(test_imager_noobject PRIVATE openrender_common_flags ribRender libshader_shading openrendercommon)
target_include_directories(test_imager_noobject PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_BINARY_DIR}
)
target_compile_features(test_imager_noobject PRIVATE cxx_std_20)
add_dependencies(test_imager_noobject imager_noobject_shaders openrender_shaders)

set(IMAGER_NOOBJ_FORMATS rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND IMAGER_NOOBJ_FORMATS slo)
endif()
foreach(_n ${IMAGER_NOOBJ_NAMES})
    foreach(_f ${IMAGER_NOOBJ_FORMATS})
        # In process: CImagerExecutor::execute on a chunk (the results, the preset overwritten)
        file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work/ImagerNoObject_Exec_${_n}_${_f})
        add_test(NAME ImagerNoObject_Exec_${_n}_${_f} COMMAND test_imager_noobject ${_n} ${_f}
                 WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work/ImagerNoObject_Exec_${_n}_${_f})
        set_tests_properties(ImagerNoObject_Exec_${_n}_${_f} PROPERTIES
            TIMEOUT 60
            LABELS "imager;unit;no_object"
            ENVIRONMENT "SHADERS=${IMAGER_NOOBJ_SHADER_DIR}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=${IMAGER_DISPLAY_PATH}")
    endforeach()
endforeach()

add_subdirectory(integration)

message(STATUS "  - ImagerOptionTests")
message(STATUS "  - ImagerGuardTests")
message(STATUS "  - ImagerExecutionTests")
