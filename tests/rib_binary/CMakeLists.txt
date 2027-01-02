# Spec 073 (binary RIB, RISpec 3.2 Appendix C): the tests of label `rib_binary`.
#
# `ctest --test-dir build -L '^rib_binary$'` runs every test registered here (a `-L` is a regular expression).
#
# The red-first convention of the other specs: a test of a phase is registered inside `if(OPENRENDER_073_RED_TESTS)` until the code it tests lands,
# so the tree stays buildable and green at every checkpoint. The option is ON only in a red-evidence configure (and by hand), then back OFF; the
# last code task of each phase moves that phase's tests out of the guard. A test that is green on arrival (the encoder's self-test) is registered
# outright. Phase 1's tests are out of the guard; the later phases' tests go behind it until their code lands.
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

# --- Phase 0 and 1: the fuzz harness (T005, T017), built with -DOPENRENDER_073_FUZZ=ON only -----------------------------------------------
# The smoke run: 2000 generated inputs (the seeds and mutations of a fixed random sequence), each parsed in a child with a memory and a time cap.
if(OPENRENDER_073_FUZZ)
    rb_executable(fuzz_rib fuzz_rib.cpp PARSER)
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work/fuzz)
    add_test(NAME RibBinary_Fuzz_Smoke
             COMMAND $<TARGET_FILE:fuzz_rib> ${CMAKE_CURRENT_BINARY_DIR}/work/fuzz --generate 2000 1)
    set_tests_properties(RibBinary_Fuzz_Smoke PROPERTIES TIMEOUT 1800 LABELS "rib_binary;fuzz"
                         ENVIRONMENT "${RB_ENV}")
endif()

# --- Phase 1: the reader (T009 to T017) --------------------------------------------------------------------------------------------
find_package(ZLIB REQUIRED)

# rb_cases(<program> <source> <timeout> [LINK <libraries>...] CASES <case>...): one program with one ctest entry per case,
# `RibBinary_<Prefix>_<case>`; the prefix is the program's PREFIX argument.
function(rb_cases target source prefix timeout)
    cmake_parse_arguments(RBC "" "" "LINK;CASES" ${ARGN})
    rb_executable(${target} ${source} PARSER LINK ZLIB::ZLIB ${RBC_LINK})
    target_compile_definitions(${target} PRIVATE RB_WORK_ROOT="${CMAKE_CURRENT_BINARY_DIR}/work" RB_SOURCE_ROOT="${CMAKE_SOURCE_DIR}")
    foreach(case ${RBC_CASES})
        add_test(NAME RibBinary_${prefix}_${case} COMMAND ${target} ${case})
        set_tests_properties(RibBinary_${prefix}_${case} PROPERTIES TIMEOUT ${timeout} LABELS "rib_binary" ENVIRONMENT "${RB_ENV}")
    endforeach()
endfunction()

# T015, green on arrival: a text file reads as it did (FR-027). macOS only: the baselines are macOS's, the program skips elsewhere.
rb_cases(test_rib_binary_text_unchanged test_text_unchanged.cpp TextUnchanged 900 CASES Scenes_0 Scenes_1 Scenes_2 Scenes_3 Scenes_4 Scenes_5 Scenes_6 Scenes_7
         FullRecords ByteClass RawControlBytes)
foreach(case Scenes_0 Scenes_1 Scenes_2 Scenes_3 Scenes_4 Scenes_5 Scenes_6 Scenes_7 FullRecords ByteClass RawControlBytes)
    set_tests_properties(RibBinary_TextUnchanged_${case} PROPERTIES SKIP_RETURN_CODE 77)
endforeach()

# The tests of the reader (phase 1)
rb_cases(test_rib_binary_values test_values.cpp Values 300
         CASES Integers FixedPoint Single Double FloatArrays Strings NonFinite NegativeZero RequestsAndTokens)
rb_cases(test_rib_binary_mixed test_mixed.cpp Mixed 300 LINK ribpreview
         CASES TextAndBinary Gzip Stdin Descriptor Pipe RunProgramMarker DelayedReadArchive OrenderRc Preview ReadArchiveForms)
