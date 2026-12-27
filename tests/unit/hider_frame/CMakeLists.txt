# Spec 063 (hider frame value): the three tests of the value's install, its equality with the renderer core's statics and its
# lifetime. Label `hider_frame` (ctest -L '^hider_frame$'); the everyday run also carries `unit`.
#
#   HiderFrame_Default       with nothing installed every member is the default; an install reads back; the uninstall restores it
#   HiderFrame_EqualsCore    the 45 moved members equal their statics at the constructor, prepareToRender(), the loop and the destructor
#   HiderFrame_Lifetime      installed in every destructor and at the frame end (a refused and an aborted frame too), default after
#
# The hider doubles of frame_double.cpp register themselves with OR_REGISTER_HIDER, as tests/unit/registry does. registry_testing.h
# (the in-process session helpers) is that directory's header and is only included.
#
# Every test runs in its own working directory (build/tests/unit/hider_frame/work/<ctest name>): the scenes and images they write
# never collide when ctest runs them in parallel. ORENDERHOME is the source root (no .orenderrc), SHADERS the build's compiled
# shaders and DISPLAYS the file driver, as the registry tests do.

set(HF_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../registry)
set(HF_ENV "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")

# hf_executable(<target> <source>...)
function(hf_executable target)
    add_executable(${target} ${ARGN})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE ${HF_INCLUDES})
    target_link_libraries(${target} PRIVATE ribRender libshader_shading openrendercommon)
    add_dependencies(${target} openrender_shaders)
endfunction()

# hf_test(<ctest name> <executable> [TIMEOUT s])
function(hf_test name exe)
    cmake_parse_arguments(ARG "" "TIMEOUT" "" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "hider_frame;unit" ENVIRONMENT "${HF_ENV}")
endfunction()

hf_executable(test_hider_frame_default test_hider_frame_default.cpp frame_double.cpp)
hf_test(HiderFrame_Default test_hider_frame_default)

hf_executable(test_hider_frame_equals_core test_hider_frame_equals_core.cpp frame_double.cpp)
hf_test(HiderFrame_EqualsCore test_hider_frame_equals_core)

hf_executable(test_hider_frame_lifetime test_hider_frame_lifetime.cpp frame_double.cpp)
hf_test(HiderFrame_Lifetime test_hider_frame_lifetime)
