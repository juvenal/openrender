# src/oshader/CMakeLists.txt
#
# oshader — RSL compiler CLI tool
#
# All compilation logic has moved to src/libshader/compiler/.
# This target is now a thin CLI wrapper that links against the compiler library.

add_executable(oshader oshader.cpp)

target_compile_features(oshader PRIVATE c_std_17 cxx_std_20)

target_compile_options(oshader PRIVATE
    -Wall -Wextra -Wimplicit-fallthrough -Wmissing-declarations
    -Wnull-dereference -Wshadow
    $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic -Wsuggest-override>
)

# oshader.cpp includes rslo.h and opcodes.h which are now in libshader/compiler/
target_include_directories(oshader PRIVATE
    ${CMAKE_SOURCE_DIR}/src/libshader/compiler
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_BINARY_DIR}/src/libshader/compiler  # Flex/Bison generated headers
)

# oshader still uses the compiler's internals (CScriptContext, the preprocessor, emitLLVMBitcode), so it links the INTERNAL archive,
# not the shared library: libRSLCompile exports only the orRslc* C API (spec 043, FR-026). It moves to libRSLCompile when oshader is
# rewritten over the public API (Phase 4).
target_link_libraries(oshader PRIVATE libRSLCompile_internal openrendercommon)

# When LLVM is available, oshader can emit .slo (JIT bitcode) via --jit.
# The llvmEmitter.cpp is compiled into the compiler library (libRSLCompile_internal), which already links LLVM.
# oshader only needs the config.h define and LLVM include path for the #ifdef guard.
if(OPENRENDER_HAVE_LLVM)
# SYSTEM: emit LLVM's headers via -isystem so GCC stops diagnosing code we do
# not own. LLVM 18 produces -Wredundant-move from its ORC headers, and
# -Wnull-dereference from BasicBlock::getTerminator() inlined into our call
# sites -- both reported at a location inside /usr/lib/llvm-*/include, and
# neither actionable here. A #pragma around the #includes cannot suppress the
# inlined-instantiation case, which is why this is done per target instead.
    target_include_directories(oshader SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
    target_compile_definitions(oshader PRIVATE ${LLVM_DEFINITIONS})
endif()

install(TARGETS oshader RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