rb_cases(test_rib_binary_chunks test_chunks.cpp Chunks 600 CASES 1 2 3 7 4096 GzipFlushEveryByte TruncateEveryOffset)
rb_cases(test_rib_binary_errors test_errors.cpp Errors 300
         CASES BadToken BadRipCode BadStringToken ProtocolBotch OneMessageEach Codes Resync ResyncMixedKinds HandlerAbort EmbeddedNul)
rb_cases(test_rib_binary_limits test_limits.cpp Limits 1800 CASES String Array Order PeakAllocation FullSize)
rb_cases(test_rib_binary_tables test_tables.cpp Tables 300 CASES PerFile SameCodeTwoFiles SecondParseEmpty Redefinition RequestCap TokenNamespaces)
rb_cases(test_rib_binary_readarchive_name test_readarchive_name.cpp ReadArchiveName 300 CASES 255 256 257 4096)

# GitHub #538: a text string that starts with a NUL byte writes nothing before its block
rb_cases(test_rib_binary_nul_string test_nul_string.cpp NulString 300 CASES First AfterText Ordinary)

# --- Phase 2: the writer (T033 to T041) ------------------------------------------------------------------------------------------
# Green since T050: the writer (T042 to T048) is in the tree, so these tests are registered outright.
rb_cases(test_rib_binary_writer_roundtrip test_writer_roundtrip.cpp WriterRoundtrip 900
         CASES Corpus_0 Corpus_1 Corpus_2 Corpus_3 Corpus_4 Corpus_5 Corpus_6 Corpus_7 Gzip Families Coverage)
rb_cases(test_rib_binary_writer_policy test_writer_policy.cpp WriterPolicy 900
         CASES IntegerBytes IntegerRange NonIntegral FloatBits Arrays ArrayLengthFields StringForms RequestCodes RequestNamesNotLetters
               StringTokens TokenNamespaces TokenTableFull FreshTables TypeMismatch)
rb_cases(test_rib_binary_writer_large test_writer_large.cpp WriterLarge 600 CASES LongString BigArray ManyParameters)
rb_cases(test_rib_binary_writer_special test_writer_special.cpp WriterSpecial 900 CASES Comments RawRecords ArchiveBegin GzipBinary GzNames SizeRatio)
rb_cases(test_rib_binary_controls test_controls.cpp Controls 300
         CASES Precedence EnvUnknown OptionUnknown ReadAtCreation OptionBeforeAndInside RunProgramEnv)
# the renderer itself: the scene's Option "rib" is still an unknown option there (R13)
add_test(NAME RibBinary_Controls_OrenderUnknownOption COMMAND test_rib_binary_controls OrenderUnknownOption $<TARGET_FILE:orender>)
set_tests_properties(RibBinary_Controls_OrenderUnknownOption PROPERTIES TIMEOUT 300 LABELS "rib_binary" ENVIRONMENT "${RB_ENV}")
add_dependencies(test_rib_binary_controls orender)
rb_cases(test_rib_binary_vocabulary test_vocabulary.cpp Vocabulary 300 CASES Tokens Declared WriterDeclared)

# ribOutFormats.h in two translation units, one with HAVE_ZLIB and one without
rb_executable(test_rib_binary_format_list test_format_list.cpp)
target_sources(test_rib_binary_format_list PRIVATE format_list_zlib.cpp format_list_nozlib.cpp)
target_include_directories(test_rib_binary_format_list PRIVATE ${CMAKE_SOURCE_DIR}/src/ri/output)
foreach(case Zlib NoZlib)
    add_test(NAME RibBinary_FormatList_${case} COMMAND test_rib_binary_format_list ${case})
    set_tests_properties(RibBinary_FormatList_${case} PROPERTIES TIMEOUT 60 LABELS "rib_binary")
endforeach()

# --- Phase 3: `asciistyle` (T054 to T059) -------------------------------------------------------------------------------------------
# Green since T057: the style (T056) is in the tree, so these tests are registered outright.
rb_cases(test_rib_binary_asciistyle test_asciistyle.cpp AsciiStyle 900
         CASES Blocks Nested5 IfElse UnbalancedElse Default Wide BinaryIgnores Precedence UnknownEnv UnknownOption ReadBack)

