# src/libshader/CMakeLists.txt
#
# libshader — RSL shader library
#
# Three subsystems, each in its own subdirectory (separate CMake scopes
# so flex/bison outputs land in distinct binary directories):
#
#   compiler/   — RSL→.rslo compiler  (CScriptContext, IR, passes, emitter)
#                 Builds: libRSLCompile (formerly libshader_compiler, spec 043; used by oshader)
#
#   runtime/    — the .rslo inspection parser (rsloGet / rsloDelete), an object library
#   metadata/   — the shader-metadata API and its readers; builds libRSLInfo (shared + static, used by the sloinfo tool), which
#                 contains the parser of runtime/ (libshader_runtime was renamed libRSLInfo by spec 033; the old names resolve
#                 for one release)
#
#   shading/    — RSL interpreter + built-ins (execute, shader, shading)
#                 Builds: libRSLRuntime (formerly libshader_shading; used by the renderer via ri/)
#
# Public headers: include/openrender/RSLShading.h, RSLShadingState.h
#
# Symbol-conflict note:
#   All three rslo parsers currently use the same bison/flex prefix "rslo".
#   Keeping them in separate libraries avoids linker conflicts.  The prefix
#   would need to be made unique per-parser before they could be merged into
#   a single shared library (Phase B work). libRSLInfo and libRSLRuntime are never linked into one program
#   (Link_InfoRuntimeNotCoLinked).

# No cmake_minimum_required() here on purpose: this file is only ever reached
# through add_subdirectory(), and a subdirectory call would reset the policy
# stack, overriding the tiered floor set in the top-level CMakeLists.txt.

add_subdirectory(compiler)
add_subdirectory(runtime)
add_subdirectory(shading)
add_subdirectory(shade)    # spec 052: libRSLShade, the shading runtime library (after shading: it links libRSLRuntime)
add_subdirectory(metadata)
add_subdirectory(tests)
