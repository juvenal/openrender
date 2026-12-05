# Spec 034 (RIS-style Pattern and Bxdf shader networks): the network tests. Label `networks` on every test here (ctest -L networks), plus
# the suite label each test names (parity, determinism, closures, docs, ...). Names as in specs/034-pattern-bxdf-networks/contracts/checks-and-tests.md.
#
# Red-first convention (tasks.md "Conventions"), kept as specs 035, 054 and 057 kept it: a test that cannot compile yet lives in its OWN
# executable inside `if(OPENRENDER_034_RED_TESTS)` (default OFF, tests/CMakeLists.txt), so it never breaks the build or another test; its
# red evidence is the build failure of that one target, which names the missing header or symbol. The task of the phase that creates the
# API moves the test's definition out of the block. A test that compiles (a render pair, a script, a scene check) is registered at once
# and its red evidence is a failing run. Nothing is registered yet: Phase 1 is the skeleton and the test shaders only.
#
# Every test runs in its own working directory (build/tests/networks/work/<ctest name>): the images and scenes they write never collide
# when ctest runs them in parallel. ORENDERHOME is the source root (no .orenderrc), SHADERS the networks shaders, then the build's
# shipped shaders and the probes (OPENRENDER_TEST_SHADERPATH), DISPLAYS the file driver. The nodes and consumers live in
# tests/networks/shaders and are build steps here: no shader is added to shaders/ or tests/shaders/probes (O-4), so the 137-shader checks
# do not read this directory and their count and references are unchanged.

set(NW_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/include ${CMAKE_SOURCE_DIR}/src/common ${CMAKE_SOURCE_DIR}/src/libshader/closures
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_SOURCE_DIR}/tests
    ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render
    ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry
    ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core
    ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_CURRENT_SOURCE_DIR})
