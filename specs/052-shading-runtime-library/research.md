# Research: Shading Runtime Library (spec 052)

**Date**: 2026-12-09; the maintainer's answers and the drift check folded in on 2026-12-10. **Baseline**: master `fc3977b0`. The branch is 20 commits behind it (merge base `c37040e2`); plan.md's "Drift from master" lists what those commits change. The maintainer merges master before implement Phase 0.

**Method**: static reading of the worktree and of master. Plus one `nm` reading over the main checkout's macOS build of `libRSLRuntime.1.0.0.dylib`, dated 2026-12-03, not built at the baseline. No build or test was run for this stage. Every figure that needs a build is assigned to implement Phase 0 below, as spec 043's O-18 was.

Each item gives the **Decision**, the **Rationale** and the **Alternatives** that were considered and rejected. The maintainer approved every recommendation on 2026-12-10 (O-1 to O-12, listed in plan.md); no item is open.

---

## R1. Which State and Texturing symbols `libRSLRuntime` leaves undefined (FR-034)

**Finding.** None. `nm -u` over `libRSLRuntime.1.0.0.dylib` (main checkout, macOS, 2026-12-03) lists 447 undefined names. Two filters were run over them: a grep for the State and Texturing class names (no match), and a listing of the names that are neither `std::` nor LLVM, which all come from:
- `libRIBCommon` (`parseVariable`, `globalArena`, `error`/`warning`/`info`, `checkPluginVersion`, `checkPluginTable`, the matrix helpers, sampling, `CRefCounter`, `CFileResource`, `memoryInit`/`memoryTini`/`memoryNewPage`, `identityMatrix`, `convertColorTo`/`From`, the `Ri*Filter`/`Ri*Basis` tables);
- `libRIBShadeop` (`shadeopOperandData`, `shadeopOperandExec`);
- the system and C++ runtime;
- LLVM.

The class-name grep (`CAttributes|CXform|COptions|CTexture|TextureSystem|CDeclarations|CChannel|CPl|CVariable|patternTable`) matched only `parseVariable(CVariable*, ...)`, a `libRIBCommon` function. `otool -L` shows only `libRIBShadeop`, `libRIBCommon`, `libSystem` and `libc++`. This is what spec 029's "self-contained" rule enforces (ld64's `-undefined error`, `--no-undefined` on ELF).

**Why the standalone test needs `state_only_sources`.** `tests/shading_contract/case_standalone_context.cpp` itself constructs `new CAttributes()` and `new CXform()`. Those constructors are out of line, in `attributes.cpp` and `xform.cpp`. The engine reaches State only through inline header code and the handle accessors.

**Decision.** The library must define every out-of-line State and Texturing function it calls, in private copies (R4). `libRSLRuntime` needs nothing from them.

**Phase 0 task.** Re-measure on Linux (`nm -D --undefined-only`) and on the synced macOS tree. Record both lists in `validation.md`.

## R2. Where the library lives, and its names

**Decision.**
- Directory: `src/libshader/shade/`, Shading by the existing `src/libshader/` prefix of `domain-map.txt`, so no map line is needed.
- Public headers: `public/RSLShade.h` (strict C17) and `public/RSLShade.hpp` (C++20).
- Implementation: `api/` (the C entry points), `adapter/` (the internal `CRendererServices` implementation and the texture resolver/provider), `probe/` (the internal light probe, R14).
- Export lists: `exports.txt` (macOS) and `exports.map` (Linux).
- Names:
  - shared library `libRSLShade` (CMake target `libRSLShade`, exported `openRender::RSLShade`);
  - white-box archive `libRSLShade_internal` (not installed);
  - C prefix `orRsls` / `OrRsls` / `OR_RSLS_`;
  - C++ namespace `openrender::rsls`;
  - test directory `tests/rslshade/`, labels `rslshade` and `rslshade-package` (opt-in).
- The names are confirmed (O-8).

**Rationale.**
- The family is `RSLCompile` (compile), `RSLRuntime` (engine), `RSLInfo` (inspection). "Shade" names what an editor does with the library.
- No case-insensitive collision with `rslo.h`, `RSLCompile.h`, `RSLCompile.hpp`, `RSLShading.h` or `RSLShadingState.h` (`PluginAbi_InstallList` lower-cases base names).
- The prefix `orRsls` differs from `orRslc` in its last letter, as `rslc` differs from `rslo`.

**Alternatives.**
- `libRSLPreview`: names one use, not the capability.
- `libRSLShading`: collides in spirit with the uninstalled `RSLShading.h` stub (FR-005) and invites confusion.
- `libRSLExec`: obscure.

## R3. Packaging: the spec 043 pattern, applied

**Decision.**
- **Object libraries**, all with PIC, `CXX_VISIBILITY_PRESET hidden`, `C_VISIBILITY_PRESET hidden` and `VISIBILITY_INLINES_HIDDEN ON`:
  - `libRSLShade_api_obj` (api, adapter, probe glue);
  - `libRSLShade_state_obj` (R4);
  - `libRSLShade_texture_obj` (R5).
- **`libRSLShade` SHARED** over all three:
  - `PUBLIC` link: `openrendercommon`;
  - `PRIVATE` link: `libRSLRuntime`, `openrendershadeop`, TIFF, PNG, ZLIB, OpenEXR (when `HAVE_OPENEXR`);
  - LLVM is never linked directly (it is inside `libRSLRuntime`);
  - `SOVERSION ${OPENRENDER_COMPAT_SOVERSION}`, `EXPORT_NAME RSLShade`.
- **Exported symbols**:
  - macOS: `LINKER:-exported_symbols_list,exports.txt` (`_orRsls*`) and `-dead_strip`;
  - Linux: `LINKER:--exclude-libs,ALL` and `LINKER:--version-script=exports.map` (`{ global: orRsls*; local: *; };`). 043 found that libstdc++ keeps template instances visible under hidden visibility, so the version script is needed as well.
