# src/libshader/shade/CMakeLists.txt
#
# libRSLShade (spec 052) -- the shading runtime library: a C API over the shading engine for a program that is not a renderer.
#
#   libRSLShade_api_obj       OBJECT   api/*.cpp: the C API's entry points, the per-call diagnostics, the session
#   libRSLShade_state_obj     OBJECT   the nine Graphics State sources (research R4): the library's own, private copies, hidden
#   libRSLShade_texture_obj   OBJECT   the eight Texturing sources (research R5): the library's own, private copies, hidden
#   libRSLShade               SHARED   the three object sets + libRSLRuntime; exports only orRsls* (exports.txt, exports.map)
#   libRSLShade_internal      STATIC   the same objects, not installed: the white-box tests (tests/rslshade) and Common_StateOwnership
#
# The renderer core owns the State and Texturing objects of a renderer; the library carries its own copies of the sources so that it needs no
# renderer. Nothing of them leaves the shared library (hidden visibility, the export list, --exclude-libs), so a process that also holds a
# renderer has two private worlds and no interposition (Common_StateOwnership, Link_ShadeRendererCoLink). Infrastructure (libRIBCommon:
# diagnostics, arena, statistics, tokens) is shared, never copied (gotcha 22).

# The private objects are compiled on the narrow include paths of tests/unit/state and tests/unit/texture_only: `src`, the domain's own
# directory, the build directory and a staging directory with copies of the three Infrastructure headers that sit in src/ri/core (which also
# holds the Shading shims shader.h and shading.h, so it cannot be on the path). A bare include of a shim, the renderer core or a hider in one
# of those sources does not compile here.
# Not under src/libshader/: archcheck classifies a build-tree file below @build/src/libshader/ as Shading, and a State or Texturing source that
# includes it would then be an edge into Shading. The test libraries' staging directories are under tests/, which is out of scope.
set(RSLSHADE_STAGING_DIR ${CMAKE_BINARY_DIR}/rslshade_staging_include)
configure_file(${CMAKE_SOURCE_DIR}/src/ri/core/ri_config.h ${RSLSHADE_STAGING_DIR}/ri_config.h COPYONLY)
configure_file(${CMAKE_SOURCE_DIR}/src/ri/core/ray.h ${RSLSHADE_STAGING_DIR}/ray.h COPYONLY)
configure_file(${CMAKE_SOURCE_DIR}/src/ri/core/map.h ${RSLSHADE_STAGING_DIR}/map.h COPYONLY)

# The nine State sources (research R4, measured in validation.md section 9) and the eight Texturing sources (R5): listed one by one on
# purpose, a glob could pick up a later file silently. Never imageInputOiio.cpp, never HAVE_OIIO.
set(RSLSHADE_STATE_SOURCES
    ${CMAKE_SOURCE_DIR}/src/ri/state/attributes.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/state/channelRegistry.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/state/options.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/state/pl.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/state/xform.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/state/displayChannel.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/state/variableLookup.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/state/shaderParameterHooks.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/state/declarations.cpp)
set(RSLSHADE_TEXTURE_SOURCES
    ${CMAKE_SOURCE_DIR}/src/ri/texture/texture.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/texture/texmake.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/texture/imageInput.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/texture/imageInputExr.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/texture/imageInputPng.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/texture/imageInputRgbe.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/texture/imageInputTiff.cpp
    ${CMAKE_SOURCE_DIR}/src/ri/texture/textureSystem.cpp)
# the light probe (T125, T130): compiled by oshader at build time and embedded as a byte array (research R14); not a shipped shader
set(RSLSHADE_PROBE_RSLO ${CMAKE_CURRENT_BINARY_DIR}/probe/rsls_lightprobe.rslo)
set(RSLSHADE_PROBE_CPP ${CMAKE_CURRENT_BINARY_DIR}/probe/lightProbeData.cpp)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/probe)
add_custom_command(
    OUTPUT ${RSLSHADE_PROBE_CPP}
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/probe/rsls_lightprobe.sl -DOUT=${RSLSHADE_PROBE_RSLO}
            -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    COMMAND ${CMAKE_COMMAND} -DINPUT=${RSLSHADE_PROBE_RSLO} -DOUTPUT=${RSLSHADE_PROBE_CPP} -P ${CMAKE_CURRENT_SOURCE_DIR}/probe/embed.cmake
    DEPENDS oshader ${CMAKE_CURRENT_SOURCE_DIR}/probe/rsls_lightprobe.sl ${CMAKE_CURRENT_SOURCE_DIR}/probe/embed.cmake ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/probe COMMENT "" VERBATIM)
