# Unit tests for the RIB parser (src/ri/parse).
#
# `ctest --test-dir build -L rib_parse` runs every test registered here.

add_executable(test_rib_parser_sessions test_parser_sessions.cpp)
target_compile_features(test_rib_parser_sessions PRIVATE cxx_std_20)
target_include_directories(test_rib_parser_sessions PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/ri/parse)
target_link_libraries(test_rib_parser_sessions PRIVATE ribRender openrendercommon)
add_test(NAME RibParse_SessionsReadArchives COMMAND test_rib_parser_sessions)
set_tests_properties(RibParse_SessionsReadArchives PROPERTIES TIMEOUT 60 LABELS "rib_parse;unit"
    ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR}")

# Spec 039 (Phase 3, US5): Option "sampling". The options are read back through
# the public interface, so these link the renderer library and need the
# internal headers of the parser, the state and the renderer.
set(SAMPLING_OPTION_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output
    ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer ${CMAKE_SOURCE_DIR}/src/libshader/shading)
# ORENDERHOME points at the source root, which has no .orenderrc, so a Display
# in tests/visual's .orenderrc cannot make these sessions open a file display.
set(SAMPLING_OPTION_ENV "SHADERS=${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR}")

add_executable(test_sampling_option test_sampling_option.cpp)
target_compile_features(test_sampling_option PRIVATE cxx_std_20)
target_include_directories(test_sampling_option PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_sampling_option PRIVATE ribRender openrendercommon)
add_test(NAME SamplingOption_Parse COMMAND test_sampling_option parse)
add_test(NAME SamplingOption_UnknownName COMMAND test_sampling_option unknown_name)
add_test(NAME SamplingOption_UnknownKeepsCurrent COMMAND test_sampling_option unknown_keeps_current)
set_tests_properties(SamplingOption_Parse SamplingOption_UnknownName SamplingOption_UnknownKeepsCurrent PROPERTIES TIMEOUT 60
    LABELS "rib_parse;unit;sampling" ENVIRONMENT "${SAMPLING_OPTION_ENV}")

add_executable(test_sampling_option_roundtrip test_sampling_option_roundtrip.cpp)
target_compile_features(test_sampling_option_roundtrip PRIVATE cxx_std_20)
target_include_directories(test_sampling_option_roundtrip PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_sampling_option_roundtrip PRIVATE ribRender openrendercommon)
add_test(NAME SamplingOption_RibRoundTrip COMMAND test_sampling_option_roundtrip)
set_tests_properties(SamplingOption_RibRoundTrip PROPERTIES TIMEOUT 60
    LABELS "rib_parse;unit;sampling" ENVIRONMENT "${SAMPLING_OPTION_ENV}")

# Spec 039, Phase 3 (T033, RSL half): option("sampling:sampler") and
# option("sampling:seed") on a real shading context.
add_executable(test_sampling_option_rsl test_sampling_option_rsl.cpp)
target_compile_features(test_sampling_option_rsl PRIVATE cxx_std_20)
target_include_directories(test_sampling_option_rsl PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_sampling_option_rsl PRIVATE ribRender libshader_shading openrendercommon)
add_test(NAME SamplingOption_RslQuery COMMAND test_sampling_option_rsl query)
add_test(NAME SamplingOption_RslQueryNoServices COMMAND test_sampling_option_rsl no_services)
set_tests_properties(SamplingOption_RslQuery SamplingOption_RslQueryNoServices PROPERTIES TIMEOUT 60
    LABELS "rib_parse;unit;sampling" ENVIRONMENT "${SAMPLING_OPTION_ENV}")

# Spec 025 (graphics-state-handles), FR-023 / US3.5: the RIB writer keeps the order of
# Surface/Displacement/Atmosphere/Interior/Exterior/LightSource/Imager. A characterization
# test: green on the starting tree, and it must stay green.
add_executable(test_ribout_shader_order test_ribout_shader_order.cpp)
target_compile_features(test_ribout_shader_order PRIVATE cxx_std_20)
target_include_directories(test_ribout_shader_order PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_ribout_shader_order PRIVATE ribRender openrendercommon)
add_test(NAME RibOut_ShaderStatementOrder COMMAND test_ribout_shader_order)
set_tests_properties(RibOut_ShaderStatementOrder PROPERTIES TIMEOUT 60
    LABELS "rib_parse;unit" ENVIRONMENT "${SAMPLING_OPTION_ENV}")