- **`libRSLShade_internal`** STATIC: the shared library's exact objects, for white-box tests (the oracle harness R11, the engine-change tests). It is not installed.
- **No static archive** (clarified).
- **Install**:
  - `install(TARGETS libRSLShade EXPORT openRenderTargets ...)`;
  - `RSLShade.h` and `RSLShade.hpp` appended to `OPENRENDER_PUBLIC_HEADERS` (`CMake/openRenderPublicHeaders.cmake`; the one `install(FILES)` rule in `src/ri/CMakeLists.txt` installs them);
  - `INSTALL_ARTIFACTS.md` "Header Files" section and directory tree (both checked by `PluginAbi_InstallList`);
  - a component line in `CMake/openRenderConfig.cmake.in`'s header comment.
- **Package dependencies.** The image libraries are PRIVATE dependencies of a shared library, so a consumer needs no `find_package(TIFF)`. This is the precedent of `openRenderConfig.cmake.in:81`; the config has no `find_dependency`.

**Rationale.** This is exactly the mechanism `Compiler_SymbolTable` and `Compiler_PackageConsumer` already prove on both platforms. `libRSLRuntime` stays a NEEDED dependency (shared, default visibility), so `libRSLShade` binds the engine and `libRIBCommon` from the one shared copy (gotcha 22).

**Alternatives.** An installed static archive was ruled out at clarify. A single object library mixing the facade and the private copies would hide which objects are copies, which the symbol tests need to know.

## R4. Graphics State compiled privately

**Decision.** `libRSLShade_state_obj` compiles these files from `src/ri/state/`:
- the `state_only_sources` list: `attributes.cpp`, `channelRegistry.cpp`, `options.cpp`, `pl.cpp`, `xform.cpp`, `displayChannel.cpp`, `variableLookup.cpp`, `shaderParameterHooks.cpp`;
- plus **`declarations.cpp`**, for `CDeclarations`, the standard declared table that the adapter's `globalVariable(i)` and `retrieveVariable` answer from (R7).

Phase 0 confirms the closure with a link of the facade's first test (a missing out-of-line definition is a link error under `--no-undefined`/`-undefined error`).

**Include path.** It mirrors `tests/unit/state/CMakeLists.txt`:
- `src`, `src/ri/state`, the build directory;
- a **staging directory** holding copies of `ri_config.h` and `ray.h`, so that `src/ri/core` (with its Shading shims `shader.h`/`shading.h`) is not on the path;
- the inherited `src/ri/{core,hiders,geometry}` directory entries filtered out as `src/libshader/shading/CMakeLists.txt` does.

Archcheck resolves each translation unit's includes with its own path (`flags.make`/`ninja -t commands`), so a different path could resolve a header to a different file and create an edge. Mirroring an existing, green target removes that risk.

**Per-image statics (intended).** These give the library its own copy, isolated from the renderer's:
- `CDeclarations`' `g_acquired`, `g_declared`, `g_globals`, `g_variables`;
- the channel registry;
- `shaderParameterHooks.cpp`'s installed-hooks pointer.

