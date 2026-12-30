# Spec 034 (RIS-style Pattern and Bxdf shader networks): the network tests. Label `networks` on every test here (ctest -L networks), plus
# the suite label each test names (parity, determinism, closures, docs, ...). Names as in specs/034-pattern-bxdf-networks/contracts/checks-and-tests.md.
#
# Red-first convention (tasks.md "Conventions"), kept as specs 035, 054 and 057 kept it: a test that cannot compile yet lives in its OWN
# executable inside `if(OPENRENDER_034_RED_TESTS)` (default OFF, tests/CMakeLists.txt), so it never breaks the build or another test; its
# red evidence is the build failure of that one target, which names the missing header or symbol. The task of the phase that creates the
# API moves the test's definition out of the block. A test that compiles (a render pair, a script, a scene check) is registered at once
# and its red evidence is a failing run. The block is empty now: every red-first test has moved out of it, and it stays as the option's anchor.
#
# Every test runs in its own working directory (build/tests/networks/work/<ctest name>): the images and scenes they write never collide
# when ctest runs them in parallel. ORENDERHOME is the source root (no .orenderrc), SHADERS the networks shaders, then the build's
# shipped shaders and the probes (OPENRENDER_TEST_SHADERPATH), DISPLAYS the file driver. The nodes and consumers live in
# tests/networks/shaders and are build steps here: no shader is added to shaders/ or tests/shaders/probes (O-4), so the 138-shader checks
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
        nw_surface_local nw_displace nw_displace_local nw_surface_time
        nw_space_default nw_space_default_surface
        nw_writeall nw_readall nw_add nw_surface_lit nw_surface_msg nw_disp_msg                                   # the named-space defaults (F7, #285)
        nw_ambient_node nw_ambient_plain_node nw_ambient_term nw_ambient_disp)                                    # ambient() in a node (GitHub #490)
    nw_shader(${_nw_name})
endforeach()
# the mixed-format scenes: the same bodies under distinct names (GitHub #167)
nw_shader_copy(nw_s nw_s_slo)
nw_shader_copy(nw_scale nw_scale_slo)
nw_shader_copy(nw_two nw_two_slo)
nw_shader_copy(nw_surface_f nw_surface_f_slo)
nw_shader_copy(nw_ambient_node nw_ambient_node_slo)
nw_shader_copy(nw_ambient_term nw_ambient_term_slo)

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

# T115: SC-005's "the same render": a scene read, written back through CRibOut and rendered gives the image of the original (the reyes chain3 scene).
# Characterisation: green on arrival (ribout_render.cmake writes, render_pair.cmake compares). The written scene and the images go into the test's own
# working directory, work/Pattern_RibOutRender (and work/Pattern_RibOutRender-slo for the twin).
# The `-slo` twin (the same scene with `Option "shaderformat" "default" ["slo"]`) needs the writer to write that option: it did not until GitHub #298
# (master 7958d706, merged into this branch), so the twin was left out of T115's first version. It asserts that the written text keeps the line (the
# two formats render bit-identical images, so the line is what shows the written scene still asks for `.slo`) and that the render equals the original's.
function(nw_ribout_render_test name scene format)
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    set(extra "")
    if(NOT format STREQUAL "")
        set(extra -DREQUIRE_SHADERFORMAT=${format})
    endif()
    add_test(NAME ${name}
        COMMAND ${CMAKE_COMMAND} -DWRITER=$<TARGET_FILE:test_pattern_ribout> -DORENDER=$<TARGET_FILE:orender> "-DSCENES=${scene}" ${extra}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/ribout_render.cmake
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 300 LABELS "networks;scene_interface" ENVIRONMENT "${NW_ENV}")
endfunction()
nw_ribout_render_test(Pattern_RibOutRender ${CMAKE_SOURCE_DIR}/examples/rib/tests/network-chain3-reyes.rib "")
if(OPENRENDER_HAVE_LLVM)
    nw_ribout_render_test(Pattern_RibOutRender-slo ${CMAKE_SOURCE_DIR}/examples/rib/tests/network-chain3-reyes-slo.rib slo)