# GitHub #298: the RIB writer writes every Option class and token the renderer accepts (shaderformat, imageio,
# texturecache, shutter, user, blobby, pixelfilter, and the tokens the older classes lacked), and the file reads back.
add_executable(test_ribout_option_classes test_ribout_option_classes.cpp)
target_compile_features(test_ribout_option_classes PRIVATE cxx_std_20)
target_include_directories(test_ribout_option_classes PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_ribout_option_classes PRIVATE ribRender openrendercommon)
add_test(NAME RibOut_OptionClasses COMMAND test_ribout_option_classes)
set_tests_properties(RibOut_OptionClasses PROPERTIES TIMEOUT 60
    LABELS "rib_parse;unit" ENVIRONMENT "${SAMPLING_OPTION_ENV}")

# Spec 030 (hider and integrator registry), FR-017 / FR-018: the Integrator statement is parsed into the options block.
# Enabled at the Test gate of Phase 7 (it was red: no Integrator statement).
add_executable(test_integrator_statement test_integrator_statement.cpp)
target_compile_features(test_integrator_statement PRIVATE cxx_std_20)
target_include_directories(test_integrator_statement PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_integrator_statement PRIVATE ribRender openrendercommon)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work/RibParse_IntegratorStatement)
add_test(NAME RibParse_IntegratorStatement COMMAND test_integrator_statement
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work/RibParse_IntegratorStatement)
set_tests_properties(RibParse_IntegratorStatement PROPERTIES TIMEOUT 60
    LABELS "rib_parse;unit" ENVIRONMENT "${SAMPLING_OPTION_ENV}")

# GitHub #269: RiColorSamples reads nRGB as n x 3 (RISpec 3.2); the RIB Color and Opacity statements and the RIB
# writer take n floats, n being the ColorSamples count of the frame.
add_executable(test_colorsamples test_colorsamples.cpp)
target_compile_features(test_colorsamples PRIVATE cxx_std_20)
target_include_directories(test_colorsamples PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_colorsamples PRIVATE ribRender openrendercommon)
add_test(NAME ColorSamples_Convert COMMAND test_colorsamples convert)
add_test(NAME ColorSamples_RibParse COMMAND test_colorsamples rib)
add_test(NAME ColorSamples_RibOut COMMAND test_colorsamples ribout)
set_tests_properties(ColorSamples_Convert ColorSamples_RibParse ColorSamples_RibOut PROPERTIES TIMEOUT 60
    LABELS "rib_parse;unit;colorsamples" ENVIRONMENT "${SAMPLING_OPTION_ENV}")

# GitHub #207: an attribute call inside ObjectBegin-ObjectEnd is refused (RISpec 3.2 section 5.10), RiBasis, RiTrimCurve, transforms,
# primitives and Motion blocks are not.
add_executable(test_object_block_attributes test_object_block_attributes.cpp)
target_compile_features(test_object_block_attributes PRIVATE cxx_std_20)
target_include_directories(test_object_block_attributes PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_object_block_attributes PRIVATE ribRender openrendercommon)
add_test(NAME ObjectBlockAttributes_CApi COMMAND test_object_block_attributes capi)
add_test(NAME ObjectBlockAttributes_Rib COMMAND test_object_block_attributes rib)
set_tests_properties(ObjectBlockAttributes_CApi ObjectBlockAttributes_Rib PROPERTIES TIMEOUT 60
    LABELS "rib_parse;unit;object_block_attributes" ENVIRONMENT "${SAMPLING_OPTION_ENV}")

# GitHub #368: gzip RIB in and out (HAVE_ZLIB was never defined, so a gzipped RIB parsed as raw bytes and the writer
# never compressed). Each test compares the gzip form of a scene with its plain form.
add_executable(test_gzip_rib test_gzip_rib.cpp)
target_compile_features(test_gzip_rib PRIVATE cxx_std_20)
target_include_directories(test_gzip_rib PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_gzip_rib PRIVATE ribRender openrendercommon ZLIB::ZLIB)
foreach(mode parse archive write)
    add_test(NAME GzipRib_${mode} COMMAND test_gzip_rib ${mode})
    set_tests_properties(GzipRib_${mode} PROPERTIES TIMEOUT 60 LABELS "rib_parse;unit"
        ENVIRONMENT "${SAMPLING_OPTION_ENV}")