**The hook pointer matters.** `CAttributes::CAttributes()` calls `checkParameters()` through the image-local hook pointer (`attributes.cpp:175`), so a library session must install `&libshader::shaderParameterHooks()` (the immutable table defined in `libRSLRuntime`'s `shaderParameters.cpp`) into **its own** copy. The library does this once, at the first session creation, under a `std::once_flag`. The table is immutable, so installing it once per process image is safe.

**Shared through `libRIBCommon` (one copy, by design).** `stats` (the `atomicIncrement(stats.numAttributes)` in every constructor), diagnostics, `globalArena`. Gotcha 22 holds: `libRSLShade` defines none of `libRIBCommon`'s owned symbols. `Common_StateOwnership` checks it with `libRSLShade_internal` added to its image list (R18).

**Alternatives.**
- Linking the renderer: forbidden (FR-001).
- A shared `libRIBState`: would make Graphics State a public, versioned target, which is out of scope. DB-023's direction ("per-domain OBJECT targets") is a later spec.
- Reusing the test-only `state_only_sources`: a STATIC archive with default visibility, not meant for installation.

## R5. Texturing compiled privately, and editor textures (option C)

**Decision: the private copy.** `libRSLShade_texture_obj` compiles `texture.cpp`, `texmake.cpp`, `imageInput.cpp`, `imageInputExr.cpp`, `imageInputPng.cpp`, `imageInputRgbe.cpp`, `imageInputTiff.cpp` and `textureSystem.cpp`. That is `tests/unit/texture_only`'s `texturing_only_sources`, a target archcheck already reads.
- **No `imageInputOiio.cpp`** and no `HAVE_OIIO`, so OpenImageIO stays in `libRIBImageIO` alone (`ImageIO_SingleCopy`, the utility-library rule) and the library's image backend is `legacy`.
- `HAVE_OPENEXR` when the build has it.
- No 3D-texture, brick-map, point-cloud or GI source (FR-012: those services answer "none").

**Decision: the editor's textures.** Both routes reach `CTextureSystem`'s own `handle()`, filters and wrap rules.

1. **File route.** The adapter's `CTextureFileResolver::locate(result, name)` calls the host's `resolveTexture` callback (name in, path out). With no callback the name is used as a path relative to nothing: an absolute path or a path the host gave. The library has no search path of its own (FR-024).
2. **Memory route.**
   - Today the resolver only returns a path, and `textureLoadTexture` (`texture.cpp:2881`) goes `textureLocate` → `TIFFOpen` → disk cache → `buildSynthesizedPyramid(fn)` → `readSynthesizedTexture<T>`.
   - **Texturing change T1** (internal, image-neutral). `CTextureFileResolver` gains one defaulted virtual:
     ```cpp
     virtual bool provideImage(const char *name, CProvidedImage &out) const { return false; }
     ```
     `textureLoadTexture` asks it **before** `textureLocate`.
   - When it answers, a new `buildSynthesizedPyramidFromMemory(const CImageInfo &, const void *pixels, ...)` builds the same `CSynthesizedPyramid` that `buildSynthesizedPyramid` builds after decoding a file: the same `adjustSize`, the same 2x2 reduction, the same periodic wrap. It is followed by the unchanged `readSynthesizedTexture<T>`.
   - The renderer's `CSearchPathResolver` does not override it, so its path is byte for byte today's.
   - **Proof of identity**: the same pixels given as a PNG file through the file route and as memory through the memory route give bit-identical lookups (`Shade_TextureMemoryParity`).
   - **Shape of the callback (O-3)**: `describeImage(name) → width, height, channels, sample type (8-bit, 16-bit, float)`, then `readImage(name, rowStride, dest)` into a buffer the library owns. The engine builds the mip levels, so the editor never filters.
   - The host gives the whole level-0 image. One that holds tiles copies them into the buffer. A tiled, already-mipmapped host source (one `CTileSource` per level) is a possible later MINOR step.
   - **Environments and shadow maps from memory** are not served in 1.0. `textureLoadEnvironment` has no synthesized path, and a lookup happens during an evaluation, so there is no per-feature status to return: when the host holds the name in memory (`describeImage` answers), the library emits one record of category `OR_RSLS_CAT_TEXTURE` that names `OR_RSLS_FEATURE_ENV_MEMORY`, the call's status stays `OR_STATUS_OK` and the shader gets the engine's substitute. From a file they work through the file route.
   - **Name stability**: a texture name is loaded once per session (the texture system caches by name, as in a frame). To show changed pixels the editor uses a new name or a new session. This is documented and pinned by `Shade_TextureNameStable`.
3. **Lifetime and threads.**
   - One `CTextureSystem` per session (`createTextureSystem`), living as long as the session. The renderer's is per frame, which is unchanged.
   - `numThreads` = the session's `maxConcurrentEvaluations` (R9). `maxMemory` comes from a session option, defaulting to the renderer's default texture memory. `diskCacheEnabled` is **false**: the texture disk cache would write baked TIFFs, and SC-003 requires that a session creates no file.
   - `loadMutex` is a session-owned `TMutex`. The textures-only rule of gotcha 25 holds: nothing that holds it calls `handle()`.
   - Shading reaches the system through `textureSystem()` of the adapter.

**Rationale.** Option C as clarified. The pyramid builder already exists for decoded files, so a memory source reuses it unchanged and the filtered result cannot differ.

**Alternatives.**
- An editor-filtered lookup: rejected at clarify.
- A `CTileSource` per host tile level: more API surface for 1.0 and needs the host to build mips. Kept for a MINOR step.
- A temporary PNG written by the library: creates a file (SC-003).

## R6. Process-wide engine state and threading B (FR-026)

**Inventory** (from reading `src/libshader/shading`, `closures` and `src/common`). The table says how each item is handled.

| State | Kind | Risk for two sessions | Handling |
|---|---|---|---|
| `CShadingContext::s_defaultServices` | plain static pointer | read directly by `newState()` (`shading.cpp:1804`) and `getServices()` (`shading.h:771`), and through `defaultServices()` by every load- and bind-time lookup (`serviceLookup.cpp` `lookupVariable`/`lookupDSO`/`lookupGlobalID`/filters, `shaderBind.cpp:65` `bindCoordinateSystem`, `sloBackend.cpp:142`, `textureCalls.cpp:60,74`, `shaderPl.cpp`) | **E1**: a thread-scoped services override (below) |
| a state's `services` | set at `newState()`, kept on the free list | a context reused across sessions keeps the first session's services | the library owns its `CShadingContext`s: one pool per session (R9) |
| `.rslo` parser globals (`currentData`, `currentStringSlots`, `rsloLineno`, flex buffers) | process globals, not re-entrant | only the per-`ShadingSystem` `cacheMutex` serialises them | **E2**: a process-wide parse lock inside `parseShader` |
| `globalArena` | one unsynchronised arena in `libRIBCommon` | the `.rslo` parse (both passes), `ShadingSystem::bind` step 7 (`initialise`, outside any lock), and texture synthesis under `texture.cpp`'s function-local `synthesisMutex()`. With two copies of `texture.cpp` there are **two** mutexes over the **one** arena. `RiBegin`/`RiEnd` (`renderer.cpp:109/179`), the RIB writer, the preview and the data viewer call `globalArena.init()`/`tini()` unconditionally | **E3**: an Infra arena lock and a reference-counted `init`/`tini` (approved, O-2) |
| JIT engine (`CLLVMJitEngine::getInstance()`, one `LLJIT`) | process singleton, caches keyed by bare shader name, never freed | same name, other bytes: stale code. The `<name>.shadeops` slot array is rebound on every load (one session overwrites another's DSO pointers). `lookupInitEntry`/`getCachedMetadata` read without the lock | **E4**: buffer loads into a JITDylib of their own (R8); E5: the two reads take the lock |
| default irradiance sampler, default closure consumer, the five test observers, `ClosureFrame::fallback()` | process statics | not reached: the library offers no GI and no closures (FR-019), and installs no observer | none; documented |
| `standardGlobals()` (`shaderNetwork.cpp:27`, `call_once` over the first caller's services) | process static | reached only by `runShaderNetwork`; networks are reserved (FR-019) | none in 1.0. The adapter's 29 globals equal `CDeclarations`' standard set (R7), so the table would be the same anyway. Recorded as a hazard for the MINOR step that adds networks |
| warn-once flags (`serviceLookup.cpp:31-35`, `textureCalls.cpp:30-36`, `traceCalls.cpp:32`, `shading.cpp:1806,2014,2114,3350,3394`, ...) | process atomics | a "once" warning reaches the first session only | accepted and documented (O-10); tests compare results across sessions, not warning counts |
| diagnostic sink | process sink plus `installThreadDiagnosticSink` (spec 043) | — | every `orRsls*` call installs the session's capture as the thread sink and restores the previous one (043's `SCompileScope`) |
| shader backend, closure and Bxdf registries | process, mutex-guarded, immutable in practice | none | none |
| `thread_local` init/JIT pointers (`sloBackend.cpp:55,149`, `shaderBind.cpp:36-41`, `rsloInit.cpp:103`, `rslOps.cpp`, `activeContext.cpp:4`) | per thread, set and cleared around each call | none | none |
| `log_*` (`logging.hpp`), `getenv("ORENDER_INSTR_LEVEL")`, `getenv("OPENRENDER_DUMP_JIT_IR")` | process; write to stderr when the variable is set | FR-024 | R16 (O-6: documented developer switches) |

**E1, the thread-scoped services override.** This is the "small, image-neutral Shading change" the maintainer allowed at clarify (O-2 adds the Infra change E3), mirroring `installThreadDiagnosticSink`:

```cpp
// shading.h (CShadingContext, static)
static CRendererServices *installThreadServices(CRendererServices *svc); // returns the thread's previous override
static CRendererServices *defaultServices();   // thread override if set, else s_defaultServices
```

- `newState()` and `getServices()` read `defaultServices()` in place of `s_defaultServices`.
- Every other reader already calls `defaultServices()`.
- The renderer never installs an override, so the accessor returns `s_defaultServices` and every image is unchanged.
- The library installs its adapter around every load, bind and evaluation (RAII, restored on every exit). Each library context's states are therefore created with that session's services, and every load- and bind-time lookup asks that session.
- Cost: one `thread_local` load per lookup.

**Rationale.** Scoping at the thread and call level is the smallest change that makes the existing global read per-session without touching any signature. The alternative, threading a services parameter through `parseShader`, `bindCoordinateSystem`, `serviceLookup` and the PL parser, edits dozens of signatures in both backends.

## R7. The adapter: what the library implements of `CRendererServices` (FR-012)

**Decision.** One internal class, `openrender::rsls::detail::CShadeServices final : public CRendererServices`, in `adapter/shadeServices.{h,cpp}`. It is the only implementer in the library. Its header is not installed and `static_assert`s `kRendererServicesVersion` MAJOR 2.

| Member | Answer |
|---|---|
| `getAttribute` (Attribute, Option, RendererInfo) | host `getAttribute` callback (scope, name, expected type) → copied into `AttributeValue` (the inline buffer for at most 16 floats, the host's pointer for strings, valid until the evaluation returns). No callback: `Unavailable` |
| `getMessage` | **library-answered** from the preview scene: `Surface`/`Displacement` read the bound instance of that role in the evaluation; `Light` reads the light the illuminance loop is on (spec 026's rule unchanged); `Atmosphere`/`Interior`/`Exterior` answer `NotFound` (no such shaders in 1.0). The host does not implement messages: the library holds the instances |
| `getShaderName` | the logical name of the bound instance of that role |
| `getMatrix` | `"current"`/`"camera"` identity (the batch is in camera space); `"world"`, `"object"`, `"shader"`, `"light"` from the transforms the host gave the evaluation and the bound instances (each with an optional shutter-close key, FR-014); any other name → host `getMatrix` callback; colour spaces as the engine names them. Bind phase: the same, without "object" and "light" (services 2.8.0's rule) |
| `tracer()` | `nullptr` in 1.0 (O-4): every ray is a miss with the engine's one warning, delivered as a record |
| `maxGridSize` | session option (R10) |
| `numGlobalVariables`, `globalVariable(i)`, `retrieveVariable` | the private `CDeclarations` (acquired once per process image by the first session, released by the last), whose standard set is the renderer's own source (`declarations.cpp`); pinned by `Shade_GlobalsMirror` against the renderer's table |
| `shutterOpen`, `shutterClose`, `invShutterTime` | preview settings, default 0, 1, 1 |
| `dxdPixel`, `imagePlane`, `projection`, `clipMin`, `clipMax` | preview settings, defaults documented in the contract (a 1-unit image plane, perspective, clipping `C_EPSILON`..`C_INFINITY`) |
| `additionalParameters` | 0 |
| `hasIlluminationHook` | false |
| `worldBmin`/`worldBmax` | preview setting (the scene bound), default the unit cube |
| `getPhotonMap`, `getCache`, `getTexture3d`, `texture3dResolve/Lookup/Store` | none (`nullptr`, 0, no-op) |
| `textureSystem` | the session's `CTextureSystem` (R5) |
| `getGlobalID` | the session's category table (light categories), a library-owned trie |
| `setOffendingObject` | recorded in the diagnostic's context |
| `shootStep` | the renderer's default |
| `getFilter`, `getStepFilter` | the standard `Ri*Filter` tables of `libRIBCommon` by name, as `CRendererServicesImpl` does |
| `getDSO` | the shadeop scan of `libRIBShadeop` over the session's `shadeopDirs` (no environment, no default directory) |

**Spec 041.** When 041 lands, any member or light-path change is absorbed here and in R14's probe, never in the public table (FR-032a).

## R8. Loading from memory (FR-016) and the edit loop

**Decision.**

- **Every library load is a buffer load.** A path load reads the file into memory, then goes through the same buffer route with the file's basename as the logical name. The library therefore never inserts a bare name into the engine's name-keyed caches and never uses `ShadingSystem::find`'s file route. The renderer's path route is untouched.

- **`.rslo`, engine change E6.** Add `CShader *parseShaderBuffer(const char *logicalName, const void *bytes, size_t length)` beside `parseShader` in `rslo.y`:
  - it uses `fmemopen(bytes, length, "r")`, so the two passes and the `fseek` work unchanged (POSIX; the project is Unix-only, Principle VI);
  - it shares the body with `parseShader` through one internal function that takes an open `FILE *`;
  - `parseShader(name, path)` keeps its signature and opens the file as today.

  Byte neutrality for the path route is proved by `Loader_BufferEqualsPath` (every shipped `.rslo`: the description loaded both ways is equal field by field and in its code array) and by the byte oracle.

- **`.slo`, engine change E7.** Add `CShader *parseSloShaderBuffer(const char *logicalName, const void *bytes, size_t length, CSloModuleHandle *module)` in `sloLoader.cpp`, plus `CLLVMJitEngine::compileShaderFromBuffer(...)`:
  - **Parsing.** The bitcode is parsed **once** from a `MemoryBufferRef`, for both the metadata and the module. Today's path route parses twice, and that stays.
  - **Version check.** The same format check runs.
  - **Own JITDylib.** The module goes into a **JITDylib of its own**, created per load with the process-symbol generator attached, so `op_*`/`rsl_*` resolve as today.
  - **Entry points.** `<name>`, `<name>_init` and `<name>.shadeops` are looked up **in that JITDylib**. They are written into the returned shader's payload (`jitEntry`, `jitInitEntry`), and the slot array is bound with the session's `getDSO` (E1).
  - **No name-keyed cache.** None of the name-keyed caches is read or written.
  - **Unload.** The handle removes the JITDylib (`ExecutionSession::removeJITDylib`, present in the LLVM 22 and 23 headers on the Mac; Phase 0 checks Linux's LLVM 18 and Phase 1 the floor of 15).

  Why this is safe:
  - Two loads of the same name, or the same bytes in two sessions, are separate modules with separate DSO slots.
  - Names are not rewritten, so the module and its metadata are untouched.
  - Memory is returned on unload, which bounds SC-007 for `.slo`.

  `sloBackend.cpp` reads `jitEntry` and `jitInitEntry` from the payload (lines 93, 107, 155, 195, 205) and calls no by-name lookup; only `sloLoader.cpp:307` calls `lookupInitEntry`. A buffer-loaded shader therefore never runs a renderer-loaded init.

- **E5.** `lookupInitEntry` and `getCachedMetadata` take `compileMutex_`. This is a data-race fix and image-neutral.

- **Refusing what cannot be identified** (no engine change). The library itself:
  - requires a `.rslo` buffer to begin with `#!version` and accepts it only if `formatVersionReadable` passes. Today the grammar accepts a file with no stamp unchecked;
  - refuses a `.slo` whose load left `jitEntry == nullptr`. Today the engine returns such a description and warns at execute time.

  Both are `OR_STATUS_UNSUPPORTED` (an unsupported format version) or `OR_STATUS_ERROR` (unreadable), each with a record.

- **Format detection.** `#!version` → `.rslo`; the LLVM bitcode magic `BC\xC0\xDE` (or the wrapper magic `0x0B17C0DE`) → `.slo`; anything else is `OR_STATUS_BAD_ARGUMENT`. The caller may also state the format.

- **Content key.** A loaded shader is identified by its handle. The library computes a 64-bit content hash (the bytes folded with `openrender::sampling::detail::mix`, `common/sampling.h`), used only for the default instance key (R12) and diagnostics, never as a cache key across sessions.

- **Binding without a file route: engine change E8.** `ShadingSystem::adopt(CShader *desc)` inserts a pre-loaded description into that system's cache, so `bind()` finds it and never reaches a backend's `load()`.
  - The library keeps **one `ShadingSystem` per loaded-shader handle**, with exactly one description. A `ShadingSystem` is a vector and a trie.
  - So binding uses spec 033's `ShadingSystem::bind` and its one-layer `ShaderGroupBuilder` (FR-017), names no backend, and the name-keyed cache can never serve another load's description (US1.3).
  - The renderer never calls `adopt`.

**Alternatives.**
- A temporary file: not needed, the buffer route exists.
- Renaming the JIT symbols to unique names in one shared JITDylib: needs a rewrite of the metadata's name references and keeps every module forever.
- One `ShadingSystem` per session with unique internal names: `shadername()` and diagnostics would see the internal name.

## R9. Threads, contexts and evaluation slots

**Decision.**
- A session has a pool of **evaluation slots**, `maxConcurrentEvaluations`: a session option, default 8, range 1 to 256.
- Each slot owns a `CShadingContext(threadIndex = slot)` and that index's `TexturePerthread`.
- An evaluation call takes a free slot for its duration and returns it. With none free it waits on a condition variable, so a caller with more threads than slots is served, not refused.
- Instances are not shared between concurrent evaluations: an evaluation that names an instance another evaluation is using returns `OR_STATUS_BAD_ARGUMENT` (the "instance is not shared" rule, detected with an atomic in-use flag, never a data race).
- Loaded shaders and the session itself are shared read-only.
- Loads and binds take the engine's own locks (E2, E3) and the library's session lock for the handle tables. Evaluations take no library lock beyond the slot.
- The library starts no thread. Every callback runs on the thread that made the call.

**Rationale.** Threading B as clarified. A context is the engine's per-thread unit (`CShadingContext(int thread)`), and its states keep the services they were made with, so contexts never cross sessions.

## R10. Batch limits (O-9, confirmed)

**Measured by reading:**
- The engine sizes every state's buffers from `services->maxGridSize()` and asserts `numVertices <= maxGridSize` in `shade()` (`shading.cpp:1130`).
- The renderer's default is `DEFAULT_MAX_GRIDSIZE` = `16 * 16` = 256 (`src/ri/core/ri_config.h:43`, `options.cpp:437`).
- `Option "limits" "gridsize"` accepts 128 to 100000 (`rendererContext.cpp:1958-1965`).
- The spec 026 contract double answers 64.

**Decision.**
- `maxGridSize` is a session option: default **256** (the renderer's, so the parity oracle compares like with like), range **128 to 100000** (the renderer's own range).
- A grid's `gridU * gridV` and a point set's count must be at most `maxGridSize`. A larger batch is **refused** (`OR_STATUS_BAD_ARGUMENT`), never chunked: chunking a grid changes `Du`/`Dv` at the seams and the batch key.
- A batch of zero points is refused (`OR_STATUS_BAD_ARGUMENT`), never a no-op that hides a caller bug.
- A grid needs `gridU >= 2` and `gridV >= 2` for derivatives. A 1 x n grid is accepted as the engine accepts it, and its missing direction degrades as the engine does.

**Memory per state.** It is linear in `maxGridSize`: the standard varyings, times 3 for a 2-D grid's derivative tail, plus the shader's locals. Phase 0 measures it at 256, 4096 and 65536 with the first facade test and records it in `validation.md`. The contract states the default and the range, not a byte figure.

## R11. The parity oracle for SC-002 (FR-021)

**Finding.** `case_standalone_context.cpp` is **not** a valid oracle for the facade:
- it loads with `parseShader`/`parseSloShader` and builds `CProgrammableShaderInstance` directly, so it never runs `ShadingSystem::bind` or the backend's `initialise()`, and parameter defaults are not bound;
- it fills a state by hand and calls `execute()`, not `shade()`.

**Decision.** A new in-tree white-box harness, `tests/rslshade/oracle/engine_oracle.cpp`, links `libRSLShade_internal`, `libRSLRuntime` and the private State objects. It drives the engine **directly**, the way a hider does:
1. `ShadingSystem` (the path route, `find` with a resolver over the build's shader directory), `bind` with the same parameters;
2. a `CShadingContext` with the same `CShadeServices` (installed with E1);
3. `ShaderGlobals` built by the same rules, then `shade(globals, source)`.

The facade test runs the same batch through `orRsls*` and compares `Ci`/`Oi` (surface), `P`/`N` (displacement), `L`/`Cl`/`Ol` (light) bit for bit.

The oracle differs from the facade in exactly the parts under test (the public API, the buffer route, `adopt`, the probe surface of R14 for lights), never in the engine. For lights the oracle runs a one-light scene through the same probe surface, loaded by path.

**Corpus.** Every shipped surface, displacement and light shader in `.rslo` and in `.slo` (JIT builds), on a 16 x 16 grid and a 64-point point set, with the shader's defaults and one set of non-default parameters. The shader list is read from the build's `shaders/` directory (no git, no hand list). The SC-002 count is reported per type and format.

## R12. Determinism (FR-022)

**Decision.**
- **Sample keys.** An evaluation's sample keys are taken from the caller (`sampleKey` per point, optional) or derived as `mix(seed, batchId, pointIndex)` with `common/sampling.h`'s mixer. `seed` and `batchId` are evaluation fields.
- **Batch key.** `mix(seed, batchId)`.
- **Instance key** (`IShaderBindHost::takeInstanceKey`). The bind option `instanceKey`, or by default `mix(sessionSeed, contentHash, role, ordinal)`, where the ordinal is the n-th instance created from that loaded shader. Two instances of one shader in one role therefore draw different streams, and the key depends on the caller's call order, never on a process counter.
- **Sampling config.** `CShadingContext::setSamplingConfig` gets the session seed.

A result is then a function of the inputs whatever the slot, the thread or the call order (`Shade_Determinism`: one batch run at slot 0 and at slot 7, from 1 and 8 threads, in two orders).

## R13. Lifetimes (FR-027)

**Decision.** Handles are reference counted internally.
- **Who holds what.** A loaded shader holds its session; an instance holds its loaded shader; a scene holds its light instances.
- **Destroying the session.** `orRslsSessionDestroy` marks the session closed. Later calls on its children return `OR_STATUS_BAD_ARGUMENT` with a record ("session destroyed"), except the release functions, which free. Memory goes when the last handle is released. This is US5.3's "documented ownership rule". A program that also renders must reach that point, session destroyed and every handle released, before `RiBegin` (O-11).
- **No reuse of released handles.** A released handle is never reused for another object: handles are heap objects carrying a generation word checked on entry. A stale handle gives `OR_STATUS_BAD_ARGUMENT` while its memory is still held, and undefined behaviour after the final release. That is documented as for any C API, and the generation check catches most cases in tests.
- **No pointer into caller memory** is kept past the call, except the host `user` context, whose lifetime the caller states (the session's).

## R14. Lights (FR-023, US4)

**Decision.**
- **A preview scene.** It is a handle holding light instances, each with a transform (`from` at shutter open, an optional shutter-close key).
- **Binding a light.** A light instance is bound like any instance, with role `LIGHT`, through `ShadingSystem::bind`, whose host `registerLight` adds it to the session's light list. `createCategories()` runs as in the renderer (gotcha 40, GitHub #199).
- **Surface evaluation.** The surface's private `CAttributes` (a copy per evaluation slot) carries the scene's lights as its active lights, in the order they were added. `shade()` then runs them through `iterateLights` exactly as a render does (classic `illuminate`/`solar`).
- **Running a light shader alone.** FR-020 asks for `L`, `Cl` and `Ol`, so the library runs an **internal probe surface** over a one-light scene. `probe/rsls_lightprobe.sl` is `illuminance(P) { ... }`, which stores the light's `Cl`, `Ol` and `-L` into output parameters; it is compiled at build time to `.rslo` and embedded in the library as bytes (O-5).
  - This keeps every light on the engine's own path (no reimplementation and no new Shading entry point), so it overlaps neither 041's service entries nor its refactor of `iterateLights`, which keeps the same statements.
  - The probe is compiled into the build directory of `src/libshader/shade/` and is not under `shaders/` or `tests/shaders/probes/`, so the 138-shader checks do not move.
  - When 041 lands, its adapter may replace the probe internally. That is an adapter change, not an API change.
- **Ambient lights.** `illuminance` never runs an ambient light (one with neither `illuminate` nor `solar`, such as `ambientlight`). The probe therefore also writes `ambient()` into a fourth output, and a light evaluated alone reports `Cl` from that output, with `L` and `Ol` left at the engine's values (0 and 1). The guide states this per light kind.
- **The light corpus of SC-002** is every shipped shader of type light except `arealight`, which needs `AreaLightSource` (reserved, `OR_RSLS_FEATURE_AREALIGHTS`). The deprecated `quadlight` and `spherelight` are classic lights and are included. The list is read from the build's compiled shaders by type, and the exclusion is a named list in the test, so a new shipped light joins automatically.
- **Not offered in 1.0.** Area lights (`AreaLightSource`), and light categories from the host beyond the shader's own `__category`.

## R15. Failure as a value and the corpus (FR-024, SC-005)

**Decision.**
- **No exception crosses the C API.** Every C entry is `noexcept` and catches everything. An engine `error()` during a call is captured by the thread sink (R6). A call that produced an error record fails with `OR_STATUS_ERROR` when the engine's result is unusable (a `nullptr` description, a refused bind) and succeeds with the record otherwise (a warning, a missing texture's substitute).
- **Engine exits on the facade's path.** `diagnosticsPrintDefault` calls `exit(-1)` on a severe message **only when no sink is installed**, and the library always installs one. Phase 0 greps the facade-reachable engine code for `exit(`/`abort(`/stdio; any hit on the load, bind or run path is reported before Phase 3.
- **`Shade_NoExitGrep`** (label `rslshade;architecture`) scans `src/libshader/shade/` with 043's `noexit_grep` program and its allowlist format.
- **The corpus** (`tests/rslshade/bad/`, at least 25 cases):
  - empty, truncated and garbage buffers;
  - a `.rslo` without a stamp, with a future MAJOR and with a future MINOR;
  - a `.slo` of a future format;
  - a `.slo` in a no-JIT build;
  - wrong shader type for the role;
  - an unknown parameter, a wrong type, a wrong array length, an output parameter set;
  - a null batch, a zero-point batch, an oversized batch, a grid whose `gridU * gridV` does not match;
  - a null required field;
  - a callback returning an out-of-range type or count;
  - a C++ wrapper callback that throws;
  - a missing texture, a missing shadeop module;
  - a destroyed session's child;
  - a stale handle;
  - a light evaluated as a surface;
  - an evaluation on an instance already in use.

  Each case gives a failure status, at least one record, nothing on stdout or stderr (the runner captures both), and a correct next call.

## R16. Environment variables and the engine's own log (FR-024, O-6)

**Finding.** The library's own sources read no environment variable. Two engine sites on the facade's path can:
- `CLLVMJitEngine`'s constructor reads `OPENRENDER_DUMP_JIT_IR`;
- `logging.hpp`'s `log()` calls `orender_log_init()`, which reads `ORENDER_INSTR_LEVEL` and `ORENDER_INSTR_OUTPUT` once per process and, **only when the variable is set**, writes `log_error`/`log_info` lines to stderr. The sites are `llvmJit.cpp:64,102,146,154,213,227` and `shadingSystem.cpp:111` (step 3 of `ShadingSystem::bind`).

**Decision.**
- The library's new engine entries (E6, E7) report through `error()` (records), not `log_*`.
- The library does reach `shadingSystem.cpp:111`: it is step 3 of `ShadingSystem::bind`, so every library bind goes through `log_info`, and the first one in a process runs `orender_log_init()`'s `getenv`.
- The remaining engine switches (`bind`'s `log_info`, the LLJIT creation failure, `OPENRENDER_DUMP_JIT_IR`) stay as **documented process-level developer switches of the engine**: the engine reads them, not the library, and they print only when a developer sets the variable. The guide lists both.
- `Shade_NoEnvironment` checks the library's sources and a run with the variables unset.

**Alternative, rejected.** Converting every `log_*` site in Shading to records would change the renderer's opt-in instrumentation output, which is outside 052.

## R17. Architecture (Principle VIII, FR-002)

**Findings.**
- Archcheck classifies **per source file**, never per target (`domain-map.txt`: the file rule, then the longest prefix).
- Link edges are attributed to source files, and a definer in the same class or Infra satisfies a reference. A `src/ri/state/*.cpp` compiled again into `libRSLShade` is still GraphicsState, and its duplicate definitions merge into the same definer set, so they add no edge.
- State and Texturing are already compiled into `ribRender`, `ribVector`, `ribOut`, `state_only_sources` and `texturing_only_sources`.
- The facade's own sources (`src/libshader/shade/**`) are Shading. Their edges go to GraphicsState, Texturing, ShaderDSO and Infra, all of them allowed (`domain-rules.txt`: `Shading -> GraphicsState Texturing ShaderDSO`).
- The private Texturing copy includes only Infra (`ri_config.h`), its own headers and the image libraries. No `orImageIO.h` is included without `HAVE_OIIO`.

**Decision.**
- No `domain-map.txt` line.
- No allowlist line.
- **No constitution change**: `libRSLShade` is a Shading library (D30 part 2), not a utility library. It wraps no third-party capability for several domains, so the ImageIO-style rule does not apply.
- The private objects are built in `all`. Archcheck exits 2 on an object without `.o`/`.d`, and since master `a48b576f` (#226) it finds targets through `CMakeFiles/TargetDirectories.txt`, which lists the new object targets automatically.
- The staging include directory (R4) keeps their includes resolving exactly as in `state_only_sources`/`texturing_only_sources`.

**Registry.**
- DB-023 ("Domains are not build targets"): not extended (no new cross-domain include). A note records that a second Shading target compiles State and Texturing sources privately.
- DB-024: unchanged. The consumer and tests use only the public headers, so no new `CONSUMER` edge into internals beyond the tests' own white-box targets, which FR-002 allows.

## R18. Symbol, co-link and ownership tests

1. **`Shade_SymbolTable`**, modelled on `Compiler_SymbolTable`.
   - The shared library exports only `^_?orRsls` (macOS `nm -gUm`, Linux `nm -D --defined-only`), and the export list is not empty.
   - No exported name contains `CAttributes`, `CXform`, `CTextureSystem`, `CDeclarations` or `rslo`.
   - Mutations `export-extra`, `empty` and `leak-state` make it fail.
2. **`Common_StateOwnership`** gains `libRSLShade_internal` in its image list. Its rule ("every owned symbol is defined only in `libRIBCommon`") then proves the private copies define none of `libRIBCommon`'s symbols (gotcha 22).
3. **`Link_InfoRuntimeNotCoLinked` (O-1).** Its owners are the two images that define the `rslo*` parser globals (`OWNER_NAMES RSLRuntime RSLInfo`).
   - `libRSLShade` has `libRSLRuntime` in its NEEDED closure, so listing it as an **owner** would make pass 2 fail on the library itself.
   - The library is therefore a **checked image** (pass 2 scans every image's closure already), not an owner. A new case, a scratch program linking `libRSLShade` and `libRSLInfo`, must be caught (through the script's `EXTRA_DEPS` and `EXTRA_LINK_DIR` options, which exist for such runs). FR-003 and SC-008 say so.
4. **`Link_ShadeCompileRuntime`** (FR-003, SC-008). A program links `libRSLCompile` and `libRSLShade` (and so `libRSLRuntime`). It compiles a shader in memory, loads and runs it, and asserts with `otool -L`/`readelf -d` that all three are loaded (043's `--as-needed` lesson: the program calls both APIs).
5. **`Link_ShadeRendererCoLink`** (FR-034). A program links `libRIBRender` (the renderer, `ribRender` shared) and `libRSLShade`.
   - It runs, in this order: library session 1; a small render with `RiBegin`/`RiEnd` to a file display; library session 2; the render again. **Each library session is destroyed, with every handle released, before the `RiBegin` that follows it** (O-11). The two images equal a renderer-only run, and the two sessions' results equal a library-only run.
   - After each destroy it checks that the object counters of `CStats` (attributes, transforms, shaders, instances, parameters, textures) are what they were before the session, so a destroyed session leaves nothing that the next `RiBegin` would reset.
   - It asserts that the renderer's references to `CAttributes::CAttributes()` and `CTextureSystem` bind inside `libRIBRender` (macOS `nm -m` "(from libRIBRender)" on the program; Linux `LD_DEBUG=bindings`), and that `libRSLShade` exports none of them (item 1).
   - **The use is serial, by whole sessions** (O-11): every library session must be destroyed before `RiBegin`, in every build. Two reasons: the renderer's own RIB-side uses of `globalArena` stay unlocked (E3 covers only the Shading and Texturing users), and `CStats::reset()` (`RiBegin`) and `CStats::check()` (`RiEnd`) count the whole process's live objects. The library cannot see `RiBegin` without linking the renderer, so it cannot detect a breach.
6. **RTTI across the hidden boundary.**
   - The facade code uses no `dynamic_cast`/`typeid` on types whose typeinfo belongs to `libRSLRuntime`.
   - The engine's `dynamic_cast`s (`patternNodeOf`, `bxdfInstanceOf`) run on engine-made objects only.
   - `Shade_RttiBoundary` binds and runs a shader whose attributes carry the null Bxdf and pattern slots on both platforms, so a broken cast would surface.

## R19. The inertness oracle (FR-031, SC-009)

**Decision.**
- **What changes in the renderer's image.** The engine changes E1 to E8 and the Texturing change T1 touch code the renderer links, so the proof is a full one. The byte oracle (`specs/060-shadow-consistency/tools/oracle.py`, the newest copy: every image, data file, hash and key; 1038 scenes when specs 034 and 058 counted them) is run against the synced baseline on macOS and Linux.
- **Byte guards**: `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`.
- **Suites**:
  - the determinism sweep at `-j2`, 1028 entries on macOS, Linux through the coordinator;
  - the everyday run (`-LE 'determinism-sweep|gi_determinism_long'`) against master's failing set;
  - `-L architecture`.
- **When.** Twice: after Phase 1 (engine changes alone, before the library exists) and at the closing validation.
- **Rules.** No reference re-captured, no threshold widened, no test disabled. A difference is a defect of the engine change, never a re-capture.
- **Copying the tool.** The oracle tool, its `excluded-scenes.txt` and its baseline records live in `specs/052-shading-runtime-library/` (`tools/`, `oracle/`; no git call, FR-031).

## R20. Linux validation

**Decision.**
- **Tree.** A per-spec tree `/home/juvenal/Projects/Development/CLI/openrender-052` on the Ubuntu 24.04 host (GCC 13, `-Werror`, LLVM 18), synced with a `tools/sync_linux.sh` copied from spec 060's that refuses any other target directory.
- **How jobs run.** Over ssh, through the remote `cpujob` at `-j2` (two vCPUs). One chain at a time.
- **What runs.**
  - Phase 0: the `nm` reading (R1), the oracle baseline, master's failing set.
  - After Phase 1: the oracle and the engine-change tests.
  - At the close: `-L rslshade`, `-L link`, `-L architecture`, `-L plugin_abi`, the everyday run, the sweep, the oracle, the no-JIT configuration (`-DOPENRENDER_ENABLE_JIT=OFF`) and `Shade_PackageConsumer`.
- **Constraint.** The symbol mechanisms differ per platform (`exports.txt` versus the version script and `--exclude-libs`), so Phase 2 is validated on Linux before Phase 3 starts, as 043 did.

## R21. Memory bound of the edit loop (SC-007, O-7)

**Finding.** The bound cannot be measured before the library exists.
- The `.rslo` route frees a description when its handle is released.
- The `.slo` route frees only with E7's JITDylib removal. Without it, LLJIT keeps every module.

**Decision.**
- **What is measured.** `Shade_EditLoopMemory` compiles (with `libRSLCompile`), loads, binds, runs and releases a changed shader 1,000 times per format.
- **The bound.** 043's rule (O-12 there): resident growth between iteration 100 and 1,000 under **4 MB**, or **twice the figure measured in Phase 3 (tasks Phase 7)** if larger. It is written per platform as `RSLS_REPEAT_GROWTH_KB` and never raised afterwards.
- **What the test can show.** The compiler's own growth (measured by 043 at about 16 MB on macOS and 32 MB on Linux per 1,000 compiles) is part of the loop. The test therefore also reports a load-only variant (pre-compiled bytes) so the library's own growth is visible.

## R22. Overlap with spec 041 (light service)

Checked against 041's plan as committed on its branch (`b91a5a69`). plan.md's "Overlap table against 041's plan" lists every shared file; the points that bear on 052's design are these.

- **The service.** `CLightService`, a Shading class. Each hider owns one per thread and installs it on its context with `setLightService()`, next to the area-light sampler; the renderer core sets the frame's `LightFrame` with `setLightFrame()`. The library has no hider, so its contexts have neither, which 041 defines as today's behaviour. 041 adds no `CRendererServices` member and steps no version.
- **The light run path.** 052 uses `iterateLights`, `CShaderInstance::illuminate`, `registerLight` and `CAttributes`' active-light list and changes none of them (R14). 041 **refactors `iterateLights`** into `beginLightRun`, `runClassicLight` and `endLightRun`, with the same statements in the same order, under its byte oracle; `iterateBoundAreaLight` and the rest are not edited. The probe and the preview scenes therefore run unchanged. If a later spec changes how a light is registered, only 052's adapter changes (FR-032a).
- **The load-time evidence.** 041 adds `CShader::lightVisibilityEvidence`: for a `.rslo` from the function names resolved in `rslo.y`, for a `.slo` from a **new** field `SLOShaderInfo::declaresVisibilityBuiltin`, which the metadata reader fills for every module (the existing `declaresTimeBuiltin` stays false for a module that has the `timeglobals` node, so 041 does not use it). E6 shares the parse body and E7 shares the metadata-to-`CShader` step with the path routes, so buffer loads get it with no further edit.
- **Sampling sites.** 041 reserves `0xFF30` to `0xFF3F`; 052 takes no site (R12).

`SC-012` ("passes unchanged after 041 lands") is a property of the test (`Shade_Lights` compares the facade with the oracle over the same engine). It does not depend on 041 and runs on master as is.
