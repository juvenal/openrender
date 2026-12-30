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
    ENVIRONMENT "SHADERS=${CMAKE_BINARY_DIR}/shaders;ORENDERHOME=${CMAKE_SOURCE_DIR}")

# The include path and environment of the tests ported from master (GitHub #368, #369, #298, #370)
set(SAMPLING_OPTION_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output
    ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer ${CMAKE_SOURCE_DIR}/src/libshader/shading)
set(SAMPLING_OPTION_ENV "SHADERS=${CMAKE_BINARY_DIR}/shaders;ORENDERHOME=${CMAKE_SOURCE_DIR}")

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
        -DDISPLAYS=$<TARGET_FILE_DIR:file> -DSHADERS=${CMAKE_BINARY_DIR}/shaders -DORENDERHOME=${CMAKE_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/gzip_rib_render
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_orender_gzip.cmake)
set_tests_properties(GzipRib_OrenderRender PROPERTIES TIMEOUT 120 LABELS "rib_parse;unit")

# GitHub #369: a RIB syntax error goes through the error handler as an error (RISpec 3.2 Appendix C.2.2, RIE_SYNTAX): it reaches
# stderr, sets RiLastError so orender exits 255, and the frame is still rendered (the default handler continues).
add_test(NAME RibParse_SyntaxErrorExit
    COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DDISPLAYS=$<TARGET_FILE_DIR:file>
            -DSHADERS=${CMAKE_BINARY_DIR}/shaders -DORENDERHOME=${CMAKE_SOURCE_DIR}
            -DWORKDIR=${CMAKE_CURRENT_BINARY_DIR}/syntax_error_exit
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_syntax_error_exit.cmake)
set_tests_properties(RibParse_SyntaxErrorExit PROPERTIES TIMEOUT 120 LABELS "rib_parse;unit")

# GitHub #298: the RIB writer writes every Option class and token the renderer accepts (shaderformat,
# texturecache, shutter, user, blobby, pixelfilter, and the tokens the older classes lacked), and the file reads back.
add_executable(test_ribout_option_classes test_ribout_option_classes.cpp)
target_compile_features(test_ribout_option_classes PRIVATE cxx_std_20)
target_include_directories(test_ribout_option_classes PRIVATE ${SAMPLING_OPTION_INCLUDES})
target_link_libraries(test_ribout_option_classes PRIVATE ribRender openrendercommon)
add_test(NAME RibOut_OptionClasses COMMAND test_ribout_option_classes)
set_tests_properties(RibOut_OptionClasses PROPERTIES TIMEOUT 60
    LABELS "rib_parse;unit" ENVIRONMENT "${SAMPLING_OPTION_ENV}")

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
