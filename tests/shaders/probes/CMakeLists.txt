# tests/shaders/probes/CMakeLists.txt: compile the test-only shaders (GitHub #290).
#
# The probes and fixtures here were written for tests and checks; they used to sit in shaders/ and ship with the package.
# They are compiled exactly as shaders/CMakeLists.txt compiles the shipped library (one command per object through
# CMake/CompileShader.cmake, .rslo always, .slo with the JIT, shaders/includes on the include path), into
# OPENRENDER_PROBE_SHADER_DIR (set in the top-level CMakeLists.txt), and are never installed. Tests find them through
# OPENRENDER_TEST_SHADERPATH. The 138-shader checks (ShaderCompilerImmutability, Shaders_BytesUnchanged, Compiler_Bytes137,
# Compiler_Detection, Compiler_MetadataEqualsReader, ShaderMetadata_Shipped, Sloinfo_Output137) read this directory as
# well as shaders/: 59 shipped + 79 here.

file(MAKE_DIRECTORY "${OPENRENDER_PROBE_SHADER_DIR}")

file(GLOB _probe_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.sl")
file(GLOB _probe_headers CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/shaders/includes/*.slh")
set(_probe_incdir "${CMAKE_SOURCE_DIR}/shaders/includes")
set(_compile_shader "${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake")

set(_probe_outputs "")
foreach(_sl IN LISTS _probe_sources)
    get_filename_component(_base "${_sl}" NAME_WE)
    add_custom_command(
        OUTPUT  "${OPENRENDER_PROBE_SHADER_DIR}/${_base}.rslo"
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl}
                -DOUT=${OPENRENDER_PROBE_SHADER_DIR}/${_base}.rslo -DINCDIR=${_probe_incdir}
                -P ${_compile_shader}
        DEPENDS "${_sl}" ${_probe_headers} oshader "${_compile_shader}"
        WORKING_DIRECTORY "${OPENRENDER_PROBE_SHADER_DIR}"
        COMMENT ""
        VERBATIM)
    list(APPEND _probe_outputs "${OPENRENDER_PROBE_SHADER_DIR}/${_base}.rslo")
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT  "${OPENRENDER_PROBE_SHADER_DIR}/${_base}.slo"
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl}
                    -DOUT=${OPENRENDER_PROBE_SHADER_DIR}/${_base}.slo -DINCDIR=${_probe_incdir}
                    -DJIT=ON -P ${_compile_shader}
            DEPENDS "${_sl}" ${_probe_headers} oshader "${_compile_shader}"
            WORKING_DIRECTORY "${OPENRENDER_PROBE_SHADER_DIR}"
            COMMENT ""
            VERBATIM)
        list(APPEND _probe_outputs "${OPENRENDER_PROBE_SHADER_DIR}/${_base}.slo")
    endif()
endforeach()

set(_probe_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _probe_formats slo)
endif()

add_custom_target(openrender_probe_shaders ALL
    COMMAND ${CMAKE_COMMAND} -DDIR=${OPENRENDER_PROBE_SHADER_DIR} "-DFORMATS=${_probe_formats}"
            -P ${CMAKE_SOURCE_DIR}/CMake/ShaderBuildSummary.cmake
    DEPENDS ${_probe_outputs}
    VERBATIM)

list(LENGTH _probe_sources _n_probe)
message(STATUS "  - test shaders: ${_n_probe} .sl in tests/shaders/probes -> ${OPENRENDER_PROBE_SHADER_DIR} (not installed)")