set_source_files_properties(${RSLSHADE_PROBE_CPP} PROPERTIES GENERATED TRUE)

set(RSLSHADE_API_SOURCES
    api/capabilities.cpp
    api/diagnostics.cpp
    api/evaluate.cpp
    api/handles.cpp
    api/instance.cpp
    api/load.cpp
    api/objects.cpp
    api/parameters.cpp
    api/result.cpp
    api/scene.cpp
    api/session.cpp
    api/version.cpp
    ${RSLSHADE_PROBE_CPP}
    adapter/batchSource.cpp
    adapter/shadeServices.cpp
    adapter/textureHost.cpp)

add_library(libRSLShade_state_obj OBJECT ${RSLSHADE_STATE_SOURCES})
add_library(libRSLShade_texture_obj OBJECT ${RSLSHADE_TEXTURE_SOURCES})
add_library(libRSLShade_api_obj OBJECT ${RSLSHADE_API_SOURCES})
set(RSLSHADE_OBJECTS libRSLShade_api_obj libRSLShade_state_obj libRSLShade_texture_obj)

foreach(_obj IN LISTS RSLSHADE_OBJECTS)
    set_target_properties(${_obj} PROPERTIES
        POSITION_INDEPENDENT_CODE ON
        # only the C API leaves the shared library (FR-034, research R4): the objects are hidden, and exports.txt (macOS) and
        # --exclude-libs plus the version script (Linux) hide what they link
        CXX_VISIBILITY_PRESET hidden
        C_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
    target_compile_features(${_obj} PRIVATE cxx_std_20)
    target_link_libraries(${_obj} PRIVATE openrender_common_flags openrendercommon)
endforeach()

# the explicit narrow paths replace the directory's inherited ones (src/CMakeLists.txt adds the renderer core, the hiders and Geometry to every
# directory below src)
set_target_properties(libRSLShade_state_obj PROPERTIES INCLUDE_DIRECTORIES
    "${CMAKE_SOURCE_DIR}/src;${CMAKE_SOURCE_DIR}/src/ri/state;${CMAKE_BINARY_DIR};${RSLSHADE_STAGING_DIR}")
set_target_properties(libRSLShade_texture_obj PROPERTIES INCLUDE_DIRECTORIES
    "${CMAKE_SOURCE_DIR}/src;${CMAKE_SOURCE_DIR}/src/ri/texture;${CMAKE_BINARY_DIR};${RSLSHADE_STAGING_DIR}")
# the facade reaches the engine's hook table (libshader/shading/shaderParameters.h) and Graphics State's declarations, nothing else of them
set_target_properties(libRSLShade_api_obj PROPERTIES INCLUDE_DIRECTORIES
    "${CMAKE_SOURCE_DIR}/src;${CMAKE_SOURCE_DIR}/src/ri/state;${CMAKE_SOURCE_DIR}/src/libshader/shading;${CMAKE_SOURCE_DIR}/src/include;${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/public;${CMAKE_BINARY_DIR};${RSLSHADE_STAGING_DIR}")

target_compile_options(libRSLShade_api_obj PRIVATE
    -Wall -Wextra -Wimplicit-fallthrough -Wmissing-declarations -Wnull-dereference -Wshadow
    $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>) # no -Wsuggest-override: the engine's own shader.h (CProgrammableShaderInstance) overrides without the keyword
if(OPENRENDER_HAVE_LLVM)
    target_compile_definitions(libRSLShade_api_obj PRIVATE RSLSHADE_WITH_SLO=1)
endif()
if(HAVE_OPENEXR)
    target_compile_definitions(libRSLShade_texture_obj PRIVATE HAVE_OPENEXR)
    target_link_libraries(libRSLShade_texture_obj PRIVATE ${OPENRENDER_OPENEXR_LIBS})
endif()
target_link_libraries(libRSLShade_texture_obj PRIVATE TIFF::TIFF PNG::PNG ZLIB::ZLIB)

# every object builds in `all`: archcheck reads their .o and .d files

# ---- the shared library ---------------------------------------------------------------------------------------------------------------
add_library(libRSLShade SHARED
    $<TARGET_OBJECTS:libRSLShade_api_obj> $<TARGET_OBJECTS:libRSLShade_state_obj> $<TARGET_OBJECTS:libRSLShade_texture_obj>)
set_target_properties(libRSLShade PROPERTIES
    OUTPUT_NAME RSLShade
    EXPORT_NAME RSLShade
    VERSION ${PROJECT_VERSION}
    SOVERSION ${OPENRENDER_COMPAT_SOVERSION}
    PREFIX "lib")
# gotcha 22: the one shared copy of the infrastructure is PUBLIC; the engine, the shadeop module and the image libraries are private. Never
# libRSLInfo (gotcha 42), ribRender, ribRender_static or openrenderimageio.
target_link_libraries(libRSLShade
    PUBLIC openrendercommon
    PRIVATE libRSLRuntime openrendershadeop TIFF::TIFF PNG::PNG ZLIB::ZLIB)
if(HAVE_OPENEXR)
    target_link_libraries(libRSLShade PRIVATE ${OPENRENDER_OPENEXR_LIBS})
endif()
# the public header directory: RSLShade.h and RSLShade.hpp, and nothing else of the library
target_include_directories(libRSLShade PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/public>
    $<INSTALL_INTERFACE:${OPENRENDER_INCLUDE_INSTALL_DIR}>)

if(APPLE)
    if(INSTALL_SELFCONTAINED)
        set_target_properties(libRSLShade PROPERTIES INSTALL_NAME_DIR "@rpath")
    else()
        set_target_properties(libRSLShade PROPERTIES INSTALL_NAME_DIR "${CMAKE_INSTALL_PREFIX}/lib")
    endif()
    # ld64's default for a dylib is `-undefined error`. Only the C API is exported: an exported-symbols list and dead_strip.
    target_link_options(libRSLShade PRIVATE
        "LINKER:-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/exports.txt"
        "LINKER:-dead_strip")
    set_property(TARGET libRSLShade APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/exports.txt")
    # the static image libraries reach the link line twice (explicit and transitive): ld64 warns, harmlessly (as libRSLCompile's link does)
    target_link_options(libRSLShade PRIVATE -Wl,-no_warn_duplicate_libraries)
elseif(UNIX)
    # GNU ld has to be told: an undefined symbol is a link error, as for libRIBCommon and libRSLRuntime; --exclude-libs hides the static
    # archives and the version script (the same list as exports.txt) hides the weak libstdc++ instances that hidden visibility does not reach
    target_link_options(libRSLShade PRIVATE
        "LINKER:--no-undefined"
        "LINKER:--exclude-libs,ALL"
        "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/exports.map")
    set_property(TARGET libRSLShade APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/exports.map")
endif()

# ---- install (spec 052, T153; contracts/targets-and-package.md "Install and package") ---------------------------------------------------
# libRSLShade joins the exported set `openRenderTargets` as openRender::RSLShade. Its headers, RSLShade.h and RSLShade.hpp, are in OPENRENDER_PUBLIC_HEADERS and
# go to OPENRENDER_INCLUDE_INSTALL_DIR through the one install(FILES) rule. On macOS the install name follows libRSLRuntime's rule (set above: @rpath for the
# self-contained layout, <prefix>/lib for FHS). No ALIAS and no compatibility symlink: this is a new name. The package config adds no find_dependency (the image
# libraries are private to a shared library).
install(TARGETS libRSLShade EXPORT openRenderTargets
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    INCLUDES DESTINATION "${OPENRENDER_INCLUDE_INSTALL_DIR}")

# ---- the internal archive: the shared library's exact objects; not installed, not exported -------------------------------------------
# For the white-box tests (tests/rslshade: the seam of api/testSeam.h) and for Common_StateOwnership, which reads the private copies'
# hidden definitions here.
add_library(libRSLShade_internal STATIC
    $<TARGET_OBJECTS:libRSLShade_api_obj> $<TARGET_OBJECTS:libRSLShade_state_obj> $<TARGET_OBJECTS:libRSLShade_texture_obj>)
set_target_properties(libRSLShade_internal PROPERTIES OUTPUT_NAME RSLShade_internal)
target_link_libraries(libRSLShade_internal PUBLIC openrendercommon libRSLRuntime openrendershadeop TIFF::TIFF PNG::PNG ZLIB::ZLIB)
if(HAVE_OPENEXR)
    target_link_libraries(libRSLShade_internal PUBLIC ${OPENRENDER_OPENEXR_LIBS})
endif()
target_include_directories(libRSLShade_internal PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/public)