endif()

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

# ---- red-first tests ---------------------------------------------------------------------------------------------------------------
# A test that cannot compile yet is defined here, in its own executable; the task that creates its API moves it out of the block.
# The block is empty: every test of this spec has moved out of it. It stays as the option's anchor, for a red-first test added later.
if(OPENRENDER_034_RED_TESTS)
endif()

# ---- Phase 4: shader groups and their execution (tasks.md T054 to T062; F7: the NetworkShutterSpace_ tests) ----------------------------------------------
# The scenes are generated by specs/034-pattern-bxdf-networks/tools/gen_scenes.py: examples/rib/tests/network-*.rib (the probes, the sweep) and
# tests/networks/scenes/*.rib (the F7 scenes and the primitive-variable probes). Nothing here calls git.

# The image checks run on the starting code (their red evidence is a failing run: a Pattern with a reference is refused, so no network exists).
add_executable(probe_check probe_check.cpp)
target_include_directories(probe_check PRIVATE ${CMAKE_SOURCE_DIR}/tests/visual)
target_link_libraries(probe_check PRIVATE TIFF::TIFF)
target_compile_features(probe_check PRIVATE cxx_std_20)

set(NW_SCENES ${CMAKE_SOURCE_DIR}/examples/rib/tests)
set(NW_LABELS "shading_parity;visual")
set(NW_HIDERS reyes zbuffer raytrace)

# T055: the hand-computed probes of contracts/checks-and-tests.md: NetworkProbe_<probe>_<hider> (15)
foreach(probe chain2 chain3 fanout twooutput broadcast)
    foreach(hider ${NW_HIDERS})
        set(name NetworkProbe_${probe}_${hider})
        set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
        file(MAKE_DIRECTORY ${work})
        add_test(NAME ${name} COMMAND probe_check $<TARGET_FILE:orender> ${NW_SCENES}/network-${probe}-${hider}.rib ${probe} WORKING_DIRECTORY ${work})
        set_tests_properties(${name} PROPERTIES TIMEOUT 300 LABELS "networks;${NW_LABELS}" ENVIRONMENT "${NW_ENV}")
    endforeach()
endforeach()

# T055: the formats: the .rslo and the .slo images are identical on each hider (SC-002), and a chain whose layers are in different formats equals the single-format chain
if(OPENRENDER_HAVE_LLVM)
    foreach(probe chain2 chain3 fanout twooutput broadcast)
        set(pairs "")
        foreach(hider ${NW_HIDERS})
            list(APPEND pairs "examples/rib/tests/network-${probe}-${hider}.rib|examples/rib/tests/network-${probe}-${hider}-slo.rib")
        endforeach()
        nw_render_pair_test(Network_Formats_${probe} PAIRS ${pairs} EXPECT_EQUAL LABELS ${NW_LABELS})
    endforeach()
endif()
set(pairs "")
foreach(hider ${NW_HIDERS})
    list(APPEND pairs "examples/rib/tests/network-chain3-${hider}.rib|examples/rib/tests/network-mixed-${hider}.rib")
endforeach()
nw_render_pair_test(Network_Formats_chain3_mixed PAIRS ${pairs} EXPECT_EQUAL LABELS ${NW_LABELS})

# T056: the derivative, isolation and displacement probes against their local-expression oracles, bit for bit
foreach(variant reyes zbuffer raytrace raytrace-hits)
    nw_render_pair_test(NetworkProbe_deriv_${variant}
        PAIRS "examples/rib/tests/network-deriv-${variant}.rib|examples/rib/tests/network-deriv-local-${variant}.rib" EXPECT_EQUAL LABELS ${NW_LABELS})
