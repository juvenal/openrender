# Proposed CLAUDE.md edits for spec 052 (libRSLShade): gotcha 55 and the lines around it

Status: a draft for the maintainer. **CLAUDE.md has not been edited.** Every block below says where it goes, what it replaces (if anything) and the text. The base is this worktree's `CLAUDE.md`
(the first entry is a different copy: the main checkout's gotcha 53 reads "...Debug JIT shading is only partly validated: since #295 was fixed, ...", the worktree's reads "...is not validated: #295's asserts abort
most Debug tests."; this draft does not touch gotcha 53, so the two copies need no reconciliation for it). Gotcha 54 belongs to spec 041; if 041 merges first this gotcha stays 55, and if the numbers are taken in another order
only the number changes. The text names no page of the documentation site (CLAUDE.md is scanned by `Docs_NoSiteDependency`), no commit hash, and no GitHub number except the issue of the spec.

## 1. Repository layout (the tree under `src/libshader/`)

Insert after the `shading/` entry and before `include/`:

```
│   │   ├── shade/           libRSLShade (spec 052): the shading runtime library for a host that has no renderer. public/RSLShade.h (strict C17) and RSLShade.hpp (C++20), api/ (sessions, handles, loading,
│   │   │                    parameters, scenes, evaluation, diagnostics), adapter/ (the host-services adapter, the batch source, the texture host), probe/ (the light probe shader embedded in the library);
│   │   │                    private copies of the State and Texturing sources compiled in, hidden → libRSLShade (shared only), libRSLShade_internal (static, not installed, for the white-box tests)
```

## 2. "Library names (spec 033)" paragraph (the build section)

Append after the `libRSLCompile` sentences (it is the last sentence of the paragraph, "...and the package targets are `openRender::RSLCompile` and `RSLCompile_static`."):

```
The shading runtime library is `libRSLShade` (spec 052; it has no older name, so there are no aliases): shared only, one new target, installed as `openRender::RSLShade` with `RSLShade.h` (strict C17) and `RSLShade.hpp`
(C++20) in `OPENRENDER_PUBLIC_HEADERS`. It is Shading's second target: it links `libRSLRuntime` (the engine), `libRIBCommon` and `libRIBShadeop`, **never `libRSLInfo`**, and carries private, hidden copies of the State and
Texturing sources it needs; only the `orRsls*` functions of the header leave it (`exports.txt` on macOS, `exports.map` and `--exclude-libs` on Linux: `Shade_SymbolTable`).
```

## 3. The test list (Testing section)

Insert after the `rslcompile-package` line:

```
ctest --test-dir build -L rslshade                      # spec 052: libRSLShade (109 tests on macOS, 108 on Linux): the API, the engine parity (relative to the engine's own result), the host services, textures, lights, scenes, outputs, failures, sessions, lifetimes, handles, threads, the package and the documents (Shade_DocPaths)
ctest --test-dir build -L '^rslshade-package$'          # opt-in (configure with -DOPENRENDER_RSLSHADE_PACKAGE_TEST=ON): the package consumer from a scratch second tree with the layout opposite to the build tree's (Shade_PackageConsumerFHS)
```

and extend the `-L link` line's list of names with `Link_ShadeCompileRuntime`, `Link_ShadeRendererCoLink`, `Link_ShadeInfoMutation` (spec 052).

## 4. Gotcha 42 (`libRSLInfo` and `libRSLRuntime` are never linked into one program)

Append at the end of the gotcha:

```
   `libRSLShade` (spec 052) links `libRSLRuntime`, so it is a carrier of the `rslo` parser globals like `libRSLRuntime` itself: `Link_InfoRuntimeNotCoLinked` counts it as an owner of the runtime side and fails
   on any program or image closure that holds it beside `libRSLInfo` (`Link_ShadeInfoMutation` runs the check against a deliberately broken link line). It is a checked image of the rule, not a third owner.
```

## 5. New gotcha 55 (after gotcha 53, or after 54 if 041 has merged)

```
55. **`libRSLShade` runs the engine for a host with no renderer: 14 engine changes, per-call services, every load a buffer load, and one rule about `RiBegin` (spec 052, GitHub #92).**
   - *What it is.* `src/libshader/shade/`, the target `libRSLShade` (gotcha 42, "Library names"): a C API (`RSLShade.h`, strict C17, `orRsls*`) and a C++ wrapper over a session, a loaded shader, an instance, a scene and a
     batch. It runs the engine's own `shade()` and `illuminance` over host-supplied lights, named outputs and host services (`attribute()`, `option()`, `rendererinfo()`, named spaces, texture files and images),
     interpreter and JIT, with the engine's semantics unchanged. It offers no area lights, no rays (`trace()` and friends are a miss with one record), no GI and no closures; the reserved names are in the guide.
   - *The engine changes (E1 to E13 and T1, `contracts/engine-changes.md`).* Each is unreachable from the renderer or only adds a lock; with the library built and unused every image, file, hash and shader byte equals the starting
     tree (the byte oracle: 1144 scenes, macOS and Linux). E1: `CShadingContext::installThreadServices()` is a thread-local override that `defaultServices()`, `getServices()` and `newState()` read, so a library call runs
     with its session's services and the renderer's process default (gotcha 23) is never involved. E3: `globalArenaMutex()` (one definer, `libRIBCommon`) and a reference-counted `CArena::init`/`tini`; it is taken by the
     parse (E2), by `ShadingSystem::bind` step 7 and by the texture synthesis, and **a new user of `globalArena` in the engine must take it** (the lock order is in `engine-changes.md`). E12: `printf()`, `debug()`, the JIT's
     messages and the `.rslo` scanner's echo go through `CDiagnosticSink::engineText()`, which the library's sink takes as records and the renderer's declines, so the renderer still writes where it wrote (only the
     calling thread's sink is asked). E13: `~CSloPayload` frees `varyingSizes` (a leak per `.slo` load, in the renderer as much as in the library).
   - *Every load is a buffer load, into a `ShadingSystem` of its own.* The library reads shader bytes (`parseShaderBuffer`, `parseSloShaderBuffer`: E6, E7), never a path, loads a `.slo` into its own JITDylib
     (`compileShaderFromBuffer`, released by `removeJITDylib`: E4) and hands the description to a `ShadingSystem` that holds that one shader (`adopt`: E8), so a reload of the same name never meets gotcha 40's name-first
     cache and a destroyed shader returns its memory (SC-007: the measured figure and its bound are in the validation record). A `.slo` bound to a DSO operand binds its slots per load, under the session's services.
   - *The rule: every library session is destroyed before `RiBegin`, in every build (O-11).* The library and the renderer share `globalArena` and `stats`: `RiBegin` resets the counters and `RiEnd` checks them (a Debug
     build asserts), and the two sides use the arena without a common lock. The library cannot detect a breach; `Link_ShadeRendererCoLink` runs the legal order. A host that keeps a session, a handle or an
     instance across `RiBegin` is outside the contract.
   - *Private copies, per-image statics.* The State and Texturing sources are compiled into the library (`libRSLShade_state_obj`, `libRSLShade_texture_obj`) and hidden, so the renderer and the library each hold their
     own copy of every static of those files. The one that matters is the installed-hooks pointer of `shaderParameterHooks.cpp`: a session installs `libshader::shaderParameterHooks()` into the library's copy
     (`CAttributes::CAttributes()` calls `checkParameters()` through it). The engine's warn-once flags are process-wide atomics shared with the renderer's copy of `libRSLRuntime`, so a "once" warning reaches the first
     session only; tests compare results across sessions, never warning counts. `Common_StateOwnership` has `libRSLShade_internal` in its image list: the private copies define none of `libRIBCommon`'s symbols.
   - *Handles and failure.* A handle is 64 bits (kind, slot, generation); a stale, forged or null handle is refused with a record and never dereferenced; the generation of a slot wraps after 2^32 reuses (stated in
     the guide). A failure is a value (a status and records); `record()` never throws inside the engine. An allocation failure inside LLVM ends the process (`report_fatal_error`); `Shade_OutOfMemory` injects
     `operator new` failures, not LLVM's.
   - *What the tests prove.* `Shade_EngineParity` compares the library with the engine's own result on the same tree, so it is **relative**; only its hand-computed anchor case and the `VARIABLE_*` order checked by
     `Shade_GlobalsMirror` are independent. `Shade_Sessions`, `Shade_Concurrency` and `Shade_Determinism` show behaviour on the platforms and the thread counts they ran on (two threads, three rounds, macOS and Linux),
     never an absence of races; do not write "race-free". `Shade_Sessions` must keep 40 fingerprints and 6 differing ones **in the `.rslo` half alone** (a build with `-DOPENRENDER_ENABLE_JIT=OFF` has no `.slo`):
     grow the corpus with host-dependent probes, never lower a minimum. A no-JIT tree reports no `slo` capability and refuses a `.slo` with `OR_STATUS_UNSUPPORTED`.
   - *Packaging.* The installed package is tested from outside the tree by `Shade_PackageConsumer` (a `DESTDIR` install, never `--prefix`: gotcha 45's note on GitHub #23; the loaded-image list is asserted to name only
     DESTDIR images) and, opt-in, `Shade_PackageConsumerFHS` (the opposite layout, 333 MB of scratch and 3 GB free required). The guide is `DEVNOTES_DETAILS/SHADING_LIBRARY.md`; `Shade_DocPaths` reads it, and its
     facts come from the header and the contracts, so a changed limit fails the document until it is updated.
```

## 6. "Active Technologies" (the end of the list, before the first blank line of the 034 entry or after the 060 entry, wherever the maintainer keeps the order)

```
- C++20 and C17 (`RSLShade.h` is strict C17), CMake >=3.19, `-Werror`; no new dependencies: `libRSLShade`, the shading runtime library (a C API and a C++20 wrapper over sessions, loaded shaders, instances,
  scenes and batches, built on `libRSLRuntime` with private copies of State and Texturing, host services, interpreter and JIT), and 14 engine changes (a thread-local services override, a reference-counted arena with a
  lock, buffer loads into a JITDylib each, engine text as records) (052-shading-runtime-library)
- Storage: N/A; memory only; the byte oracle records (`specs/052-shading-runtime-library/oracle/`) are recorded files (052-shading-runtime-library)
```

## 7. "Recent Changes" (a new first entry)

```
- 052-shading-runtime-library: `libRSLShade`, the shading runtime library (GitHub #92): a host with no renderer creates a session, loads `.rslo` and `.slo` shaders from buffers, sets parameters, builds a scene of
  classic lights, evaluates a batch and reads named outputs, with its own answers to `attribute()`, `option()`, `rendererinfo()`, named spaces and textures, interpreter and JIT, several sessions at once. C API
  `RSLShade.h` 1.0.0 (strict C17) and `RSLShade.hpp`; shared only; `openRender::RSLShade`; links `libRSLRuntime`, never `libRSLInfo`; private, hidden copies of the State and Texturing sources. Fourteen engine
  changes (E1 to E13 and T1: a thread-local services override, a reference-counted arena with a lock, buffer loads into a JITDylib per `.slo`, a `ShadingSystem` that adopts a description, per-call engine text as
  records, the fix for a leak of `varyingSizes` per `.slo` load, a provided-image hook for textures), each unreachable from the renderer or a lock only: with the library built and unused every image, file, hash and shader byte
  equals the starting tree (the byte oracle, 1144 scenes, and the 3484-test everyday run and 1028-entry sweep, on macOS and Linux; the Linux everyday run keeps its one known failure). Every library session must be
  destroyed before `RiBegin` (O-11). `kRendererServicesVersion` stays 2.9.0; no allowlist line, `domain-map.txt` or `metrics-baseline.txt` change. Not offered in 1.0: area lights, rays, GI, closures. See
  `specs/052-shading-runtime-library/` and `DEVNOTES_DETAILS/SHADING_LIBRARY.md`.
```

## 8. Lines that need no change

The "Shading pipeline" diagram (the library is another caller of `ShadingSystem`, not a new stage), gotcha 41 (a group of one layer: the library builds groups through `ShaderGroupBuilder` like the renderer),
gotcha 22 (`libRIBCommon` is still the only definer of process-wide state: the private copies define none), the Build section and the layout line of `src/libshader/include/`.

## What the maintainer should check

- The number 55 against spec 041's (54) at merge time.
- Section 7's counts (3484, 1028, 1144) against the validation record at the time of the merge, because a later spec moves them.
- That the "Recent Changes" entry's last sentence ("not offered in 1.0") matches the guide's reserved-features table.
