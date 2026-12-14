# Contract: targets, symbols, install and package

## CMake targets (all in `src/libshader/shade/CMakeLists.txt`, added from `src/libshader/CMakeLists.txt`)

| Target | Kind | Contents | Visibility | Installed |
|---|---|---|---|---|
| `libRSLShade_api_obj` | OBJECT | `api/*.cpp`, `adapter/*.cpp`, the embedded light probe (`probe/rsls_lightprobe.sl`: compiled by `oshader` at build time into `.rslo`, embedded as a generated `.cpp` byte array) | hidden (`CXX_VISIBILITY_PRESET hidden`, `VISIBILITY_INLINES_HIDDEN`), PIC | no |
| `libRSLShade_state_obj` | OBJECT | `src/ri/state/` `attributes.cpp`, `channelRegistry.cpp`, `options.cpp`, `pl.cpp`, `xform.cpp`, `displayChannel.cpp`, `variableLookup.cpp`, `shaderParameterHooks.cpp`, `declarations.cpp` (Phase 0 confirms the closure) | hidden, PIC | no |
| `libRSLShade_texture_obj` | OBJECT | `src/ri/texture/` `texture.cpp`, `texmake.cpp`, `imageInput.cpp`, `imageInputExr.cpp`, `imageInputPng.cpp`, `imageInputRgbe.cpp`, `imageInputTiff.cpp`, `textureSystem.cpp`; `HAVE_OPENEXR` as the build has it; never `HAVE_OIIO` | hidden, PIC | no |
| `libRSLShade` | SHARED | the three object libraries | exports `orRsls*` only | yes, `EXPORT openRenderTargets`, `EXPORT_NAME RSLShade` |
| `libRSLShade_internal` | STATIC | the same objects | as compiled | no (white-box tests: the oracle harness and the engine-change tests that need the adapter) |

**Include paths.**
- The two private-copy object libraries use the include path of `tests/unit/state` and `tests/unit/texture_only`: `src`, the domain's own directory, the build directory, and a staging directory with copies of `ri_config.h`, `ray.h` and `map.h`.
- The directory's inherited `src/ri/{core,hiders,geometry}` entries are filtered as `src/libshader/shading/CMakeLists.txt` filters them.
- `libRSLShade_api_obj`'s path is `libRSLRuntime`'s PRIVATE path (`src/ri`, `src/ri/state`, `src/ri/texture`, `src/ri/core`, `src/libshader/shading`, `src/libshader/closures`, `src/include`) plus `public/`.

**Build.** All objects are built in `all`, because archcheck needs their `.o` and `.d` files.

## Link

```cmake
target_link_libraries(libRSLShade
    PUBLIC  openrendercommon                       # gotcha 22: the one shared copy
    PRIVATE libRSLRuntime openrendershadeop ${openrendertiff_libs} ZLIB::ZLIB
            $<$<BOOL:${HAVE_OPENEXR}>:${OPENRENDER_OPENEXR_LIBS}>)
```

- **Never** `libRSLInfo` (gotcha 42), `ribRender`, `ribRender_static` or `openrenderimageio`.
- **Undefined symbols are an error**, as for `libRSLRuntime`: ld64's default on macOS, `LINKER:--no-undefined` on Linux.

## Symbols

- **macOS:** `LINKER:-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/exports.txt` (one line, `_orRsls*`), `LINKER:-dead_strip`, and `LINK_DEPENDS` on the list.
- **Linux:** `LINKER:--exclude-libs,ALL` and `LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/exports.map` (`{ global: orRsls*; local: *; };`).
- **The headers' macro:** `#define OR_RSLS_API OR_VISIBLE` (`orplugin.h`).

## Install and package

- **Library and headers.**
  - `RSLShade.h` and `RSLShade.hpp` are appended to `OPENRENDER_PUBLIC_HEADERS` (`CMake/openRenderPublicHeaders.cmake`) and installed by the one existing `install(FILES ...)` rule into `OPENRENDER_INCLUDE_INSTALL_DIR`: `include` for the self-contained layout, `include/openRender` for FHS.
  - `libRSLShade` is installed to `CMAKE_INSTALL_LIBDIR`.
  - On macOS its `INSTALL_NAME_DIR` follows `libRSLRuntime`'s rule.
- **Package config.**
  - `openRenderConfig.cmake.in` names `openRender::RSLShade` in its component comment and adds no `find_dependency`: the image libraries are private to a shared library.
  - A consumer links `openRender::RSLShade` (and `openRender::RSLCompile` to compile). `openRender::RSLRuntime` arrives transitively at run time, but is not needed on the link line.
- **`INSTALL_ARTIFACTS.md`.** Rows for `libRSLShade`, both headers in the "Header Files" section and in the directory tree (`PluginAbi_InstallList`).
- **No ALIAS and no compatibility symlink:** this is a new name.

## Checks (details in checks-and-tests.md)

| Test | What it pins |
|---|---|
| `Shade_SymbolTable` | the export set is exactly `orRsls*`, non-empty; no exported State, Texturing or `rslo` name; three mutations fail |
| `Common_StateOwnership` | with `libRSLShade_internal` in its images, the private copies define none of `libRIBCommon`'s owned symbols |
| `Link_InfoRuntimeNotCoLinked` | the library is a checked image, not an owner (its closure holds `libRSLRuntime` only); a new case linking `libRSLShade` with `libRSLInfo` is caught (O-1) |
| `Link_ShadeCompileRuntime` | `libRSLCompile` + `libRSLShade` (+ `libRSLRuntime`) in one process: compile, load and run; all three are in NEEDED and loaded |
| `Link_ShadeRendererCoLink` | the renderer and the library in one process, each library session destroyed before the next `RiBegin` (O-11): equal images and results, no object left counted after a destroy, no interposition |
| `PluginAbi_InstallList` | the two new header names are unique ignoring case and listed in `INSTALL_ARTIFACTS.md` |
| `Shade_PackageConsumer` / `Shade_PackageConsumerFHS` (opt-in, O-12) | `DESTDIR` install (never `--prefix`, GitHub #23), the consumer built as C17 and C++20 from `tests/rslshade/consumer/`, loaded libraries asserted to come from the DESTDIR |
