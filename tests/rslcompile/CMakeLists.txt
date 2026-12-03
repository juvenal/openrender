# Spec 043 (the shader compiler library): the rslcompile tests. Label `rslcompile` on every test here (ctest -L rslcompile).
#
# Phase 0 holds the scaffold and the characterization of the unchanged `oshader`:
#   * Oshader_Transcript: the output, exit status and output files of 40-odd `oshader` invocations (corpus/,
#     transcript_cases.cmake), compared with reference/<platform>/oshader_transcript.txt, which was captured on the tree
#     before the rewrite. It is green on that tree by construction; the rewrite (Phase 4) must keep it green, except for the
#     two preprocessor-error cases FR-032 changes on purpose (reviewed tasks).
#   * the capture targets or043-capture-transcript and or043-capture-pp. A capture writes a reference only if it does not
#     exist; it replaces one only when configured with -DOR043_RECAPTURE=ON (set by no task except the reviewed ones).
#
# Red-first convention (tasks.md "Conventions"), kept as spec 057's is: a test that cannot compile yet lives in its OWN
# executable inside `if(OPENRENDER_043_RED_TESTS)` (default OFF) so it never breaks the build or another test; its red
# evidence is the build failure of that one target. The task of the phase that creates the API moves the test out of the
# block. A test whose red state is a runtime difference is registered at once.
#
# Every test runs in its own working directory (build/tests/rslcompile/work/<ctest name>). No shader is added to shaders/:
# test-local sources live in corpus/, fixtures/ and fixtures/pp/.

option(OPENRENDER_043_RED_TESTS "Spec 043: configure rslcompile tests that are red until their phase (compile-failure red evidence only)" OFF)
option(OR043_RECAPTURE "Spec 043: let a capture target replace an existing reference (only the reviewed tasks set it)" OFF)
option(OPENRENDER_RSLCOMPILE_PACKAGE_TEST "Spec 043: register Compiler_PackageConsumerFHS (opt-in; builds and installs a second tree)" OFF)

if(APPLE)
    set(RSLC_PLATFORM macos)
else()
    set(RSLC_PLATFORM linux)
endif()
set(RSLC_REFERENCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/reference)
set(RSLC_WORK_ROOT ${CMAKE_CURRENT_BINARY_DIR}/work)

# The custom target every rslcompile test executable joins (it has no sources). Empty until Phase 1.
add_custom_target(rslcompile_tests)

# rslc_executable(<target> <source>...): an rslcompile test program. The library targets it links are added by the phase
# that creates them (none exists yet).
function(rslc_executable target)
    add_executable(${target} ${ARGN})
    target_compile_features(${target} PRIVATE cxx_std_20)
    add_dependencies(rslcompile_tests ${target})
endfunction()

