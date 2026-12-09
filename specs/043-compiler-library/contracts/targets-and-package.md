# Contract: targets, install, package, compatibility names, symbols

## CMake targets (src/libshader/compiler/CMakeLists.txt)

| Target | Kind | Contents | Links | Installed / exported |
|---|---|---|---|---|
| `libRSLCompile_obj` | OBJECT | the compiler sources (`rslo.cpp`, `expression.cpp`, `ir*.cpp`, `opcodes.cpp`, `rsloEmitter.cpp`, `preproc/pp_all.c`, `passes/*.cpp`, the `rslc` parser and lexer) and `api/*.cpp` except the format dispatch; with LLVM also `llvmEmitter.cpp`, `builtinTables.cpp` | PRIVATE `openrendercommon`, `openrendershadeop` (usage requirements only) | no |
| `libRSLCompile` | SHARED | the objects + `api/formats.cpp` with `RSLCOMPILE_WITH_SLO=${OPENRENDER_HAVE_LLVM}` + LLVM (core, bitwriter, support) | PUBLIC `openrendercommon`, `openrendershadeop`; LLVM as `BUILD_INTERFACE` only (inside the image) | `openRenderTargets`, `EXPORT_NAME RSLCompile`, `OUTPUT_NAME RSLCompile`, `SOVERSION ${OPENRENDER_COMPAT_SOVERSION}` |
| `libRSLCompile_static` | STATIC | the objects minus `llvmEmitter.cpp`/`builtinTables.cpp` + `api/formats.cpp` with `RSLCOMPILE_WITH_SLO=0` (O-1) | INTERFACE shared `openrendercommon`, `openrendershadeop` (O-2) | `openRenderStaticTargets`, `EXPORT_NAME RSLCompile_static`, `OUTPUT_NAME RSLCompile` |
| `libRSLCompile_internal` | STATIC | exactly the shared library's objects (with LLVM when on) | PUBLIC `openrendercommon`, `openrendershadeop`, LLVM libs; PUBLIC include of `src/libshader/compiler` and `src/libshader/include` | no (white-box tests only; and `oshader` from implement Phase 1 until its Phase 4 rewrite, see plan.md) |
| `libshader_compiler`, `libshader_compiler_static` | ALIAS | of `libRSLCompile`, `libRSLCompile_static` | | for one release |

Because the static archive drops the emitter, the objects are split into two OBJECT libraries if CMake cannot subtract
sources from `$<TARGET_OBJECTS:...>`: `libRSLCompile_core_obj` (everything without LLVM) and `libRSLCompile_slo_obj`
(`llvmEmitter.cpp`, `builtinTables.cpp`). Implement chooses; the table above is the outcome.

Include directories: `libRSLCompile` and `libRSLCompile_static` export `$<BUILD_INTERFACE:src/libshader/compiler/public>` and
`$<INSTALL_INTERFACE:${OPENRENDER_INCLUDE_INSTALL_DIR}>` and nothing else. The objects keep their PRIVATE includes (the
compiler directory, its build directory, `src`, `src/libshader/include`), and the directory filter of spec 038
(`Compiler_IncludeBoundary`) is unchanged.

Symbol visibility: see research R4. `src/libshader/compiler/exports.txt`:

```
# macOS exported-symbols list of libRSLCompile (spec 043, FR-026): only the C API leaves the library; the parser, the
# compiler's classes and the LLVM archives linked into it stay private (Compiler_SymbolTable).
_orRslc*
```

## Install

- `RSLCompile.h`, `RSLCompile.hpp` appended to `OPENRENDER_PUBLIC_HEADERS` (`CMake/openRenderPublicHeaders.cmake`), so they
  land in `<ORENDERHOME>/include` (self-contained) or `include/openRender` (FHS) with the other public headers, and
  `PluginAbi_InstallList`, `PluginAbi_InstallHeaders`, `PluginAbi_InstallLayouts` cover them (the header list is the variable
  those tests read). `PluginAbi_InstallList` gains a uniqueness rule: no two installed headers share a file name ignoring
  case.
- `install(TARGETS libRSLCompile EXPORT openRenderTargets ...)`, `install(TARGETS libRSLCompile_static EXPORT
  openRenderStaticTargets ...)` as `libRSLInfo`'s.
- Compatibility symlinks `libshader_compiler.{dylib,so}` and `libshader_compiler.a` next to the real files, made by a
  `POST_BUILD` command and an `install(CODE)` rule through `CMake/createCompatAlias.cmake` (the metadata directory's
  mechanism, spec 033); not on Windows.

## Package (`CMake/openRenderConfig.cmake.in`)

- The component comment lists `openRender::RSLCompile` (shader compiler, C API `RSLCompile.h` + C++ wrapper `RSLCompile.hpp`;
  formerly `shader_compiler`, kept as an alias for one release) and, under `Static`, `RSLCompile_static` (`.rslo` only, links
  the shared `RIBCommon` and `RIBShadeop`; formerly `shader_compiler_static`).
- After `include(openRenderTargets.cmake)`:
  `if(NOT TARGET openRender::shader_compiler AND TARGET openRender::RSLCompile) add_library(openRender::shader_compiler ALIAS openRender::RSLCompile) endif()`;
  in the `Static` branch the same for `shader_compiler_static`.
- `INSTALL_ARTIFACTS.md`: the rows for `libRSLCompile.{dylib,so,a}` and the compatibility symlinks, the component table, and the
  sentence of line 89 about which archives link the shared `libRIBCommon`.

## Compatibility names (FR-025): where each old name is still accepted

| Old name | Form | Exercised by |
|---|---|---|
| `libshader_compiler`, `libshader_compiler_static` | CMake ALIAS targets | `Link_RenameAliases` (extended) |
| `openRender::shader_compiler`, `openRender::shader_compiler_static` | package aliases | `Compiler_PackageConsumer` (one configure that uses the old names) |
| `libshader_compiler.dylib`/`.so`/`.a` | symlinks | `Link_RenameAliases` item 3 (the symlinks) and item 5 |

Every other in-tree use of the old name (tests, tools, docs) is renamed. A binary linked against `libshader_compiler.1.dylib` /
`.so.1` must be relinked (the symlink carries no SONAME of the old name), as spec 033 states for the shading libraries. In an
incremental tree the old real files and `CMakeFiles/libshader_compiler*.dir` stay on disk and make `Link_RenameAliases` fail
until removed (the CLAUDE.md note of spec 033 applies again).

## Link checks

- `Link_InfoRuntimeNotCoLinked`: `OWNER_NAMES RSLRuntime RSLInfo`, `OWNER_BASES libRSLRuntime libRSLInfo` (the compiler leaves the
  owner list, FR-026); the header comment says why (the compiler's parser is `rslc*` and private).
- `Link_CompilerCoLink` (new, label `link;rslcompile`): two programs, `colink_runtime` (links `libRSLCompile` and `libRSLRuntime`)
  and `colink_info` (links `libRSLCompile` and `libRSLInfo`); each compiles a shipped shader path to path (Phase 2; memory output arrives in Phase 3) and loads it
  (`ShadingSystem` through the runtime; `describeShaderFile` through the info library), on macOS and Linux.
- `Link_CompilerStaticCoLink` (new): a program linking `libRSLCompile_static` and the shared `libRSLRuntime`; it runs, compiles,
  loads, and `nm` of the program shows one definition of every `rslc*` symbol and no `rslo*` definition of its own.