# --- Phase 4: the `Geometry` statement reads a RIB Entity File (T060 to T069) ------------------------------------------------------
# Out of the guard since T067 (the reader, the two callers, the converted files and the move of the two test models landed).
rb_cases(test_rib_binary_geometry_entity test_geometry_entity.cpp GeometryEntity 600
         CASES Formats ExecutedAsWritten NoBoundNoHint Mismatch NoIdentifier NoBlock TwoBlocks Outside Unbalanced StrayEnd Deprecated
               WrapperNested Once Circular Depth32 CouldNotOpen Precision NestedParse ArchiveInside)
rb_cases(test_rib_binary_geometry_entity_preview test_geometry_entity_preview.cpp GeometryEntityPreview 600 LINK ribpreview
         CASES Formats ExecutedAsWritten Messages NothingElse)
rb_cases(test_rib_binary_geometry_files test_geometry_files.cpp GeometryFiles 1800
         CASES Shape RewrapHash WrappedEqualsEntity NotInstalled RealLoads)

# --- Phase 5: ribconvert (T070 to T073); registered always now that the program exists ---------------------------------------------------------------------------------------------
# The test support program: the call log of a file, the header mask and gunzip, for the scripts (a CMake script can neither parse a RIB nor
# read a gzip file). Built always; the tests that run it are registered below.
rb_executable(rib_binary_tool ribconvert_tool.cpp PARSER LINK ZLIB::ZLIB)
target_compile_definitions(rib_binary_tool PRIVATE RB_WORK_ROOT="${CMAKE_CURRENT_BINARY_DIR}/work" RB_SOURCE_ROOT="${CMAKE_SOURCE_DIR}")

# The program under test, by its path in the build tree (the tests directory is configured before src/, so the target is not known here)
set(RB_RIBCONVERT ${CMAKE_BINARY_DIR}/src/ribconvert/ribconvert)

# T070: the behaviour of the program, one entry per case
foreach(case RoundTrip BinaryIdempotent GzipOutput OutputForms FormatPrecedence CombinedShort DoubleDash AsciiAndBinary NoStyleFlag
             SeveralInputs Stdin Stdout ReadArchive ReadArchiveInline ReadArchiveSearch ReadArchiveLimits Verbatim Procedural Comments ExactNumbers
             Strings BinaryErrors MixedInput NoParser ExitStatus)
    add_test(NAME RibBinary_Ribconvert_${case}
             COMMAND ${CMAKE_COMMAND} -DCASE=${case} -DRIBCONVERT=${RB_RIBCONVERT} -DTOOL=$<TARGET_FILE:rib_binary_tool>
                     -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work/ribconvert/${case} -DSCENES=${CMAKE_CURRENT_SOURCE_DIR}/writer_scenes
                     -DEXITSTATUS_H=${CMAKE_SOURCE_DIR}/src/orender/exitStatus.h -P ${CMAKE_CURRENT_SOURCE_DIR}/test_ribconvert.cmake)
    set_tests_properties(RibBinary_Ribconvert_${case} PROPERTIES TIMEOUT 300 LABELS "rib_binary")
endforeach()

# T071: the help and the man page
foreach(case Help ManPage ManPage_Mutation)
    add_test(NAME RibBinary_RibconvertHelp_${case}
             COMMAND ${CMAKE_COMMAND} -DCASE=${case} -DRIBCONVERT=${RB_RIBCONVERT} -DMAN=${CMAKE_SOURCE_DIR}/man/ribconvert.1
                     -DEXITSTATUS_H=${CMAKE_SOURCE_DIR}/src/orender/exitStatus.h
                     -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work/ribconvert_help/${case} -P ${CMAKE_CURRENT_SOURCE_DIR}/test_ribconvert_help.cmake)
    set_tests_properties(RibBinary_RibconvertHelp_${case} PROPERTIES TIMEOUT 120 LABELS "rib_binary")