set(NW_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(NW_GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders-src)
set(NW_ENV "SHADERS=${NW_SHADER_DIR}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
file(MAKE_DIRECTORY ${NW_SHADER_DIR} ${NW_GEN_DIR})

find_program(NW_PYTHON NAMES python3 python)

# nw_executable(<target> <source>...): links the shading library, the renderer libraries the in-process tests need, and libRIBCommon
# (as cl_executable of tests/closures does)
function(nw_executable target)
    add_executable(${target} ${ARGN})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE ${NW_INCLUDES})
    target_link_libraries(${target} PRIVATE openrender_common_flags ribRender libRSLRuntime openrendercommon)
    add_dependencies(${target} networks_shaders)
endfunction()

# nw_test(<ctest name> <executable> [TIMEOUT s] [LABELS l...] [ARGS a...])
function(nw_test name exe)
    cmake_parse_arguments(ARG "" "TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "networks;${ARG_LABELS}" ENVIRONMENT "${NW_ENV}")
endfunction()

# nw_shader(<name>): compiles tests/networks/shaders/<name>.sl into ${NW_SHADER_DIR}: <name>.rslo always, <name>.slo with the JIT
# (as tests/arealight and tests/closures do). Collected in the networks_shaders target.
set_property(GLOBAL PROPERTY NW_SHADER_OUTPUTS "")
function(nw_compile_shader name sl)
    set(outs ${NW_SHADER_DIR}/${name}.rslo)
    add_custom_command(
        OUTPUT ${NW_SHADER_DIR}/${name}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${NW_SHADER_DIR}/${name}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${NW_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${NW_SHADER_DIR}/${name}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${NW_SHADER_DIR}/${name}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${NW_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND outs ${NW_SHADER_DIR}/${name}.slo)
    endif()
    set_property(GLOBAL APPEND PROPERTY NW_SHADER_OUTPUTS ${outs})
endfunction()

function(nw_shader name)
    nw_compile_shader(${name} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.sl)
endfunction()

# nw_shader_copy(<source> <newname>): the same body under a distinct name, for the mixed-format scenes (GitHub #167: the first format loaded
# for a name serves every later request, so one scene cannot have the same name in two formats). The copy is written at configure time into
# ${NW_GEN_DIR}/<newname>.sl with the shader's declaration renamed (the loaders key on the declared name, not the file name); a change of the
# source re-runs the configure (CMAKE_CONFIGURE_DEPENDS). Nothing is copied by hand: the text of a copy is always the source's.
function(nw_shader_copy source newname)
    set(src ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${source}.sl)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${src})
    file(READ ${src} _body)
    string(REGEX REPLACE "(surface|displacement|light|volume|imager)([ \t\r\n]+)${source}([ \t\r\n]*\\()" "\\1\\2${newname}\\3" _renamed "${_body}")
    if(_renamed STREQUAL _body)
        message(FATAL_ERROR "nw_shader_copy: no declaration of ${source} in ${src}")
    endif()
    # written only when the text changes, so an unchanged copy keeps its timestamp (the floor is CMake 3.19: no file(COPY_FILE))
    set(_old "")
    if(EXISTS ${NW_GEN_DIR}/${newname}.sl)
        file(READ ${NW_GEN_DIR}/${newname}.sl _old)
    endif()
    if(NOT _old STREQUAL _renamed)
        file(WRITE ${NW_GEN_DIR}/${newname}.sl "${_renamed}")
    endif()
    nw_compile_shader(${newname} ${NW_GEN_DIR}/${newname}.sl)
endfunction()

# nw_render_pair_test(<ctest name> PAIRS <sceneA|sceneB[|ALLOW_ERROR_EXIT]>... [EXPECT_EQUAL|EXPECT_DIFFERENT] [LABELS l...] [THREADS n]
#                     [THREADS_B n] [HIDER h] [SHADERFORMAT f] [TIMEOUT s])
# Scenes are paths relative to ${CMAKE_SOURCE_DIR}. Drives render_pair.cmake: every pair is rendered with orender and compared byte for byte;
# EXPECT_EQUAL (default) passes when every pair is identical, EXPECT_DIFFERENT when every pair differs. No git call.
function(nw_render_pair_test name)
    cmake_parse_arguments(ARG "EXPECT_EQUAL;EXPECT_DIFFERENT" "THREADS;THREADS_B;SUPPORT_FILES;HIDER;SHADERFORMAT;TIMEOUT" "PAIRS;LABELS" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    if(ARG_EXPECT_DIFFERENT)
        set(expect DIFFERENT)
    else()
        set(expect EQUAL)
    endif()
    # the pairs go to the script as one argument: "a|b,c|d" (a semicolon in an add_test argument would split it)
    set(pairs "")
    foreach(p IN LISTS ARG_PAIRS)
        string(REPLACE "|" ";" ab "${p}")
        list(GET ab 0 a)
        list(GET ab 1 b)
        set(opt "")
        list(LENGTH ab ablen)
        if(ablen GREATER 2)
            list(GET ab 2 opt)
            set(opt "|${opt}")
        endif()
        list(APPEND pairs "${CMAKE_SOURCE_DIR}/${a}|${CMAKE_SOURCE_DIR}/${b}${opt}")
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
    if(ARG_SUPPORT_FILES)
        string(REPLACE ";" "\\;" _support "${ARG_SUPPORT_FILES}")
        list(APPEND args "-DSUPPORT_FILES=${_support}")
    endif()
    if(ARG_HIDER)
        list(APPEND args -DHIDER=${ARG_HIDER})
    endif()
    if(ARG_SHADERFORMAT)
        list(APPEND args -DSHADERFORMAT=${ARG_SHADERFORMAT})
    endif()
    if(NW_PYTHON)
        list(APPEND args -DPYTHON=${NW_PYTHON} -DIMGDIFF=${CMAKE_CURRENT_SOURCE_DIR}/tools/imgdiff.py)
    endif()
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} ${args} -P ${CMAKE_CURRENT_SOURCE_DIR}/render_pair.cmake
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "networks;${ARG_LABELS}" ENVIRONMENT "${NW_ENV}")
endfunction()

# ---- the test shaders (tests/networks/shaders; none is added to shaders/ or to tests/shaders/probes: O-4) ---------------------------
foreach(_nw_name
        nw_s nw_square nw_scale nw_two nw_uniform nw_time nw_random nw_color nw_point nw_matrix nw_aov            # nodes
        nw_globals nw_light nw_disp nw_atmos nw_imager                                                              # isolation and non-surface nodes
        nw_surface_f nw_surface_c nw_surface_m nw_surface_uniform nw_surface_point nw_surface_deriv                # consumers
        nw_surface_local nw_displace nw_displace_local)
    nw_shader(${_nw_name})
endforeach()
# the mixed-format scenes: the same bodies under distinct names (GitHub #167)
nw_shader_copy(nw_s nw_s_slo)
nw_shader_copy(nw_scale nw_scale_slo)
nw_shader_copy(nw_two nw_two_slo)
nw_shader_copy(nw_surface_f nw_surface_f_slo)

get_property(_nw_shader_outputs GLOBAL PROPERTY NW_SHADER_OUTPUTS)
add_custom_target(networks_shaders ALL DEPENDS ${_nw_shader_outputs})

# ---- red-first tests (Phase 2 onward) ----------------------------------------------------------------------------------------------
# A test that cannot compile yet is defined here, in its own executable; the task that creates its API moves it out of the block.
# Nothing is behind the option in Phase 1.
if(OPENRENDER_034_RED_TESTS)
endif()
