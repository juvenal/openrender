# Spec 054 (ShadingRate in every hider): the cellshading tests. Label `cellshading` on every test here (ctest -L cellshading), plus
# the suite label each test names (state, geometry_contract, visual, parity, determinism, ...). Names as in
# specs/054-shading-rate-all-hiders/contracts/tests.md.
#
# Red-first convention (tasks.md "Conventions"), kept as specs 030 and 057 keep it: a test that cannot compile yet lives in its OWN
# executable inside `if(OPENRENDER_054_RED_TESTS)` (default OFF, tests/CMakeLists.txt), so it never breaks the build or another test; its
# red evidence is the build failure of that one target (configure with the option ON, build the target, then configure with it OFF; no
# second build tree). The task of the phase that creates the API moves the test's definition out of the block. A test that compiles (a
# render pair, a script, a scene check, a characterisation) is registered at once and its red evidence is a failing run.
#
# Every test runs in its own working directory (build/tests/cellshading/work/<ctest name>): the images and scenes they write never
# collide when ctest runs them in parallel. ORENDERHOME is the source root (no .orenderrc), SHADERS the test-local shaders then the
# build's compiled shaders, DISPLAYS the file driver, as the arealight tests do. No shader is added to shaders/ (the 137-shader count,
# tests/shaders/references and both shaders.sha256 files do not change): the test shaders live in tests/cellshading/shaders and are
# build steps here.

set(CELL_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/tests/geometry_contract ${CMAKE_SOURCE_DIR}/tests/unit/csg)
set(CELL_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(CELL_ENV "SHADERS=${CELL_SHADER_DIR}:${CMAKE_BINARY_DIR}/shaders;ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
file(MAKE_DIRECTORY ${CELL_SHADER_DIR})

# cell_executable(<target> <source>...): a test program that links the renderer (the Phase 1 tests and later)
function(cell_executable target)
    add_executable(${target} ${ARGN})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE ${CELL_INCLUDES})
    target_link_libraries(${target} PRIVATE ribRender libshader_shading openrendercommon)
    add_dependencies(${target} cellshading_shaders openrender_shaders)
endfunction()

# cell_test(<ctest name> <executable> [TIMEOUT s] [LABELS l...] [ARGS a...])
function(cell_test name exe)
    cmake_parse_arguments(ARG "" "TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "cellshading;${ARG_LABELS}" ENVIRONMENT "${CELL_ENV}")
endfunction()

# cell_shader(<name>): compiles tests/cellshading/shaders/<name>.sl into ${CELL_SHADER_DIR}: <name>.rslo always, <name>.slo with the
# JIT (the way tests/arealight/CMakeLists.txt does). Collected in the cellshading_shaders target.
set_property(GLOBAL PROPERTY CELL_SHADER_OUTPUTS "")
function(cell_shader name)
    set(sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.sl)
    set(outs ${CELL_SHADER_DIR}/${name}.rslo)
    add_custom_command(
        OUTPUT ${CELL_SHADER_DIR}/${name}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${CELL_SHADER_DIR}/${name}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${CELL_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${CELL_SHADER_DIR}/${name}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${CELL_SHADER_DIR}/${name}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${CELL_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND outs ${CELL_SHADER_DIR}/${name}.slo)
    endif()
    set_property(GLOBAL APPEND PROPERTY CELL_SHADER_OUTPUTS ${outs})
endfunction()

# cell_render_pair_test(<ctest name> PAIRS <sceneA|sceneB>... [EXPECT_EQUAL|EXPECT_DIFFERENT] [LABELS l...] [THREADS n] [TIMEOUT s])
# Scenes are paths relative to this directory. Drives render_pair.cmake: every pair is rendered with orender and compared byte
# for byte; EXPECT_EQUAL (default) passes when every pair is identical, EXPECT_DIFFERENT when every pair differs. No Phase 0 test uses
# it; the later phases' render pairs do (the function is defined here so they add no scaffolding).
function(cell_render_pair_test name)
    cmake_parse_arguments(ARG "EXPECT_EQUAL;EXPECT_DIFFERENT" "THREADS;THREADS_B;TIMEOUT" "PAIRS;LABELS" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    if(ARG_EXPECT_DIFFERENT)
        set(expect DIFFERENT)
    else()
        set(expect EQUAL)
    endif()
    set(pairs "")
    foreach(p IN LISTS ARG_PAIRS)
        string(REPLACE "|" ";" ab "${p}")
        list(GET ab 0 a)
        list(GET ab 1 b)
        list(APPEND pairs "${CMAKE_CURRENT_SOURCE_DIR}/${a}|${CMAKE_CURRENT_SOURCE_DIR}/${b}")
    endforeach()
    string(REPLACE ";" "," pairs "${pairs}")
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    set(args -DORENDER=$<TARGET_FILE:orender> "-DPAIRS=${pairs}" -DEXPECT=${expect})
    if(ARG_THREADS)
        list(APPEND args -DTHREADS=${ARG_THREADS})
    endif()
    if(ARG_THREADS_B)
        list(APPEND args -DTHREADS_B=${ARG_THREADS_B})
    endif()
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} ${args} -P ${CMAKE_CURRENT_SOURCE_DIR}/render_pair.cmake
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "cellshading;${ARG_LABELS}" ENVIRONMENT "${CELL_ENV}")
endfunction()

# ---- Phase 0: the characterisation tests (tasks.md T018, T019): they pin today's behaviour and are green on arrival ------------
# Thresholds, from the first run on the synced tree (validation.md section 3). Q11: the raytrace (u, v) of a 2 x 2 bilinear mesh is up to 0.25 off
# the true parameter, reyes's within a pixel, a single patch agrees to 6e-8. Q12: the static AOV differs from the colour by 0.0607 (the
# micropolygon's step 1/16 times u v), the moving frame by exactly 0. Each test is written to flip when its defect is fixed.
set(CELL_BILINEAR_MESH_MIN 0.1)
set(CELL_BILINEAR_SINGLE_MAX 1e-5)
set(CELL_AOV_STATIC_MIN 0.03)
set(CELL_AOV_MOVING_MAX 1e-6)
cell_shader(cell_uv_surface)
cell_shader(cell_aov_surface)

add_executable(test_characterize test_characterize.cpp)
target_compile_features(test_characterize PRIVATE cxx_std_20)
target_include_directories(test_characterize PRIVATE ${CMAKE_SOURCE_DIR}/tests/visual)
target_link_libraries(test_characterize PRIVATE TIFF::TIFF)

# Q11 (research R2): the bilinear patch mesh parameter. Arguments: <min mesh difference> <max single-patch difference>.
cell_test(Cell_Characterize_BilinearMeshParameter test_characterize
    LABELS "visual;characterization"
    ARGS bilinear-mesh $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes ${CELL_BILINEAR_MESH_MIN} ${CELL_BILINEAR_SINGLE_MAX})
# Q12 (research R8, GitHub #210): the static fourth corner. Arguments: <min static difference> <max moving difference>.
cell_test(Cell_Characterize_StaticAovFourthCorner test_characterize
    LABELS "visual;characterization"
    ARGS static-aov $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes ${CELL_AOV_STATIC_MIN} ${CELL_AOV_MOVING_MAX})

# ---- the red-tests block: each later test whose API does not exist yet is its own executable in here ----------------------------
if(OPENRENDER_054_RED_TESTS)
    # (empty in Phase 0)
endif()

get_property(_cell_shader_outputs GLOBAL PROPERTY CELL_SHADER_OUTPUTS)
add_custom_target(cellshading_shaders ALL DEPENDS ${_cell_shader_outputs})
