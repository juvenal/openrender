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
        nw_surface_f nw_surface_c nw_surface_m nw_surface_uniform nw_surface_point nw_surface_deriv nw_surface_array # consumers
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

# ---- Phase 2: the reference class and the Pattern statement -----------------------------------------------------------------------------
# Red-first (tasks.md T020 to T025): each executable was defined inside the red block until the task that created its API moved it out
# (T030 moved the reference grammar and the sites; T035 moved the statement, the writer, the bindings and the preview: all registered now).

# nw_plain_executable(<target> <source>): a program that links libRIBCommon only (no renderer, no shading library)
function(nw_plain_executable target)
    add_executable(${target} ${ARGN})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE ${NW_INCLUDES})
    target_link_libraries(${target} PRIVATE openrender_common_flags openrendercommon)
endfunction()

find_program(NW_LUA NAMES lua lua5.4 lua5.3 luajit)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/python ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/lua ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/same
     ${CMAKE_CURRENT_BINARY_DIR}/preview_work)

# T021 (moved out of the red block by T030): the reference class. test_reference_grammar needs parseReference and CONTAINER_REFERENCE;
# test_reference_parsevariable uses nothing new (a characterisation: green on arrival)
nw_plain_executable(test_reference_grammar test_reference_grammar.cpp)
foreach(section Accepts:Reference_Grammar_Accepts ParsesForLater:Reference_Grammar_ParsesForLaterRefusal Refuses:Reference_Grammar_Refuses
        EnumAppended:Reference_EnumAppended)
    string(REPLACE ":" ";" pair ${section})
    list(GET pair 0 sec)
    list(GET pair 1 tname)
    nw_test(${tname} test_reference_grammar LABELS common ARGS ${sec})
endforeach()
nw_plain_executable(test_reference_parsevariable test_reference_parsevariable.cpp)
nw_test(Reference_ParseVariableRefuses test_reference_parsevariable LABELS common)

# T022 (moved out by T030): what each existing call site does with a reference declaration (the five characterisations and the new primitive wording)
nw_executable(test_reference_sites test_reference_sites.cpp)
foreach(section Declare Attribute Option DisplayChannel Hider Primitive)
    nw_test(Network_Refusal_${section} test_reference_sites LABELS scene_interface ARGS ${section})
endforeach()


# T020 (moved out of the red block by T035): the Pattern statement through a recording back-end
nw_executable(test_pattern_statement test_pattern_statement.cpp)
foreach(section Rib MissingHandle CApi ObjectBegin BeforeWorldBegin)
    nw_test(Pattern_Grammar_${section} test_pattern_statement LABELS scene_interface ARGS ${section})
endforeach()

# T023 (moved out by T035): the writer
nw_executable(test_pattern_ribout test_pattern_ribout.cpp)
nw_test(Pattern_RibOutRoundTrip test_pattern_ribout LABELS scene_interface ARGS RoundTrip)
nw_test(Pattern_RibOutReference test_pattern_ribout LABELS scene_interface ARGS Reference)

# T024 (moved out by T035): the helpers of the two bindings (skipped, not failed, where the interpreter is absent) and their equality (SC-005)
if(NW_PYTHON)
    add_test(NAME Pattern_Bindings_python COMMAND ${NW_PYTHON} ${CMAKE_SOURCE_DIR}/tests/python/test_prman_pattern.py
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/python)
    set_tests_properties(Pattern_Bindings_python PROPERTIES TIMEOUT 60 LABELS "networks;helpers"
        ENVIRONMENT "PRMAN_PYTHON_DIR=${CMAKE_SOURCE_DIR}/src/python")
else()
    message(STATUS "Pattern_Bindings_python skipped: no python3 found")
endif()
if(NW_LUA)
    add_test(NAME Pattern_Bindings_lua COMMAND ${NW_LUA} ${CMAKE_SOURCE_DIR}/tests/lua/test_prman_pattern.lua
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/lua)
    set_tests_properties(Pattern_Bindings_lua PROPERTIES TIMEOUT 60 LABELS "networks;helpers"
        ENVIRONMENT "PRMAN_LUA_DIR=${CMAKE_SOURCE_DIR}/src/lua")
