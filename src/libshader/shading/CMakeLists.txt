# src/libshader/shading/CMakeLists.txt
#
# libshader_shading — RSL shading engine
#
#   Interpreter:  execute.cpp, shading.cpp, shader.cpp, shaderPl.cpp, noise.cpp
#   RSLO loader:  rslo.y / rslo.l  (creates CShader objects at runtime)
#   JIT support:  llvmJit.cpp  (conditional, requires OPENRENDER_HAVE_LLVM)
#   Batch RSL:    rslOps.cpp, rslBuiltins.cpp  (called by JIT-compiled shaders)
#   Public API:   RSLShading.cpp
#
# Build note: the library is self-contained (spec 029). It links with undefined symbols as an error
# (ld64's default for a dylib, --no-undefined on ELF) and depends only on libRIBCommon, libRIBShadeop and
# LLVM; it imports no symbol of the renderer or of the hiders. It uses the headers of the domains it may
# depend on through its PRIVATE include path, and ri links against it (one-way dependency).

# The rslo.y parser in this directory includes "lex.rslo.cpp" from the binary dir.
# Add binary and source dirs BEFORE so generated flex output is found first.
include_directories(BEFORE ${CMAKE_CURRENT_BINARY_DIR})
include_directories(BEFORE ${CMAKE_CURRENT_SOURCE_DIR})

set(shading_sources
    activeContext.cpp
    bundles.cpp
    execute.cpp
    executeMisc.cpp
    irradianceCalls.cpp
    noise.cpp
    RSLShading.cpp
    rslBuiltins.cpp
    rslOps.cpp
    serviceLookup.cpp
    shader.cpp
    shaderParameters.cpp
    shaderPl.cpp
    shading.cpp
    situation.cpp
    sloLoader.cpp
    textureCalls.cpp
    traceCalls.cpp
)

flex_file(rslo.l lex.rslo.cpp rslo)
bison_file(rslo.y rslo_generated.cpp rslo)
list(APPEND shading_sources rslo_generated.cpp)

if(OPENRENDER_HAVE_LLVM)
    list(APPEND shading_sources llvmJit.cpp)
    # GCC 13 reports a false -Wmaybe-uninitialized in LLVM 23's unique_function (llvm/ADT/FunctionExtras.h), inlined into
    # this file, where a SYSTEM include directory does not silence it.
    set_property(SOURCE llvmJit.cpp APPEND PROPERTY COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:GNU>:-Wno-maybe-uninitialized>")
    openrender_llvm_libs(SHADING_LLVM_LIBS
        core orcjit native bitreader support
    )

    # libshader_jitmeta — standalone .slo bitcode metadata probe
    # (CLLVMJitEngine::extractMetadataFromFile/extractMetadataFromModule).
    # Deliberately split out of libshader_shading: this code touches only LLVM
    # bitcode APIs, never CRenderer/stats/vtables/etc. from ri. Tools like sloinfo
    # that only need metadata inspection link this instead of the full
    # libshader_shading library: sloinfo needs no LLVM JIT and no renderer.
    openrender_llvm_libs(JITMETA_LLVM_LIBS core bitreader support)
    add_library(libshader_jitmeta STATIC llvmJitMetadata.cpp)
    set_target_properties(libshader_jitmeta PROPERTIES OUTPUT_NAME shader_jitmeta)
    target_include_directories(libshader_jitmeta PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_include_directories(libshader_jitmeta SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
    target_compile_definitions(libshader_jitmeta PRIVATE ${LLVM_DEFINITIONS})
    target_link_libraries(libshader_jitmeta PUBLIC ${JITMETA_LLVM_LIBS})
endif()

add_library(libshader_shading SHARED ${shading_sources})
set_target_properties(libshader_shading PROPERTIES
    OUTPUT_NAME shader_shading
    EXPORT_NAME shader_shading
    VERSION ${PROJECT_VERSION}
    SOVERSION 1
)

if(APPLE)
    if(INSTALL_SELFCONTAINED)
        set_target_properties(libshader_shading PROPERTIES INSTALL_NAME_DIR "@rpath")
    else()
        set_target_properties(libshader_shading PROPERTIES
            INSTALL_NAME_DIR "${CMAKE_INSTALL_PREFIX}/lib")
    endif()
    # ld64's default for a dylib is already `-undefined error`, so an undefined symbol is a link error here too.
elseif(UNIX)
    # GNU ld has to be told: an undefined symbol in this library is a link error, as for libRIBCommon
    # (src/common/CMakeLists.txt). Nothing inherits a relaxation: no consumer needs one.
    target_link_options(libshader_shading PRIVATE "LINKER:--no-undefined")
endif()

# Shading engine needs the headers of the domains it may depend on (Graphics State, Texturing, the Infrastructure
# in src/ri/core and src/ri/parse's ri.h), plus its own directory for shading.h, shader.h, rslo_code.h, macro headers.
# Neither the Hiders' nor Geometry's directory is on the path (spec 029): the bundles, IPhotonLookup and IPointSource
# are Shading's own, in this directory.
target_include_directories(libshader_shading PRIVATE
    ${CMAKE_SOURCE_DIR}/src/ri
    ${CMAKE_SOURCE_DIR}/src/ri/state
    ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/core
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)
# Public headers: the RSLShading.h API consumed by ri/ and external callers.
target_include_directories(libshader_shading PUBLIC
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/src/libshader/include>
)

# The shared libRIBCommon: its infrastructure symbols (diagnostics, arena,
# stats, ref-counting, sampling, parseVariable) bind there, never to libRIBRender
# (spec 023, US2).
target_link_libraries(libshader_shading PRIVATE openrendercommon openrendershadeop)

if(OPENRENDER_HAVE_LLVM)
    # PUBLIC so that ri (which links this shared lib) automatically gets LLVM
    # on its link line without ri/CMakeLists.txt having to add it again.
    # BUILD_INTERFACE: only in-tree; LLVM is already linked into this shared
    # library, and an exported consumer cannot resolve LLVM component names.
    target_link_libraries(libshader_shading PUBLIC "$<BUILD_INTERFACE:${SHADING_LLVM_LIBS}>")
# SYSTEM: emit LLVM's headers via -isystem so GCC stops diagnosing code we do
# not own. LLVM 18 produces -Wredundant-move from its ORC headers, and
# -Wnull-dereference from BasicBlock::getTerminator() inlined into our call
# sites -- both reported at a location inside /usr/lib/llvm-*/include, and
# neither actionable here. A #pragma around the #includes cannot suppress the
# inlined-instantiation case, which is why this is done per target instead.
    target_include_directories(libshader_shading SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
    target_compile_definitions(libshader_shading PRIVATE ${LLVM_DEFINITIONS})
    target_link_libraries(libshader_shading PRIVATE libshader_jitmeta)
endif()

# Install the shared library
install(TARGETS libshader_shading EXPORT openRenderTargets
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    INCLUDES DESTINATION "${OPENRENDER_INCLUDE_INSTALL_DIR}"
)