endforeach()
foreach(hider ${NW_HIDERS})
    nw_render_pair_test(NetworkProbe_isolation_${hider}
        PAIRS "examples/rib/tests/network-isolation-${hider}.rib|examples/rib/tests/network-chain2-${hider}.rib" EXPECT_EQUAL LABELS ${NW_LABELS})
    nw_render_pair_test(NetworkProbe_displace_${hider}
        PAIRS "examples/rib/tests/network-displace-${hider}.rib|examples/rib/tests/network-displace-local-${hider}.rib" EXPECT_EQUAL LABELS ${NW_LABELS})
endforeach()

# T059: the isolation of nodes: a node that writes every global, one that runs the light loops, gather and occlusion; the list of globals the test shaders name
set(pairs "")
foreach(hider ${NW_HIDERS})
    list(APPEND pairs "examples/rib/tests/network-every-a-${hider}.rib|examples/rib/tests/network-every-b-${hider}.rib")
endforeach()
if(OPENRENDER_HAVE_LLVM)
    list(APPEND pairs "examples/rib/tests/network-every-a-reyes-slo.rib|examples/rib/tests/network-every-b-reyes-slo.rib")
endif()
nw_render_pair_test(Network_Isolation_EveryGlobal PAIRS ${pairs} EXPECT_EQUAL LABELS ${NW_LABELS})
set(pairs "")
foreach(hider ${NW_HIDERS})
    list(APPEND pairs "examples/rib/tests/network-lit-a-${hider}.rib|examples/rib/tests/network-lit-b-${hider}.rib")
endforeach()
if(OPENRENDER_HAVE_LLVM)
    list(APPEND pairs "examples/rib/tests/network-lit-a-reyes-slo.rib|examples/rib/tests/network-lit-b-reyes-slo.rib")
endif()
nw_render_pair_test(Network_Isolation_LightsAndGI PAIRS ${pairs} EXPECT_EQUAL LABELS ${NW_LABELS})
add_test(NAME Network_Isolation_GlobalList
    COMMAND ${CMAKE_COMMAND} -DCOMPILER_SOURCE=${CMAKE_SOURCE_DIR}/src/libshader/compiler/rslo.cpp -DSHADER_DIR=${CMAKE_CURRENT_SOURCE_DIR}/shaders
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_global_list.cmake)
set_tests_properties(Network_Isolation_GlobalList PROPERTIES TIMEOUT 60 LABELS "networks;shading_parity")

# T061: the identity of a node's draws, and the thread counts
set(pairs "examples/rib/tests/network-random-a-reyes.rib|examples/rib/tests/network-random-b-reyes.rib"
          "examples/rib/tests/network-random-a-zbuffer.rib|examples/rib/tests/network-random-b-zbuffer.rib"
          "examples/rib/tests/network-random-a-raytrace.rib|examples/rib/tests/network-random-b-raytrace.rib")
if(OPENRENDER_HAVE_LLVM)
    list(APPEND pairs "examples/rib/tests/network-random-a-reyes-slo.rib|examples/rib/tests/network-random-b-reyes-slo.rib")
endif()
nw_render_pair_test(Network_Random_Identity PAIRS ${pairs} EXPECT_EQUAL LABELS ${NW_LABELS})
nw_render_pair_test(Network_Random_IdentityMovesBefore PAIRS "examples/rib/tests/network-random-a-reyes.rib|examples/rib/tests/network-random-c-reyes.rib"
    EXPECT_DIFFERENT LABELS ${NW_LABELS})
foreach(hider ${NW_HIDERS})
    nw_render_pair_test(Network_ThreadIdentity_${hider} PAIRS "examples/rib/tests/network-chain3-${hider}.rib|examples/rib/tests/network-chain3-${hider}.rib"
        EXPECT_EQUAL THREADS 1 THREADS_B 4 LABELS ${NW_LABELS})
endforeach()

# T060: the primitive-variable probes (O-1). One pixel; the in-process half is Network_PrimvarsBindTerminal below
foreach(spec "Live:primvar-live:0.9" "ConnectionWins:primvar-connection-wins:0.25" "NodeKeeps:primvar-node-keeps:1")
    string(REPLACE ":" ";" parts ${spec})
    list(GET parts 0 suffix)
    list(GET parts 1 scene)
    list(GET parts 2 want)
    set(name Network_PrimvarsBindTerminal_${suffix})
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${scene}.rib ${scene}.tif 0 0 0.01 ${want} ${want} ${want}
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 120 LABELS "networks;${NW_LABELS}" ENVIRONMENT "${NW_ENV}")
endforeach()