# rslc_test(<ctest name> [EXECUTABLE <target> | COMMAND <cmd>...] [ARGS a...] [TIMEOUT s] [LABELS l...] [ENV k=v...])
function(rslc_test name)
    cmake_parse_arguments(ARG "" "EXECUTABLE;TIMEOUT" "COMMAND;ARGS;LABELS;ENV" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    set(work ${RSLC_WORK_ROOT}/${name})
    file(MAKE_DIRECTORY ${work})
    if(ARG_EXECUTABLE)
        add_test(NAME ${name} COMMAND ${ARG_EXECUTABLE} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    else()
        add_test(NAME ${name} COMMAND ${ARG_COMMAND} WORKING_DIRECTORY ${work})
    endif()
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "rslcompile;${ARG_LABELS}")
    if(ARG_ENV)
        set_tests_properties(${name} PROPERTIES ENVIRONMENT "${ARG_ENV}")
    endif()
endfunction()

# The oshader transcript (its scratch directory is a subdirectory of the test's working directory: the runner removes and
# recreates it, and a removed working directory breaks the child processes on Linux). The `--jit` cases have a JIT and a no-JIT expected text (the build's OPENRENDER_HAVE_LLVM picks).
if(OPENRENDER_HAVE_LLVM)
    set(RSLC_HAVE_LLVM ON)
else()
    set(RSLC_HAVE_LLVM OFF)
endif()

set(RSLC_TRANSCRIPT_ARGS
    -DOSHADER=$<TARGET_FILE:oshader>
    -DCASES_FILE=${CMAKE_CURRENT_SOURCE_DIR}/transcript_cases.cmake
    -DCASES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/corpus
    -DREFERENCE=${RSLC_REFERENCE_DIR}/${RSLC_PLATFORM}/oshader_transcript.txt
    -DREFERENCE_NOJIT=${RSLC_REFERENCE_DIR}/oshader_transcript_nojit.txt
    -DHAVE_LLVM=${RSLC_HAVE_LLVM}
    -DRECAPTURE=${OR043_RECAPTURE})

rslc_test(Oshader_Transcript
    COMMAND ${CMAKE_COMMAND} -DMODE=compare ${RSLC_TRANSCRIPT_ARGS}
            -DWORK=${RSLC_WORK_ROOT}/Oshader_Transcript/run -P ${CMAKE_CURRENT_SOURCE_DIR}/run_transcript.cmake
    TIMEOUT 600)

add_custom_target(or043-capture-transcript
    COMMAND ${CMAKE_COMMAND} -DMODE=capture ${RSLC_TRANSCRIPT_ARGS}
            -DWORK=${RSLC_WORK_ROOT}/capture-transcript -P ${CMAKE_CURRENT_SOURCE_DIR}/run_transcript.cmake
    DEPENDS oshader
    COMMENT "or043: capture the oshader transcript reference (writes only if absent)"
    VERBATIM)

# In a build without the JIT (-DOPENRENDER_ENABLE_JIT=OFF): the expected text of the `--jit` cases, which the JIT build cannot
# produce. Platform-independent, so one file (reference/oshader_transcript_nojit.txt) serves both platforms.
if(NOT OPENRENDER_HAVE_LLVM)
    add_custom_target(or043-capture-transcript-nojit
        COMMAND ${CMAKE_COMMAND} -DMODE=capture-nojit ${RSLC_TRANSCRIPT_ARGS}
                -DWORK=${RSLC_WORK_ROOT}/capture-transcript-nojit -P ${CMAKE_CURRENT_SOURCE_DIR}/run_transcript.cmake
        DEPENDS oshader
        COMMENT "or043: capture the no-JIT expected text of the --jit cases (writes only if absent)"
        VERBATIM)
endif()

# The preprocessor-error fixtures (FR-032): master's diagnostics for one source per kind. No Phase 0 test compares it;
# Compiler_PreprocessErrorsFail (Phase 2) compares the diagnostic text of the library's records with it.
add_custom_target(or043-capture-pp
    COMMAND ${CMAKE_COMMAND} -DMODE=capture
            -DOSHADER=$<TARGET_FILE:oshader>
            -DCASES_FILE=${CMAKE_CURRENT_SOURCE_DIR}/pp_cases.cmake
            -DCASES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/pp
            -DREFERENCE=${RSLC_REFERENCE_DIR}/${RSLC_PLATFORM}/pp_diagnostics.txt
            -DREFERENCE_NOJIT=
            -DHAVE_LLVM=${RSLC_HAVE_LLVM}
            -DRECAPTURE=${OR043_RECAPTURE}
            -DWORK=${RSLC_WORK_ROOT}/capture-pp -P ${CMAKE_CURRENT_SOURCE_DIR}/run_transcript.cmake
    DEPENDS oshader
    COMMENT "or043: capture the preprocessor-error diagnostics reference (writes only if absent)"
    VERBATIM)

# ---- Phase 1 (FR-025, FR-026): the symbol table of the renamed, export-limited library -----------------------------------------------
# Compiler_SymbolTable (research R4): the shared libRSLCompile exports only orRslc* (and something), and the static archive's strong
# globals meet no export of libRSLRuntime, libRSLInfo, libRIBCommon or libRIBShadeop. Written red first against libshader_compiler
# (10,438 exports, 37 and 36 collisions); registered against the real targets here (T041). The mutation runs
# (-DMUTATE=export-extra|collide|empty on a scratch copy of what nm read) are in validation.md.
find_program(OR043_NM nm)
rslc_test(Compiler_SymbolTable LABELS "link"
    COMMAND ${CMAKE_COMMAND} "-DNM=${OR043_NM}"
        "-DSHARED=$<TARGET_FILE:libRSLCompile>" "-DSTATIC=$<TARGET_FILE:libRSLCompile_static>"
        "-DRUNTIME=$<TARGET_FILE:libRSLRuntime>" "-DINFO=$<TARGET_FILE:libRSLInfo>"
        "-DCOMMON=$<TARGET_FILE:openrendercommon>" "-DSHADEOP=$<TARGET_FILE:openrendershadeop>"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_symbol_table.cmake
    TIMEOUT 300)

# ---- Phase 2 (FR-005 to FR-009, FR-017 to FR-019, FR-032): the C API ---------------------------------------------------------------
# One program per linkage (test_api: libRSLCompile; test_api_static: libRSLCompile_static), one mode per ctest entry (test_api.cpp).
# Written before the implementation: the red evidence is the link failure against the Phase 1 library, which exported orRslcApiVersion
# only (validation.md, T054). The tests whose API did not exist at all (the quiet version check, the thread-local sink) are red by
# compile failure and were behind OPENRENDER_043_RED_TESTS (tests/unit/common/CMakeLists.txt).
set(RSLC_FIXTURES ${CMAKE_CURRENT_SOURCE_DIR}/fixtures)
set(RSLC_ORPLUGIN_DIR ${CMAKE_SOURCE_DIR}/src/include)

rslc_executable(rslc_test_api test_api.cpp)
target_include_directories(rslc_test_api PRIVATE ${RSLC_ORPLUGIN_DIR})
target_link_libraries(rslc_test_api PRIVATE libRSLCompile)
rslc_executable(rslc_test_api_static test_api.cpp)
target_include_directories(rslc_test_api_static PRIVATE ${RSLC_ORPLUGIN_DIR})
target_link_libraries(rslc_test_api_static PRIVATE libRSLCompile_static)
rslc_executable(rslc_test_cxx_wrapper test_cxx_wrapper.cpp)
target_include_directories(rslc_test_cxx_wrapper PRIVATE ${RSLC_ORPLUGIN_DIR})
target_compile_options(rslc_test_cxx_wrapper PRIVATE -Wall -Wextra -Werror)
target_link_libraries(rslc_test_cxx_wrapper PRIVATE libRSLCompile)
if(OPENRENDER_HAVE_LLVM)
    target_compile_definitions(rslc_test_api PRIVATE RSLC_TEST_HAVE_LLVM=1)
endif()

# the preprocessor-error fixtures are compiled by their bare file names (so master's text, which carries the name as given, is
# comparable): from a copy in the test's own working directory
file(MAKE_DIRECTORY ${RSLC_WORK_ROOT}/Compiler_PreprocessErrorsFail)
file(COPY ${RSLC_FIXTURES}/pp/ DESTINATION ${RSLC_WORK_ROOT}/Compiler_PreprocessErrorsFail)

function(rslc_api_test name mode)
    cmake_parse_arguments(ARG "STATIC" "" "ARGS;DEPENDS" ${ARGN})
    set(exe rslc_test_api)
    if(ARG_STATIC)
        set(exe rslc_test_api_static)
    endif()
    rslc_test(${name} EXECUTABLE ${exe} ARGS ${mode} ${RSLC_FIXTURES} ${ARG_ARGS} TIMEOUT 600 LABELS "rslcompile_api")
    if(ARG_DEPENDS)
        add_dependencies(${exe} ${ARG_DEPENDS})
    endif()
endfunction()

rslc_api_test(Compiler_ApiVersion version)
rslc_api_test(Compiler_ApiStructSize structsize)
rslc_api_test(Compiler_Capabilities capabilities)
rslc_api_test(Compiler_CapabilitiesStatic capabilities-static STATIC)
rslc_api_test(Compiler_Diagnostics diagnostics)
rslc_api_test(Compiler_DiagnosticCap cap)
rslc_api_test(Compiler_ShadeopMessagesCaptured shadeop ARGS ${CMAKE_BINARY_DIR}/tests/plugins/shadeop/legacy DEPENDS plugin_shadeop_legacy)
rslc_api_test(Compiler_PreprocessErrorsFail preprocess ARGS ${RSLC_REFERENCE_DIR}/${RSLC_PLATFORM}/pp_diagnostics.txt)
set_tests_properties(Compiler_PreprocessErrorsFail PROPERTIES WORKING_DIRECTORY ${RSLC_WORK_ROOT}/Compiler_PreprocessErrorsFail)
rslc_api_test(Compiler_NoExitCorpus noexit ARGS ${RSLC_FIXTURES}/bad)

rslc_test(Compiler_CxxWrapper EXECUTABLE rslc_test_cxx_wrapper ARGS ${RSLC_FIXTURES}/diag/clean.sl ${RSLC_FIXTURES}/diag/two_records.sl
    LABELS "rslcompile_api")
rslc_test(Compiler_HeaderStrictC17
    COMMAND ${CMAKE_COMMAND} "-DCOMPILER=${CMAKE_C_COMPILER}" "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DPUBLIC_DIR=${CMAKE_SOURCE_DIR}/src/libshader/compiler/public" "-DORPLUGIN_DIR=${RSLC_ORPLUGIN_DIR}"
        "-DWORK=${RSLC_WORK_ROOT}/Compiler_HeaderStrictC17/run" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_header.cmake)
rslc_test(Compiler_NoGit
    COMMAND ${CMAKE_COMMAND} "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_no_git.cmake)

# ---- Phase 3 (FR-010 to FR-013, FR-019, FR-020, FR-021, SC-006, SC-008): memory, atomic output, no hidden input, the lock ---------------
# Written before the implementation (validation.md, T070 holds the red evidence of each).
#
# Compiler_NoExitGrep scans every library source (src/libshader/compiler and the generated parser and lexer of the build tree) with no
# exclusion but noexit_allowlist.txt. It carries the `architecture` label too: it is red until T075 (llvmEmitter.cpp's prints).
add_executable(rslc_noexit_grep noexit_grep.cpp)
target_compile_features(rslc_noexit_grep PRIVATE cxx_std_20)
add_dependencies(rslcompile_tests rslc_noexit_grep)
rslc_test(Compiler_NoExitGrep LABELS "architecture"
    COMMAND $<TARGET_FILE:rslc_noexit_grep> --allowlist ${CMAKE_CURRENT_SOURCE_DIR}/noexit_allowlist.txt
        --root ${CMAKE_SOURCE_DIR}/src/libshader/compiler
        --file ${CMAKE_BINARY_DIR}/src/libshader/compiler/lex.rslc.cpp --file ${CMAKE_BINARY_DIR}/src/libshader/compiler/rslc_generated.cpp
    TIMEOUT 120)

# The library tests of Phase 3 (test_phase3.cpp: one program, one mode per ctest entry; test_oom.cpp: its own program, which replaces the
# global operator new and links the internal archive so the C hook and the replacement live in one image).
set(RSLC_SHADER_BUILD_DIR ${CMAKE_BINARY_DIR}/shaders)
set(RSLC_PLUGIN_SHADEOP ${CMAKE_BINARY_DIR}/tests/plugins/shadeop)
# SC-008 (decided at Checkpoint 0, T015; validation.md): the growth between compile 100 and compile 1,000 stays under 32 MB on macOS
# and 65 MB on Linux (each twice today's growth: 16.2 MB and 32.3 MB). 32 * 1024 and 65 * 1024 KB. The numbers are the maintainer's,
# provisional until confirmed or lowered against the growth the first green run measures; never raised to make a test pass.
if(APPLE)
    set(RSLC_REPEAT_GROWTH_KB 32768)
else()
    set(RSLC_REPEAT_GROWTH_KB 66560)
endif()

rslc_executable(rslc_test_phase3 test_phase3.cpp)
target_include_directories(rslc_test_phase3 PRIVATE ${CMAKE_SOURCE_DIR}/src/libshader/compiler/public ${RSLC_ORPLUGIN_DIR})
target_link_libraries(rslc_test_phase3 PRIVATE libRSLCompile Threads::Threads)
add_dependencies(rslc_test_phase3 openrender_shaders openrender_probe_shaders plugin_shadeop_probe)

set(RSLC_PHASE3_ARGS
    --shaders=${CMAKE_SOURCE_DIR}/shaders --includes=${CMAKE_SOURCE_DIR}/shaders/includes --objects=${RSLC_SHADER_BUILD_DIR}
    --test-shaders=${OPENRENDER_PROBE_SHADER_SOURCE_DIR} --test-objects=${OPENRENDER_PROBE_SHADER_DIR}
    --references=${CMAKE_SOURCE_DIR}/tests/shaders/references
    --hashes=${CMAKE_SOURCE_DIR}/src/libshader/tests/reference/${RSLC_PLATFORM}/shaders.sha256
    --probe=${CMAKE_SOURCE_DIR}/tests/plugins/shadeop/probe.sl --probe-two=${CMAKE_SOURCE_DIR}/tests/plugins/shadeop/probe_two.sl
    --probe-objects=${RSLC_PLUGIN_SHADEOP}/shaders
    --shadeop-a=${RSLC_PLUGIN_SHADEOP}/missing_exec --shadeop-b=${RSLC_PLUGIN_SHADEOP}/has_exec --shadeop-legacy=${RSLC_PLUGIN_SHADEOP}/legacy
    --growth-kb=${RSLC_REPEAT_GROWTH_KB})

foreach(_mode bytes137:Compiler_Bytes137 samename:Compiler_SameBytesAnyName order:Compiler_OrderIndependence nopartial:Compiler_NoPartialOutput
              noenv:Compiler_NoEnvironment concurrency:Compiler_Concurrency repeat:Compiler_RepeatMemory repeatfailing:Compiler_RepeatMemoryFailing)
    string(REPLACE ":" ";" _parts ${_mode})
    list(GET _parts 0 _m)
    list(GET _parts 1 _n)
    set(_timeout 600)
    rslc_test(${_n} EXECUTABLE rslc_test_phase3 ARGS ${_m} ${RSLC_PHASE3_ARGS} TIMEOUT ${_timeout} LABELS "rslcompile_phase3")
endforeach()

rslc_executable(rslc_test_oom test_oom.cpp)
target_include_directories(rslc_test_oom PRIVATE ${CMAKE_SOURCE_DIR}/src/libshader/compiler ${CMAKE_SOURCE_DIR}/src/libshader/compiler/public ${RSLC_ORPLUGIN_DIR})
target_link_libraries(rslc_test_oom PRIVATE libRSLCompile_internal)
rslc_test(Compiler_OutOfMemory EXECUTABLE rslc_test_oom TIMEOUT 1500 LABELS "rslcompile_phase3")

# ---- Phase 4 (FR-003, FR-014, FR-024, FR-032, SC-003, SC-007, US6): oshader over the library --------------------------------------------
# Written before the rewrite (validation.md, T084 to T087 hold the red evidence). No captured reference: the expectations are hand-written.
rslc_test(Oshader_PublicApiOnly LABELS "architecture"
    COMMAND ${CMAKE_COMMAND} "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}/src/oshader" "-DLINK_LIBRARIES=$<TARGET_PROPERTY:oshader,LINK_LIBRARIES>"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_oshader_public_api.cmake
    TIMEOUT 60)
rslc_test(Oshader_StdOption
    COMMAND ${CMAKE_COMMAND} "-DOSHADER=$<TARGET_FILE:oshader>" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/corpus/clean.sl"
        "-DWORK=${RSLC_WORK_ROOT}/Oshader_StdOption/run" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_oshader_std_option.cmake
    TIMEOUT 120)
rslc_test(Oshader_DiagnosticsJson
    COMMAND ${CMAKE_COMMAND} "-DOSHADER=$<TARGET_FILE:oshader>" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/diag/two_records.sl"
        "-DWORK=${RSLC_WORK_ROOT}/Oshader_DiagnosticsJson/run" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_oshader_diagnostics_json.cmake
    TIMEOUT 120)
rslc_test(Oshader_PreprocessExit2
    COMMAND ${CMAKE_COMMAND} "-DOSHADER=$<TARGET_FILE:oshader>" "-DFIXTURES=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/pp"
        "-DREFERENCE=${RSLC_REFERENCE_DIR}/${RSLC_PLATFORM}/pp_diagnostics.txt"
        "-DWORK=${RSLC_WORK_ROOT}/Oshader_PreprocessExit2/run" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_oshader_preprocess_exit2.cmake
    TIMEOUT 300)

# ---- Phase 5 (FR-014, FR-015, FR-022, FR-023, SC-005, US4, US5): language level and compile-time metadata --------------------------------
# Written before the implementation (validation.md, T106 holds the red evidence).
rslc_executable(rslc_test_language test_language.cpp)
target_include_directories(rslc_test_language PRIVATE ${CMAKE_SOURCE_DIR}/src/libshader/compiler/public ${RSLC_ORPLUGIN_DIR})
target_link_libraries(rslc_test_language PRIVATE libRSLCompile)
set(RSLC_LANGUAGE_ARGS --shaders=${CMAKE_SOURCE_DIR}/shaders --test-shaders=${OPENRENDER_PROBE_SHADER_SOURCE_DIR} --includes=${CMAKE_SOURCE_DIR}/shaders/includes
    --fixtures=${CMAKE_CURRENT_SOURCE_DIR}/fixtures --rsl2=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/rsl2)
rslc_test(Compiler_Detection EXECUTABLE rslc_test_language ARGS detection ${RSLC_LANGUAGE_ARGS} TIMEOUT 600 LABELS "rslcompile_language")
rslc_test(Compiler_Rsl2Refused EXECUTABLE rslc_test_language ARGS refused ${RSLC_LANGUAGE_ARGS} TIMEOUT 300 LABELS "rslcompile_language")
rslc_test(Compiler_ForceRsl1 EXECUTABLE rslc_test_language ARGS forcersl1 ${RSLC_LANGUAGE_ARGS} TIMEOUT 300 LABELS "rslcompile_language")

# One program that links libRSLCompile AND libRSLInfo (FR-026 allows it: the compiler's parser prefix is rslc, the inspection parser's rslo).
rslc_executable(rslc_test_metadata test_metadata.cpp)
target_include_directories(rslc_test_metadata PRIVATE ${CMAKE_SOURCE_DIR}/src/libshader/compiler/public ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(rslc_test_metadata PRIVATE libRSLCompile libRSLInfo openrendercommon)
rslc_test(Compiler_MetadataEqualsReader EXECUTABLE rslc_test_metadata
    ARGS --shaders=${CMAKE_SOURCE_DIR}/shaders --test-shaders=${OPENRENDER_PROBE_SHADER_SOURCE_DIR} --includes=${CMAKE_SOURCE_DIR}/shaders/includes --work=${RSLC_WORK_ROOT}/Compiler_MetadataEqualsReader/objects --extra=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/metadata
    TIMEOUT 900 LABELS "rslcompile_metadata")
rslc_test(Compiler_MetadataMirror LABELS "rslcompile_metadata"
    COMMAND ${CMAKE_COMMAND} "-DINTERNAL_HEADER=${CMAKE_SOURCE_DIR}/src/libshader/include/openrender/ShaderMetadata.h"
        "-DC_HEADER=${CMAKE_SOURCE_DIR}/src/libshader/compiler/public/RSLCompile.h"
        "-DMAP=${CMAKE_SOURCE_DIR}/src/libshader/compiler/public/metadata-mirror.txt" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_metadata_mirror.cmake
    TIMEOUT 60)

rslc_test(Oshader_StdOptionRsl2 LABELS "rslcompile_language"
    COMMAND ${CMAKE_COMMAND} "-DOSHADER=$<TARGET_FILE:oshader>" "-DCLASS_SHADER=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/rsl2/class.sl"
        "-DRSL1_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/corpus/clean.sl" "-DWORK=${RSLC_WORK_ROOT}/Oshader_StdOptionRsl2/run"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_oshader_std_rsl2.cmake
    TIMEOUT 120)

# ---- Phase 6 (FR-004, FR-027, FR-028, SC-002, US3): the installed package, consumed from outside the tree ----------------------------------------
# Compiler_PackageConsumer: DESTDIR=<build>/or043-install cmake --install <build> (never --prefix: GitHub #23), then tests/rslcompile/consumer built four
# ways (shared, Static, and the two old aliases) as C17 and C++20; the objects equal oshader's; the loaded images come from the DESTDIR. It needs the
# whole build tree (an install does), so it is not a dependency of rslcompile_tests: build `all` first.
# Compiler_PackageConsumerFHS (opt-in, -DOPENRENDER_RSLCOMPILE_PACKAGE_TEST=ON; the name is kept): the same from a scratch second tree configured with
# the layout OPPOSITE to this tree's (FHS on macOS, self-contained on Linux, whose main tree is FHS). It builds a second copy of the tree.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(RSLC_PACKAGE_JOBS 4)
else()
    set(RSLC_PACKAGE_JOBS 2)
endif()
set(RSLC_PACKAGE_ARGS
    -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
    -DBUILD_DIR=${CMAKE_BINARY_DIR}
    -DCONSUMER_DIR=${CMAKE_CURRENT_SOURCE_DIR}/consumer
    -DPROBE=${CMAKE_CURRENT_SOURCE_DIR}/corpus/clean.sl
    -DOSHADER=$<TARGET_FILE:oshader>
    -DINSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
    -DHAVE_LLVM=${RSLC_HAVE_LLVM}
    -DJOBS=${RSLC_PACKAGE_JOBS})
if(CMAKE_GENERATOR)
    list(APPEND RSLC_PACKAGE_ARGS "-DGENERATOR=${CMAKE_GENERATOR}")
endif()

rslc_test(Compiler_PackageConsumer LABELS "rslcompile_package"
    COMMAND ${CMAKE_COMMAND} -DMODE=everyday ${RSLC_PACKAGE_ARGS} -DWORK_DIR=${RSLC_WORK_ROOT}/Compiler_PackageConsumer/run
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_package_consumer.cmake
    TIMEOUT 1200)

if(OPENRENDER_RSLCOMPILE_PACKAGE_TEST)
    rslc_test(Compiler_PackageConsumerFHS LABELS "rslcompile-package"
        COMMAND ${CMAKE_COMMAND} -DMODE=opposite ${RSLC_PACKAGE_ARGS} -DWORK_DIR=${CMAKE_BINARY_DIR}/or043-package-fhs
                -P ${CMAKE_CURRENT_SOURCE_DIR}/run_package_consumer.cmake
        TIMEOUT 14400)
endif()

# ---- Phase 7 (FR-029, SC-009): the developer guide, the site page and the header quote one version history ----------------------------------------
rslc_test(Compiler_DocPaths
    COMMAND ${CMAKE_COMMAND}
        "-DDOCS=DEVNOTES_DETAILS/COMPILER_LIBRARY.md|docs/site/content/manual/reference/compiler-library.md"
        -DHEADER=${CMAKE_SOURCE_DIR}/src/libshader/compiler/public/RSLCompile.h
        -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths.cmake
    TIMEOUT 60)
