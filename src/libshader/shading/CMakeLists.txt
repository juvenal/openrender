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
# Build note: this library uses headers from src/ri/ (CObject, CPhotonMap, etc.)
# via its PRIVATE include path.  It does NOT link against ri; instead ri links
# against libshader_shading (one-way dependency).  Cross-references to ri symbols
# (CObject::, stats global, etc.) are resolved when ri's shared library is linked.

# The rslo.y parser in this directory includes "lex.rslo.cpp" from the binary dir.
# Add binary and source dirs BEFORE so generated flex output is found first.
include_directories(BEFORE ${CMAKE_CURRENT_BINARY_DIR})
include_directories(BEFORE ${CMAKE_CURRENT_SOURCE_DIR})

set(shading_sources
    activeContext.cpp
    execute.cpp
    executeMisc.cpp
    noise.cpp
    RSLShading.cpp
    rslBuiltins.cpp
    rslOps.cpp
    serviceLookup.cpp
    shader.cpp
    shaderPl.cpp
    shading.cpp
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
    # libshader_shading .dylib, so they aren't exposed to that library's
    # -undefined dynamic_lookup symbols (which dyld binds eagerly for data/vtable/
    # RTTI references regardless of whether the code path is ever exercised).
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
    # Allow undefined symbols (resolved at runtime when ri.dylib loads this library)
    # This breaks the circular dependency: libshader_shading references CRenderer::*,
    # stats, etc. from ri, while ri links against libshader_shading.
    target_link_options(libshader_shading PRIVATE "-undefined" "dynamic_lookup")
elseif(UNIX)
    # ELF equivalent of the APPLE workaround above, but applied on the consumer
    # side: libshader_shading.so's undefined CRenderer::*/stats/etc. symbols
    # (satisfied at runtime by ribRender.so) carry no recorded NEEDED entry back
    # to ribRender -- this library deliberately never links ribRender (one-way
    # dependency, see the file header comment). GNU ld's default is to allow
    # that (--allow-shlib-undefined) *unless* something in the same link
    # directly calls a symbol that only libshader_shading.so exports (e.g. a
    # test binding straight to op_mcomp()/op_setmcomp() while also linking
    # ribRender for CRenderer::* etc.) -- once that happens, ld additionally
    # insists libshader_shading.so's own undefined symbols be resolvable too,
    # and refuses to take it on faith that a sibling ribRender.so on the same
    # command line will cover them at runtime, even though it does. INTERFACE
    # so every consumer's link automatically gets the flag.
    target_link_options(libshader_shading INTERFACE "-Wl,--allow-shlib-undefined")
endif()

# Shading engine needs src/ri/ headers for renderer types (CObject, CPhotonMap, etc.)
# and its own directory for shading.h, shader.h, rslo_code.h, macro headers.
# CPhotonMap now lives under src/ri/hiders/ (see the domain-split plan).
target_include_directories(libshader_shading PRIVATE
    ${CMAKE_SOURCE_DIR}/src/ri
    ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/render
    ${CMAKE_SOURCE_DIR}/src/ri/state
    ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/geometry
    ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output
    ${CMAKE_SOURCE_DIR}/src/ri/core
    ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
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
target_link_libraries(libshader_shading PRIVATE openrendercommon)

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
    INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)