# F7 (GitHub #285 through a network, validation.md section 13): a default written in a named space follows the shutter in a node, in the terminal of a group
# and across formats. The pixels are those of ShutterSpaceDefault_* (tests/cellshading/shutterspace.cmake): object motion (10, 11, 10), camera motion
# (10, 9, 9); the tolerance is that test's 0.2. An R channel that differs from a plain Surface's (#292) is a stop-and-report, not a tolerance.
set(NW_SPACE_MODES reyes-cells reyes-hits raytrace-cells raytrace-hits)
set(NW_SPACE_FORMATS rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND NW_SPACE_FORMATS slo)
endif()
function(nw_space_test name scene)
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${scene}.rib ${scene}.tif 0 0 0.2 ${ARGN}
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 120 LABELS "networks;${NW_LABELS}" ENVIRONMENT "${NW_ENV}")
endfunction()
foreach(motion object camera)
    if(motion STREQUAL "object")
        set(want 10 11 10)
    else()
        set(want 10 9 9)
    endif()
    foreach(format ${NW_SPACE_FORMATS})
        foreach(mode ${NW_SPACE_MODES})
            nw_space_test(NetworkShutterSpace_node_${motion}_${mode}_${format} space-node-${motion}-${mode}-${format} ${want})
        endforeach()
    endforeach()
endforeach()
foreach(format ${NW_SPACE_FORMATS})
    foreach(mode ${NW_SPACE_MODES})
        nw_space_test(NetworkShutterSpace_terminal_camera_${mode}_${format} space-terminal-camera-${mode}-${format} 10 9 9)
    endforeach()
endforeach()
if(OPENRENDER_HAVE_LLVM)
    foreach(mode reyes-cells raytrace-hits)
        nw_space_test(NetworkShutterSpace_mixed_camera_${mode}_rslo-node-slo-terminal space-mixed-camera-${mode}-rslo-node-slo-terminal 10 9 9)
        nw_space_test(NetworkShutterSpace_mixed_camera_${mode}_slo-node-rslo-terminal space-mixed-camera-${mode}-slo-node-rslo-terminal 10 9 9)
    endforeach()
endif()

# GitHub #490: a node's ambient() (behind the closed lighting gate) must not mark the ambient lights as run for the terminal's ambient() of the same
# shading call. The ambient light is (0, 0.5, 0); the node's c = (0.25, 0, 0) (its own ambient() is black). `node`: the Surface reads the node and its
# ambient() adds (0, 0.5, 0); `disp`: a Displacement reads the node, the Surface's ambient() is (0, 0.5, 0); `none`, `plain` and `unref` are the
# controls that passed before the fix (no node, a node with no ambient() call, a bound node nothing references).
function(nw_ambient_test name scene)
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${scene}.rib ${scene}.tif 0 0 0.01 ${ARGN}
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 120 LABELS "networks" ENVIRONMENT "${NW_ENV}")
endfunction()
set(NW_AMBIENT_KINDS node none plain unref disp)
foreach(kind ${NW_AMBIENT_KINDS})
    if(kind STREQUAL "node" OR kind STREQUAL "plain")
        set(want 0.25 0.5 0)
    else()
        set(want 0 0.5 0)
    endif()
    foreach(hider reyes raytrace)
        foreach(format ${NW_SPACE_FORMATS})
            nw_ambient_test(NetworkAmbient490_${kind}_${hider}_${format} ambient-${kind}-${hider}-${format} ${want})
        endforeach()
    endforeach()
endforeach()
if(OPENRENDER_HAVE_LLVM)
    foreach(hider reyes raytrace)
        foreach(pair rslo-node-slo-terminal slo-node-rslo-terminal)
            nw_ambient_test(NetworkAmbient490_node_${hider}_mixed_${pair} ambient-node-${hider}-mixed-${pair} 0.25 0.5 0)
        endforeach()
    endforeach()