endforeach()
add_test(NAME GzipRib_OrenderRender
    COMMAND ${CMAKE_COMMAND}
        -DORENDER=$<TARGET_FILE:orender> -DCOMPRESS=$<TARGET_FILE:test_gzip_rib>
        -DDISPLAYS=$<TARGET_FILE_DIR:file> -DSHADERS=${OPENRENDER_TEST_SHADERPATH} -DORENDERHOME=${CMAKE_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/gzip_rib_render
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_orender_gzip.cmake)
set_tests_properties(GzipRib_OrenderRender PROPERTIES TIMEOUT 120 LABELS "rib_parse;unit")

# GitHub #369: a RIB syntax error goes through the error handler as an error (RISpec 3.2 Appendix C.2.2, RIE_SYNTAX): it reaches
# stderr, sets RiLastError so orender exits 255, and the frame is still rendered (the default handler continues).
add_test(NAME RibParse_SyntaxErrorExit
    COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DDISPLAYS=$<TARGET_FILE_DIR:file>
            -DSHADERS=${OPENRENDER_TEST_SHADERPATH} -DORENDERHOME=${CMAKE_SOURCE_DIR}
            -DWORKDIR=${CMAKE_CURRENT_BINARY_DIR}/syntax_error_exit
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_syntax_error_exit.cmake)
set_tests_properties(RibParse_SyntaxErrorExit PROPERTIES TIMEOUT 120 LABELS "rib_parse;unit")

# GitHub #370: RIB strings have escape sequences (RISpec 3.2, RIB binding, Strings): the reader decodes them, the writer
# escapes them, and a string written by the writer reads back as the same bytes.
add_executable(test_rib_string_escapes test_rib_string_escapes.cpp)
target_compile_features(test_rib_string_escapes PRIVATE cxx_std_20)
target_include_directories(test_rib_string_escapes PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_rib_string_escapes PRIVATE ribRender openrendercommon)
foreach(mode parse write lineno roundtrip)
    add_test(NAME RibStringEscapes_${mode} COMMAND test_rib_string_escapes ${mode})
    set_tests_properties(RibStringEscapes_${mode} PROPERTIES TIMEOUT 60 LABELS "rib_parse;unit"
        ENVIRONMENT "${SAMPLING_OPTION_ENV}")
endforeach()

# GitHub #373: text the RIB lexer has no rule for is not echoed to stdout (flex's default rule); the parser reports it on stderr.
add_test(NAME RibLexer_NoEchoToStdout
    COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DDISPLAYS=$<TARGET_FILE_DIR:file>
            -DSHADERS=${OPENRENDER_TEST_SHADERPATH} -DORENDERHOME=${CMAKE_SOURCE_DIR}
            -DWORKDIR=${CMAKE_CURRENT_BINARY_DIR}/lexer_no_echo
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_lexer_no_echo.cmake)
set_tests_properties(RibLexer_NoEchoToStdout PROPERTIES TIMEOUT 120 LABELS "rib_parse;unit")

# GitHub #559: ReadArchive and ArchiveBegin define no standard parameters (RISpec 3.2, the 3.3 draft): every one is ignored with one
# warning, except PRMan's "string __handleid" on ArchiveBegin, which replaces the archive's name (in the renderer and in the RIB writer).
add_executable(test_archive_parameters test_archive_parameters.cpp)
target_compile_features(test_archive_parameters PRIVATE cxx_std_20)
target_include_directories(test_archive_parameters PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_archive_parameters PRIVATE ribRender openrendercommon)
foreach(mode renderer_handleid renderer_archivebegin renderer_readarchive renderer_bare ribout_bare ribout_handleid ribout_plain)
    add_test(NAME ArchiveParameters_${mode} COMMAND test_archive_parameters ${mode})
    set_tests_properties(ArchiveParameters_${mode} PROPERTIES TIMEOUT 60 LABELS "rib_parse;unit;archive559"
        ENVIRONMENT "${SAMPLING_OPTION_ENV}")
endforeach()