endforeach()

# T072: what the program is linked with (the target's own link libraries, read at generate time) and what it loads
foreach(case Link Mutation)
    add_test(NAME RibBinary_RibconvertDeps_${case}
             COMMAND ${CMAKE_COMMAND} -DCASE=${case} -DRIBCONVERT=${RB_RIBCONVERT} -DBUILD_DIR=${CMAKE_BINARY_DIR}
                     "-DLINK_LIBRARIES=$<JOIN:$<TARGET_PROPERTY:ribconvert,LINK_LIBRARIES>,|>" -P ${CMAKE_CURRENT_SOURCE_DIR}/test_ribconvert_deps.cmake)
    set_tests_properties(RibBinary_RibconvertDeps_${case} PROPERTIES TIMEOUT 120 LABELS "rib_binary")
endforeach()

# T073: every scene of tests/visual (the names add_visual_test appends to OPENRENDER_VISUAL_SCENES), converted to binary RIB, renders the
# same bytes. They carry the label rib_binary_visual only, so `-L '^rib_binary$'` does not run them and `-L '^rib_binary_visual$' -j2` does; the
# one that takes more than 14 s is in tests/ci/nightly-only.txt
get_property(RB_VISUAL_SCENES GLOBAL PROPERTY OPENRENDER_VISUAL_SCENES)
foreach(scene ${RB_VISUAL_SCENES})
    add_test(NAME RibBinary_Visual_${scene}
             COMMAND ${CMAKE_COMMAND} -DSCENE=${scene} -DCTEST=${CMAKE_CTEST_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR}
                     -DRIBCONVERT=${RB_RIBCONVERT} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work/visual/${scene}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/test_visual_binary.cmake)
    set_tests_properties(RibBinary_Visual_${scene} PROPERTIES TIMEOUT 3600 LABELS "rib_binary_visual")
    if("${scene}" MATCHES "-slo$" AND NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(RibBinary_Visual_${scene} PROPERTIES DISABLED TRUE) # the scene itself is disabled without the JIT
    endif()
endforeach()
# the two lists agree: every Visual_ test run by test_visual_render is a scene of the list, and the other way round
string(REPLACE ";" "|" RB_VISUAL_SCENES_JOINED "${RB_VISUAL_SCENES}")
add_test(NAME RibBinary_Visual_registry
         COMMAND ${CMAKE_COMMAND} -DSCENE=registry "-DSCENES=${RB_VISUAL_SCENES_JOINED}" -DCTEST=${CMAKE_CTEST_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR}
                 -DRIBCONVERT=${RB_RIBCONVERT} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work/visual/registry
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/test_visual_binary.cmake)
set_tests_properties(RibBinary_Visual_registry PROPERTIES TIMEOUT 300 LABELS "rib_binary_visual")
# the mixed stream: a text head and a binary tail (cut at the first WorldBegin) in one file
add_test(NAME RibBinary_Visual_mixed
         COMMAND ${CMAKE_COMMAND} -DSCENE=mixed -DBASE=teapot-matte-reyes -DCTEST=${CMAKE_CTEST_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR}
                 -DRIBCONVERT=${RB_RIBCONVERT} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/work/visual/mixed
                 -P ${CMAKE_CURRENT_SOURCE_DIR}/test_visual_binary.cmake)
set_tests_properties(RibBinary_Visual_mixed PROPERTIES TIMEOUT 3600 LABELS "rib_binary_visual")

# --- Phase 6: the Python and Lua bindings take the output controls and write binary RIB themselves (T084 to T091; FR-026) -------------------------------------------------
# The drivers and the call lists are in bindings/ (drive.py and drive.lua read the same lists, so that both bindings make the same calls). A language is
# tested only where its interpreter is found (as tests/bindings does); binary output needs Lua 5.3 (string.pack), so an older Lua has no test here.
find_program(RB_BINDINGS_PYTHON NAMES python3 python)
find_program(RB_BINDINGS_LUA NAMES lua lua5.4 lua5.3 luajit)
set(RB_BINDINGS_LANGUAGES)
if(RB_BINDINGS_PYTHON)
    list(APPEND RB_BINDINGS_LANGUAGES Python)
else()
    message(STATUS "RibBinary_Bindings_*_Python skipped: no python3 found")
endif()
if(RB_BINDINGS_LUA)
    execute_process(COMMAND ${RB_BINDINGS_LUA} -e "os.exit(string.pack and 0 or 1)" RESULT_VARIABLE RB_LUA_HAS_PACK OUTPUT_QUIET ERROR_QUIET)
    if(RB_LUA_HAS_PACK EQUAL 0)
        list(APPEND RB_BINDINGS_LANGUAGES Lua)
    else()
        message(STATUS "RibBinary_Bindings_*_Lua skipped: ${RB_BINDINGS_LUA} has no string.pack (Lua 5.3 or newer is needed)")
    endif()
else()
    message(STATUS "RibBinary_Bindings_*_Lua skipped: no lua interpreter found")
endif()

set(RB_BINDINGS_ARGS -DPYTHON=${RB_BINDINGS_PYTHON} -DLUA=${RB_BINDINGS_LUA} -DTOOL=$<TARGET_FILE:rib_binary_tool> -DRIBCONVERT=${RB_RIBCONVERT}
    -DDATA=${CMAKE_CURRENT_SOURCE_DIR}/bindings -DPRMAN_PYTHON_DIR=${CMAKE_SOURCE_DIR}/src/python -DPRMAN_LUA_DIR=${CMAKE_SOURCE_DIR}/src/lua)
set(RB_BINDINGS_WORK ${CMAKE_CURRENT_BINARY_DIR}/work/bindings)

# T084: what the bindings write in binary
if("Python" IN_LIST RB_BINDINGS_LANGUAGES AND "Lua" IN_LIST RB_BINDINGS_LANGUAGES)
    add_test(NAME RibBinary_Bindings_Identical
             COMMAND ${CMAKE_COMMAND} -DCASE=Identical ${RB_BINDINGS_ARGS} -DWORK=${RB_BINDINGS_WORK}/Identical
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/test_bindings_binary.cmake)
    set_tests_properties(RibBinary_Bindings_Identical PROPERTIES TIMEOUT 120 LABELS "rib_binary")
endif()
foreach(language ${RB_BINDINGS_LANGUAGES})
    foreach(case ReadBack Policy TransformTypes)
        add_test(NAME RibBinary_Bindings_${case}_${language}
                 COMMAND ${CMAKE_COMMAND} -DCASE=${case} -DLANGUAGE=${language} ${RB_BINDINGS_ARGS} -DWORK=${RB_BINDINGS_WORK}/${case}_${language}
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/test_bindings_binary.cmake)
        set_tests_properties(RibBinary_Bindings_${case}_${language} PROPERTIES TIMEOUT 120 LABELS "rib_binary")
    endforeach()
    # T085: the controls
    foreach(case Precedence NotWritten BinaryMode Gzip Style Unknown)
        add_test(NAME RibBinary_BindingsControls_${case}_${language}
                 COMMAND ${CMAKE_COMMAND} -DCASE=${case} -DLANGUAGE=${language} ${RB_BINDINGS_ARGS} -DWORK=${RB_BINDINGS_WORK}/c_${case}_${language}
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/test_bindings_controls.cmake)
        set_tests_properties(RibBinary_BindingsControls_${case}_${language} PROPERTIES TIMEOUT 120 LABELS "rib_binary")
    endforeach()
endforeach()
if("Lua" IN_LIST RB_BINDINGS_LANGUAGES)
    add_test(NAME RibBinary_BindingsControls_LuaNoPack_Lua
             COMMAND ${CMAKE_COMMAND} -DCASE=LuaNoPack -DLANGUAGE=Lua ${RB_BINDINGS_ARGS} -DWORK=${RB_BINDINGS_WORK}/c_LuaNoPack_Lua
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/test_bindings_controls.cmake)
    set_tests_properties(RibBinary_BindingsControls_LuaNoPack_Lua PROPERTIES TIMEOUT 120 LABELS "rib_binary")
endif()