endif()

# T057: Network_NoReferenceIsPlainInstance names no group type: it is built and registered now (green on arrival)
nw_executable(test_plain_instance test_plain_instance.cpp)
nw_test(Network_NoReferenceIsPlainInstance test_plain_instance LABELS state)

# ---- the in-process tests that need the group API (red-first: defined in the red block until T068 moved them out) ----------------------------------------
function(nw_phase4_in_process_tests)
    nw_executable(test_assembly test_assembly.cpp)
    foreach(spec "Diamond:Network_Assembly_Diamond" "Order:Network_Assembly_Order" "NodeWithReferences:Network_Assembly_NodeWithReferences"
            "OneKeyPerNode:Network_Identity_OneKeyPerNode" "SharedNode:Network_Identity_SharedNode" "Conversion:Network_Conversion_ColorPointLike"
            "Container:Network_Container_Rule" "ConsumerKeepsNode:Network_Scope_ConsumerKeepsNode" "RedefineAfterBind:Network_Scope_RedefineAfterBind"
            "PreWorldSurface:Network_Scope_PreWorldSurfaceWithReferencesKept" "PreWorldDisplacement:Network_Scope_PreWorldDisplacementAndBxdfWithReferencesKept"
            "ObjectBlock:Network_Scope_SurfaceInObjectBlock" "InstanceAndArchive:Network_Scope_InstanceAndArchiveKeepGroup")
        string(REPLACE ":" ";" parts ${spec})
        list(GET parts 0 section)
        list(GET parts 1 tname)
        nw_test(${tname} test_assembly LABELS state ARGS ${section})
    endforeach()
    nw_executable(test_lazy test_lazy.cpp)
    foreach(spec "Unread:Network_Lazy_UnreadNodeNeverRuns" "ReadOnlyByUnread:Network_Lazy_ReadOnlyByUnreadNever" "OncePerBatch:Network_Lazy_ReadNodeRunsOncePerBatch")
        string(REPLACE ":" ";" parts ${spec})
        list(GET parts 0 section)
        list(GET parts 1 tname)
        nw_test(${tname} test_lazy LABELS shading_parity TIMEOUT 300 ARGS ${section})
    endforeach()
    nw_executable(test_isolation test_isolation.cpp)
    nw_test(Network_Gate_Nesting test_isolation LABELS shading_parity ARGS GateNesting)
    nw_test(Network_Isolation_GlobalTable test_isolation LABELS shading_parity ARGS GlobalTable)
    nw_executable(test_hooks test_hooks.cpp)
    foreach(spec "UsedParameters:Network_UsedParameters_Union" "StaticForShading:Network_StaticForShading_Time" "PrimvarsBindTerminal:Network_PrimvarsBindTerminal"
            "MessagesReadTerminal:Network_MessagesReadTerminal" "SitesTakeGroup:Network_SitesTakeGroup")
        string(REPLACE ":" ";" parts ${spec})
        list(GET parts 0 section)
        list(GET parts 1 tname)
        nw_test(${tname} test_hooks LABELS "state;shading_parity" TIMEOUT 600 ARGS ${section})
    endforeach()
    set_property(TEST Network_StaticForShading_Time APPEND PROPERTY LABELS cellshading)
    # Specs 034 and 060: the group reports its layers' time globals, so a node or a terminal that reads time makes a still frame non-static; the .slo twin of the
    # test above, labelled with the 060 tests it extends (ShadingTime_ShadowStill_*)
    if(OPENRENDER_HAVE_LLVM)
        nw_test(Network_StaticForShading_Time_slo test_hooks LABELS "state;shading_parity;cellshading" TIMEOUT 600 ARGS StaticForShading slo)
    endif()
endfunction()
# T068: the group API exists, so the Phase 4 in-process tests are registered unconditionally
nw_phase4_in_process_tests()

