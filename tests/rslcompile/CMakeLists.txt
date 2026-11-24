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
