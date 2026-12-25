# tests/shaders/CMakeLists.txt
#
# Shader compiler immutability test.
#
# Compiles every .sl file in shaders/ and tests/shaders/probes/ (GitHub #290) with the current oshader binary and
# diffs the output against reference .rslo files in references/.
#
# Failure means: the compiled output changed unexpectedly.
# On intentional compiler changes, update references/ and commit.

add_test(NAME ShaderCompilerImmutability
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/test_shader_compile.sh
        $<TARGET_FILE:oshader>
        ${CMAKE_SOURCE_DIR}/shaders
        ${CMAKE_CURRENT_SOURCE_DIR}/references
        ${OPENRENDER_PROBE_SHADER_SOURCE_DIR}
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/shaders
)

set_tests_properties(ShaderCompilerImmutability PROPERTIES
    TIMEOUT  120
    LABELS   "shader;compiler;regression"
    DEPENDS  oshader
)

# sloinfo golden-output test.
#
# Runs sloinfo against a reference .rslo fixture (name must be printed, not
# the file path) and, when LLVM is available, against a freshly JIT-compiled
# .slo fixture (no internal "local variables" in the output).

add_test(NAME SloinfoGoldenOutput
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/test_sloinfo_output.sh
        $<TARGET_FILE:sloinfo>
        $<TARGET_FILE:oshader>
        ${CMAKE_SOURCE_DIR}/shaders
        ${CMAKE_CURRENT_SOURCE_DIR}/references
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/shaders
)

set_tests_properties(SloinfoGoldenOutput PROPERTIES
    TIMEOUT  60
    LABELS   "shader;sloinfo;regression"
    DEPENDS  "sloinfo;oshader"
)

# GitHub #442: `sloinfo --rslo` on a file that is not a readable .rslo fails (stderr, nonzero status) and writes nothing on stdout.
add_test(NAME Sloinfo_RsloRejectsNonRslo
    COMMAND ${CMAKE_COMMAND} -DSLOINFO=$<TARGET_FILE:sloinfo> -DOSHADER=$<TARGET_FILE:oshader>
            -DSHADERS_DIR=${CMAKE_SOURCE_DIR}/shaders -DREFERENCES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/references
            -DWORKDIR=${CMAKE_CURRENT_BINARY_DIR}/sloinfo_rslo_rejects
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_sloinfo_rslo_rejects.cmake)
set_tests_properties(Sloinfo_RsloRejectsNonRslo PROPERTIES
    TIMEOUT  60
    LABELS   "shader;sloinfo;regression"
    DEPENDS  "sloinfo;oshader"
)

# Spec 033 (Phase 1): the output of sloinfo for the 137 shipped shaders in both formats, recorded on the unchanged tree.
# The script writes a missing reference on its first run and never replaces an existing one.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(_sloinfo137_platform macos)
else()
    set(_sloinfo137_platform linux)
endif()
if(OPENRENDER_HAVE_LLVM)
    set(_sloinfo137_jit ON)
else()
    set(_sloinfo137_jit OFF)
endif()
add_test(NAME Sloinfo_Output137
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/test_sloinfo_output137.sh
        $<TARGET_FILE:sloinfo>
        ${CMAKE_BINARY_DIR}/shaders
        ${CMAKE_CURRENT_SOURCE_DIR}/references/sloinfo137
        ${_sloinfo137_platform}
        ${_sloinfo137_jit}
        ${OPENRENDER_PROBE_SHADER_DIR}
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests/shaders
)
set_tests_properties(Sloinfo_Output137 PROPERTIES
    TIMEOUT  300
    LABELS   "libshader;regression"
    DEPENDS  "sloinfo"
)

file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/tests/shaders)

# The test-only shaders (GitHub #290), compiled into OPENRENDER_PROBE_SHADER_DIR.
add_subdirectory(probes)

message(STATUS "  - ShaderCompilerImmutability (compile all shaders, diff vs references)")
message(STATUS "  - SloinfoGoldenOutput (sloinfo name + no internal vars in output)")
