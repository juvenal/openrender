# Contract: changes to existing code (Shading, Infra, Texturing)

Every change below is **image-neutral**: the renderer never takes the new route, or the change only adds a lock around code that already runs serially in the renderer.

How this is proved:
- the byte oracle (1038 scenes when last counted; Phase 0 records the count) against the synced baseline, on macOS and Linux;
- the determinism sweep;
- `Shaders_BytesUnchanged` and `ShaderCompilerImmutability`;
- the everyday run.

The proof runs after Phase 1, before the library exists, and again at the close (research R19). No member is added to `CRendererServices` or `ITracer`, and `kRendererServicesVersion` stays `{2, 9, 0}` (FR-032).

| ID | Domain | File(s) | Change | Renderer effect | Test |
|---|---|---|---|---|---|
| E1 | Shading | `shading.h`, `shading.cpp` | `static CRendererServices *CShadingContext::installThreadServices(CRendererServices *)` (returns the thread's previous override; `nullptr` restores the process default for the thread); `defaultServices()` returns the thread override when set, else `s_defaultServices`; `newState()` and `getServices()` read `defaultServices()` instead of `s_defaultServices` | none: the renderer never installs an override | `ShadingServices_ThreadScope` (two threads, two doubles, each state and each load-time lookup sees its own; restore on every exit; no override = process default) |
| E2 | Shading | `rslo.y` | a process-wide `std::mutex` (the parse lock) held by `parseShader` and `parseShaderBuffer` across both passes, and under it `globalArenaMutex()` (the parse is an arena user: both passes `ralloc` from `globalArena`), both as RAII guards declared before the first `arenaBegin` | none: the renderer's one `ShadingSystem` already serialises loads under `cacheMutex`; lock order `cacheMutex` → parse lock | `Loader_ConcurrentParse` (two systems, two threads, 100 loads each, equal descriptions) |
| E3 | Infra | `src/common/memory.{h,cpp}` | `std::mutex &globalArenaMutex()` (one definer, `libRIBCommon`); `CArena::init`/`tini` reference counted (the first `init` initialises, the last `tini` frees); taken by E2's parse, by `ShadingSystem::bind` step 7 (`initialise` between `arenaBegin`/`arenaEnd`), and by `texture.cpp`'s synthesis (its function-local `synthesisMutex()` returns `globalArenaMutex()`); approved as O-2; `init()`/`tini()` take their own counter lock and are defined out of line in `memory.cpp`; the library calls `init()` at session create and `tini()` when the session object is freed (nothing else initialises the arena when no renderer runs), and `globalArenaMutex`, `CArena::init` and `CArena::tini` join `tests/unit/common/owned-symbols.txt` | none on images; one more lock on load, bind and synthesis. Phase 1 reads every `init`/`tini` caller: `renderer.cpp:109/179`, the RIB writer's `ri.cpp:484/486`, `previewContext.cpp:205/217`, `dataLoad.cpp:168/144`, and the tests, several of which never call `tini` | `Common_ArenaRefcount`, `Common_ArenaLockOrder` (below) |
| E4 | Shading | `llvmJit.{h,cpp}` | per-load JITDylib support: `compileShaderFromBuffer(logicalName, bytes, len) -> CSloModule` (own JITDylib with the process-symbol generator; entry, `_init` and `.shadeops` looked up there; no name-keyed cache touched) and `releaseModule(CSloModule)` (`ExecutionSession::removeJITDylib`) | none: the renderer's `compileShader(path, name)` is unchanged | `Jit_BufferModules` (same name, two byte sets, two sessions: each runs its own code, its own DSO slots), `Jit_ReleaseModule` (1,000 load/release cycles, bounded growth) |
| E5 | Shading | `llvmJit.cpp` | `lookupInitEntry` and `getCachedMetadata` take `compileMutex_` | none (a data-race fix; the values are the same) | `Loader_ConcurrentParse`'s `.slo` half (two threads, equal results, in the normal tree). No race detector covers it, because the TSan tree forces the JIT off; the lock itself is checked by reading the code |
| E6 | Shading | `rslo.y` | `CShader *parseShaderBuffer(const char *logicalName, const void *bytes, size_t length)` through `fmemopen`; `parseShader(name, path)` and the new entry share one internal function that takes an open `FILE *` | none: `parseShader`'s behaviour is unchanged | `Loader_BufferEqualsPath` (every shipped `.rslo`: equal description field by field and equal code) |
| E7 | Shading | `sloLoader.{h,cpp}` | `CShader *parseSloShaderBuffer(const char *logicalName, const void *bytes, size_t length, CSloModule *module)` (parses once, checks the format, E4, binds the shadeop slots with `lookupDSO` under E1's override). The step that turns the module's metadata into a `CShader` (today inline in `parseSloShader`: parameters, `timeGlobals`, and, once spec 041 lands, `lightVisibilityEvidence`, copied from its new `SLOShaderInfo::declaresVisibilityBuiltin`) is moved into one internal helper that both routes call, so a field either spec adds at load lands once; returns `nullptr` with an `error()` record for every refusal; reports through `error()`, never `log_*` | none: `parseSloShader` is unchanged | `Loader_BufferEqualsPath` (`.slo` half: equal metadata, equal `Ci`/`Oi` on a grid) |
| E8 | Shading | `shadingSystem.{h,cpp}` | `bool ShadingSystem::adopt(CShader *desc)`: inserts a pre-loaded description under its name (refused if the name is present); the system owns it from then on | none: the renderer never calls it | `ShadingSystem_Adopt` (bind finds it, no backend `load` runs, destroy frees it) |
| T1 | Texturing | `textureResolver.h`, `texture.cpp` | `CTextureFileResolver::provideImage(const char *name, CProvidedImage &out) const` with a default body returning `false`; `textureLoadTexture` asks it before `textureLocate`; `buildSynthesizedPyramidFromMemory(const CImageInfo &, const void *pixels, size_t rowStride, CSynthesizedPyramid *)` shares `buildSynthesizedPyramidTyped<T>` with the file route, then `readSynthesizedTexture<T>` unchanged | none: `CSearchPathResolver` does not override it | `TextureSystem_ProvidedImage` (Texturing only: the same pixels as a PNG file and as a provided image give equal `texture()` results over a sweep of `s`, `t` and filter widths) |

## Not changed (checked)

- `rendererServices.h`, `serviceTypes.h`, `shaderGlobals.h`, `tracer.h`, `pointSource.h`: no member, field or enumerator.
- `iterateLights`, `iterateBoundAreaLight`, `CShaderInstance::illuminate`, `registerLight`: used as they are (research R14). Spec 041 refactors `iterateLights` into shared helpers with the same statements, under its byte oracle, and does not edit the other three.
- `RSLShading.h`, `RSLShadingState.h`, `RSLShading.cpp`: unchanged and uninstalled (FR-005).
- `CRendererServicesImpl` and every file under `src/ri/render`: untouched.
- `rslo.l`'s version-stamp rule: unchanged. The library checks the stamp itself before calling E6 (R8).
- The `.rslo` and `.slo` formats, `oshader`, `libRSLCompile`, `libRSLInfo`: untouched.

## Lock order (E2, E3)

| Lock | Domain | Held when it takes |
|---|---|---|
| `ShadingSystem::cacheMutex` | Shading | E2's parse lock, then the arena lock (the order is `cacheMutex`, parse lock, arena lock) |
| `CTextureSystem` `loadMutex` (the renderer's `shaderMutex`, or a session's own) | Texturing | the arena lock (synthesis) |
| the arena lock (E3) | Infra | nothing. The parse and `initialise()` may ask `getMatrix` and `getDSO`: the renderer's take no lock (`rendererServicesImpl.h` takes `shaderMutex` only in `getPhotonMap`, `getCache` and `getTexture3d`), and the library's adapter calls only the host and the shadeop scan. No bind-time init reaches a texture: the interpreter compiles the texture builtins out under `INIT_SHADING`, and the JIT's return when no context is active |

E3 records, through a test seam in `memory.cpp` (null in production), the thread that holds the arena lock. The seam sees only the arena lock, so `Common_ArenaLockOrder` (in `tests/shading_system/`, where `state_only_sources` exists) drives a parse, a bind and a texture synthesis from two threads and passes when each runs with the lock held by its own thread, the two never overlap and every run completes; the lock **order** is checked by the one-off ThreadSanitizer run (tasks T051), whose deadlock detector reports an inversion. `CScopedLock` and the renderer's locks are not edited.
