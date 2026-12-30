# Spec 073 (binary RIB, RISpec 3.2 Appendix C): the tests of label `rib_binary`.
#
# `ctest --test-dir build -L '^rib_binary$'` runs every test registered here (a `-L` is a regular expression).
#
# The red-first convention of the other specs: a test of a phase is registered inside `if(OPENRENDER_073_RED_TESTS)` until the code it tests lands,
# so the tree stays buildable and green at every checkpoint. The option is ON only in a red-evidence configure (and by hand), then back OFF; the
# last code task of each phase moves that phase's tests out of the guard. A test that is green on arrival (the encoder's self-test) is registered
# outright. Phase 0 registers nothing behind the guard: the guard is declared here for Phase 1.
option(OPENRENDER_073_RED_TESTS "Spec 073: configure the binary RIB tests that are red until their phase" OFF)
# The fuzz harness is built in the sanitizer tree only (tasks T005, T029)
option(OPENRENDER_073_FUZZ "Spec 073: build the RIB fuzz harness" OFF)

# The include directories of a test that parses a scene: the same set tests/unit/rib_parse uses
set(RB_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output
    ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer ${CMAKE_SOURCE_DIR}/src/libshader/shading
    ${CMAKE_CURRENT_SOURCE_DIR})
# ORENDERHOME points at the source root, which has no .orenderrc: a RiBegin session reads no rendering defaults
set(RB_ENV "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR}")

# rb_executable(<target> <source> [LINK <libraries>...] [PARSER]): a program of this directory. PARSER adds the include directories of the parser
# and links the renderer library (the programs that parse a scene).
function(rb_executable target source)
    cmake_parse_arguments(RB "PARSER" "" "LINK" ${ARGN})
    add_executable(${target} ${source})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_link_libraries(${target} PRIVATE openrender_common_flags)
    if(RB_PARSER)
        target_include_directories(${target} PRIVATE ${RB_INCLUDES})
        target_link_libraries(${target} PRIVATE ribRender openrendercommon)
    else()
        target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    endif()
    if(RB_LINK)
        target_link_libraries(${target} PRIVATE ${RB_LINK})
    endif()
endfunction()

# --- Phase 0: the encoder written independently of the product's, and its self-test (T002, T003) -----------------------------------

# Green on arrival: the test-only Table C.1 encoder against bytes computed by hand. It includes no header of the product.
rb_executable(test_rib_binary_vector_encoder_selftest test_vector_encoder_selftest.cpp)
add_test(NAME RibBinary_VectorEncoderSelfTest COMMAND test_rib_binary_vector_encoder_selftest)
set_tests_properties(RibBinary_VectorEncoderSelfTest PROPERTIES TIMEOUT 60 LABELS "rib_binary;unit")

# --- Phase 0: the baseline program (T006) ------------------------------------------------------------------------------------------
# A program, not a test: ctest never runs it. It writes tests/rib_binary/baseline/ once and refuses to write into a directory that has a record.
rb_executable(rib_binary_baseline_capture baseline_capture.cpp PARSER)
add_custom_target(rib-binary-capture-baselines
    COMMAND ${CMAKE_COMMAND} -E env ${RB_ENV}
            $<TARGET_FILE:rib_binary_baseline_capture> ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/baseline
    DEPENDS rib_binary_baseline_capture
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMENT "Capturing the RIB text baselines (the call logs and the CRibOut bytes) into tests/rib_binary/baseline"
    VERBATIM)

# --- Phase 0: the fuzz harness skeleton (T005), built with -DOPENRENDER_073_FUZZ=ON only ---------------------------------------------
if(OPENRENDER_073_FUZZ)
    rb_executable(fuzz_rib fuzz_rib.cpp PARSER)
endif()