# ---- Phase 5: the Bxdf takes per-point values (tasks.md T074 to T089) -------------------------------------------------------------------------------
# Red-first: the four programs lived in the red block until T086 moved them out. They link the shading library and read a tree consumer's trees in-process
# (bxdf_net_support.h); the test shaders are the Phase 4 nodes. Labels: networks plus bxdf and closures (the Bxdf and closure suites run them too).
function(nw_phase5_tests)
    nw_executable(test_bxdf_trees test_bxdf_trees.cpp)
    nw_test(NetworkBxdf_PerPointTrees_rslo test_bxdf_trees LABELS "bxdf;closures" TIMEOUT 300 ARGS PerPointTrees rslo)
    if(OPENRENDER_HAVE_LLVM)
        nw_test(NetworkBxdf_PerPointTrees_slo test_bxdf_trees LABELS "bxdf;closures" TIMEOUT 300 ARGS PerPointTrees slo)
        nw_test(NetworkBxdf_FormatsHashEqual test_bxdf_trees LABELS "bxdf;closures" TIMEOUT 600 ARGS FormatsHashEqual)
    endif()
    nw_test(NetworkBxdf_NoReferenceTreesUnchanged test_bxdf_trees LABELS "bxdf;closures" ARGS NoReferenceTrees)
    nw_test(NetworkBxdf_ColorSamplesLiteralOnly test_bxdf_trees LABELS "bxdf;closures" ARGS ColorSamples)
    nw_test(Network_Scope_PreWorldBxdfWithReferencesKept test_bxdf_trees LABELS "bxdf;state" ARGS PreWorld)
    nw_test(NetworkBxdf_NodesRunOncePerBatch test_bxdf_trees LABELS "bxdf;closures" ARGS NodesOncePerBatch)

    nw_executable(test_bxdf_clamp test_bxdf_clamp.cpp)
    foreach(spec "ClampOncePerFrame:NetworkBxdf_ClampOncePerFrame" "ClampOncePerFrameIor:NetworkBxdf_ClampOncePerFrame_Ior" "IorExclusiveMin:NetworkBxdf_IorExclusiveMin")
        string(REPLACE ":" ";" parts ${spec})
        list(GET parts 0 section)
        list(GET parts 1 tname)
        nw_test(${tname} test_bxdf_clamp LABELS "bxdf;closures" ARGS ${section})
    endforeach()

    nw_executable(test_bxdf_refusals test_bxdf_refusals.cpp)
    nw_test(NetworkBxdf_Refusals test_bxdf_refusals LABELS "bxdf;closures" ARGS Refusals)
    nw_test(NetworkBxdf_StatementOwnsItsValues test_bxdf_refusals LABELS "bxdf;closures" ARGS OwnsValues)

    nw_executable(test_bxdf_ir026 test_bxdf_ir026.cpp)
    nw_test(NetworkBxdf_NoConsumerIR026Identity test_bxdf_ir026 LABELS "bxdf;closures;shading_parity" TIMEOUT 600 ARGS NoConsumer)
    nw_test(NetworkBxdf_ModesNotGated test_bxdf_ir026 LABELS "bxdf;closures;closuremode" TIMEOUT 300 ARGS ModesNotGated)
    nw_test(Network_UsedParameters_BxdfConsumerOnly test_bxdf_ir026 LABELS "bxdf;closures;state" ARGS UsedParameters)
endfunction()
# T086: the Bxdf interface and the network exist, so the Phase 5 programs are registered unconditionally
nw_phase5_tests()

# ---- Phase 7: the documentation (tasks.md T103) ----------------------------------------------------------------------------------------------------
# Network_DocPaths: the RIB and bindings guides name Pattern and the connection string, the closure guide names the connected
# Bxdf parameters, every repository path of the new documentation exists. A cmake -P script over the developer documents (never the site), no git and no build tree.
add_test(NAME Network_DocPaths COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths.cmake)
set_tests_properties(Network_DocPaths PROPERTIES TIMEOUT 60 LABELS "networks;docs")