else()
    message(STATUS "Pattern_Bindings_lua skipped: no lua interpreter found")
endif()
if(NW_PYTHON AND NW_LUA)
    add_test(NAME Pattern_Bindings_SameText
        COMMAND ${CMAKE_COMMAND} -DPYTHON=${NW_PYTHON} -DLUA=${NW_LUA} -DSRC=${CMAKE_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_bindings_same.cmake
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/same)
    set_tests_properties(Pattern_Bindings_SameText PROPERTIES TIMEOUT 60 LABELS "networks;helpers")
else()
    message(STATUS "Pattern_Bindings_SameText skipped: it needs both python3 and lua")
endif()

# T025 (moved out by T035): the preview ignores Pattern (the extraction of a scene with the statements equals the one without). tests/preview links
# ribpreview by name the same way, whatever the order in which the directories are added
add_executable(test_pattern_preview test_pattern_preview.cpp)
target_include_directories(test_pattern_preview PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/preview
    ${CMAKE_SOURCE_DIR}/src/preview/libribpreview ${CMAKE_BINARY_DIR})
target_link_libraries(test_pattern_preview PRIVATE ribpreview ribRender openrendercommon)
target_compile_features(test_pattern_preview PRIVATE cxx_std_20)
add_test(NAME Pattern_PreviewIgnores COMMAND test_pattern_preview ${CMAKE_CURRENT_BINARY_DIR}/preview_work)
set_tests_properties(Pattern_PreviewIgnores PROPERTIES TIMEOUT 60 LABELS "networks;preview"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" ENVIRONMENT "${NW_ENV}")

# ---- Phase 3: scope, the split and the refusals -----------------------------------------------------------------------------------------
# Red-first (tasks.md T040 to T046): they were defined inside the red block until T050 moved them out. Every program is in-process (a renderer session read
# through the archive reader).
nw_executable(test_pattern_scope test_pattern_scope.cpp)
foreach(section Exit RedefineReplaces NestedShadows BeforeWorldBegin PreWorldBxdfAndDisplacementKept PreWorldSurfaceKept)
    nw_test(Pattern_Scope_${section} test_pattern_scope LABELS state ARGS ${section})
endforeach()
nw_test(Pattern_NetClient test_pattern_scope LABELS state ARGS NetClient)

nw_executable(test_refusal_split test_refusal_split.cpp)
foreach(section Type Array OneString Form Twice)
    nw_test(Network_Refusal_Split_${section} test_refusal_split LABELS scene_interface ARGS ${section})
endforeach()
nw_test(Network_Refusal_EmptyHandle test_refusal_split LABELS scene_interface ARGS EmptyHandle)
nw_test(Network_Refusal_BadHandle test_refusal_split LABELS scene_interface ARGS BadHandle)
nw_test(Network_Refusal_MissingName test_refusal_split LABELS scene_interface ARGS MissingName)

nw_executable(test_refusal_resolve test_refusal_resolve.cpp)
foreach(section Handle Output Parameter Declared Types Uniform Interim)
    nw_test(Network_Refusal_Resolve_${section} test_refusal_resolve LABELS scene_interface ARGS ${section})
endforeach()

nw_executable(test_refusal_types test_refusal_types.cpp)
foreach(section Light AreaLight Atmosphere Interior Exterior Imager NodeType Aov ObjectBlock NotFound)
    nw_test(Network_Refusal_ShaderType_${section} test_refusal_types LABELS scene_interface ARGS ${section})
endforeach()

nw_executable(test_keys test_keys.cpp)
foreach(section FailedPatternThenLight OnePerNode RefusedTakesNone PreWorldSharesOrdinal)
    nw_test(Network_Keys_${section} test_keys LABELS state ARGS ${section})
endforeach()

# ---- red-first tests (Phase 4 onward) ----------------------------------------------------------------------------------------------
# A test that cannot compile yet is defined here, in its own executable; the task that creates its API moves it out of the block.
# Nothing is behind the option after Phase 3: T030, T035 and T050 moved every test of Phases 2 and 3 out.
if(OPENRENDER_034_RED_TESTS)
endif()
