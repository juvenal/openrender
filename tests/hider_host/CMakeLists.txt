# Spec 064 (hider host interface): the tests of label `hider_host` (ctest -L '^hider_host$'); the everyday run also carries `unit`.
#
#   HiderHost_Default            hiderHost() and hiderFilm() are never null; the default host answers End and does nothing; the default film holds nothing of a frame (HiderFilm_Default has the details)
#   HiderHost_Lifetime           the host is installed before the first hider and until the last is destroyed (a refused and an aborted frame too)
#   HiderHost_WorkEquivalence    the units nextWork answers equal the starting tree's dispatcher answers (fixtures/work-*.txt, B-4)
#   HiderHost_CommitOrder        the buckets commitBucket is given equal the starting tree's commit() calls (fixtures/commit-*.txt, B-5)
#   HiderHost_NetCommitSequence  the bytes a -P:N client receives equal the starting tree's (fixtures/net-reyes.bin, B-6); the lock is free before the send
#   HiderHost_RayFlags           the raytracingFlags of four frames equal the starting tree's (fixtures/rayflags.txt, B-7)
#   HiderHost_Drives_<hider>     each built-in hider, driven by a double host on a one-bucket frame
#   HiderHost_Drives_reyes_deep  the reyes hider on a deep shadow frame, driven by a double deep output (phase 5): one beginTile and one endTile per tile in bucket
#                                order, the tile's floats equal the core's own, the threshold is the film's, a refused tile ends cleanly, the deep statics poisoned
#   HiderHost_NoCoreReach        the same four with the statics of all the clusters poisoned (the set grew with the phases: work, send and ray flags, then the layout, the pixel filter and the deep shadow statics; final in phase 6)
#   HiderHost_NoCoreSymbols      no hider object has an undefined CRenderer or CRendererContext symbol (phase 6; check_no_core_symbols.cmake; the starting tree's objects have 43)
#   HiderHost_DocPaths           the guide DEVNOTES_DETAILS/HIDER_HOST.md against the headers, the architecture data, the registry and docs/constraints/064-hider-host-interface.txt (phase 8)
#   HiderHost_DocPaths_Mutation  the same check on 29 scratch copies, each broken in one place; every one must fail with the message of its break
#
# The real hiders are built through their registered tables, wrapped (hostDouble.cpp) so that a double host sits around them. The scenes in scenes/
# are copies of specs/064-hider-host-interface/tools/scenes (written by tools/gen_scenes.py: regenerate there and copy, never edit here).
#
# Every test runs in its own working directory (build/tests/hider_host/work/<ctest name>): the scenes and images they write never collide when
# ctest runs them in parallel. ORENDERHOME is the source root (no .orenderrc), SHADERS the build's compiled shaders and DISPLAYS the file driver.

set(HH_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../unit/registry)
set(HH_ENV "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")

# hh_executable(<target> <source>...)
function(hh_executable target)
    add_executable(${target} ${ARGN} hostDouble.cpp)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE ${HH_INCLUDES})
    target_compile_definitions(${target} PRIVATE HH_SCENES="${CMAKE_CURRENT_SOURCE_DIR}/scenes" HH_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    target_link_libraries(${target} PRIVATE ribRender libshader_shading openrendercommon)
    add_dependencies(${target} openrender_shaders)
endfunction()

# hh_test(<ctest name> <executable> [TIMEOUT s] [ARGS ...])
function(hh_test name exe)
    cmake_parse_arguments(ARG "" "TIMEOUT" "ARGS" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "hider_host;unit" ENVIRONMENT "${HH_ENV}")
endfunction()

hh_executable(test_hider_host_default test_hider_host_default.cpp)
hh_test(HiderHost_Default test_hider_host_default)

hh_executable(test_hider_host_lifetime test_hider_host_lifetime.cpp)
hh_test(HiderHost_Lifetime test_hider_host_lifetime)

hh_executable(test_hider_host_replay test_hider_host_replay.cpp)
hh_test(HiderHost_WorkEquivalence test_hider_host_replay TIMEOUT 600 ARGS work)
hh_test(HiderHost_CommitOrder test_hider_host_replay TIMEOUT 600 ARGS commit)

hh_executable(test_hider_host_net test_hider_host_net.cpp)
hh_test(HiderHost_NetCommitSequence test_hider_host_net)

hh_executable(test_hider_host_rayflags test_hider_host_rayflags.cpp)
hh_test(HiderHost_RayFlags test_hider_host_rayflags)

hh_executable(test_hider_host_drives test_hider_host_drives.cpp)
foreach(hider reyes zbuffer raytrace photon)
    hh_test(HiderHost_Drives_${hider} test_hider_host_drives ARGS drives ${hider})
endforeach()
hh_test(HiderHost_Drives_reyes_deep test_hider_host_drives TIMEOUT 600 ARGS deep)
hh_test(HiderHost_NoCoreReach test_hider_host_drives ARGS noreach)

# HiderHost_NoCoreSymbols (phase 6): no hider object names a CRenderer or CRendererContext symbol (check_no_core_symbols.cmake; the starting tree's
# objects count 43, oracle/undefined-base-*.txt). It reads the objects of the build, so it runs after a complete build.
add_test(NAME HiderHost_NoCoreSymbols
    COMMAND ${CMAKE_COMMAND} -DOBJECT_DIR=${CMAKE_BINARY_DIR}/src/ri/CMakeFiles/ribRender_obj.dir/hiders
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_no_core_symbols.cmake)
set_tests_properties(HiderHost_NoCoreSymbols PROPERTIES TIMEOUT 120 LABELS "hider_host;unit")

# HiderHost_DocPaths (phase 8, FR-018): the guide DEVNOTES_DETAILS/HIDER_HOST.md against the headers, the architecture data, the registry and the constraints file
# docs/constraints/064-hider-host-interface.txt (check_doc_paths.cmake); HiderHost_DocPaths_Mutation runs it on 29 scratch copies, each broken in one place
# (check_doc_paths_mutation.cmake; the scratch tree is under the build tree). Neither reads the build, a release file or anything under specs/.
add_test(NAME HiderHost_DocPaths COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths.cmake)
add_test(NAME HiderHost_DocPaths_Mutation COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
    -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/work/HiderHost_DocPaths_Mutation -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths_mutation.cmake)
set_tests_properties(HiderHost_DocPaths HiderHost_DocPaths_Mutation PROPERTIES TIMEOUT 180 LABELS "hider_host;unit")
