# Contract: The Allowlist, the Residual List, and the Hand-off

## Deletions per phase (49 lines: 6 include, 43 link)

Archcheck fails both on an unlisted edge and on a stale line, so a phase deletes exactly the lines whose last reference left the object in that phase.
Counts are from `tests/architecture/allowlist.txt` at `fb1dc405`; baseline B-1 replaces them with archcheck's own.

| Phase | Cluster | Object: symbols | Lines |
|---|---|---|---|
| 2 | F, G, W | `photon.cpp`: `dispatchJob`, `raytracingFlags`; `raytracer.cpp`: `dispatchJob`, `commit`, `netClient`, `sendBucketDataChannels`, `raytracingFlags`; `reyes.cpp`: `dispatchJob`, `commit`, `netClient`, `sendBucketDataChannels` | 11 |
| 3 | D | `compositor.cpp`: `sampleDefaults`, `compChannelOrder`, `nonCompChannelOrder`, `numExtraCompChannels`, `numExtraNonCompChannels`; `raytracer.cpp`: the same five, `sampleOrder`, `numExtraChannels`; `reyes.cpp`: `sampleOrder`, `numExtraChannels`; `stochastic.cpp`: `sampleDefaults`, `nonCompChannelOrder`, `numExtraNonCompChannels` | 17 |
| 4 | E | `raytracer.cpp` and `stochastic.cpp`: `pixelFilter`, `pixelFilterMode`, `pixelFilterWidth`, `pixelFilterHeight`, `pixelFilterKernel`; `zbuffer.cpp`: `pixelFilterKernel` | 11 |
| 5 | H | `stochastic.cpp`: `tsmThreshold`, `deepShadowFile`, `deepShadowIndex`, `deepShadowMutex` | 4 |
| 6 | include | `compositor.cpp`, `occlusion.cpp`, `photon.cpp`, `pixelFilter.h`, `raytracer.cpp`, `reyes.h` -> `renderer.h` | 6 |
| | | **Total** | **49** |

(The phase numbers are those of [plan.md](../plan.md).) The `(49)` in the DB-011 block header is replaced when the block goes. At the end the allowlist file
holds its header comment and no line. `metrics-baseline.txt`: Hiders 78 references and 23 members to 0 and 0, and the TOTAL by the same amount, in Phase 6, with
the comment that explains the step (as spec 063's did).

## DOMAIN_BOUNDARIES.md

DB-011 moves from Open to Resolved with the text "spec 064, <date set in the converge commit>"; its Size line says 0 references and 0 lines; its history names
the 49 deleted lines and spec 063's 93. DB-023 (hiders compiled with the core, spec 065) is untouched; its text gains one sentence that the hiders now
reach the core through `IHiderHost` and `hiderFrameValue()`.

## The residual list (`ribvector-core-residual.txt`)

| Row | Phase 7 outcome |
|---|---|
| `rendererFileSearch.cpp`, `rendererNetwork.cpp`, `rendererMutexes.cpp` | not 064's: GitHub #289 item 1 (the bug-fix session) lands first and removes them; if it has not, they stay and 064 leaves them |
| `rendererStatics.cpp` | the compositor's reason ends with the film layout (Phase 3: `hiders/hiderHost.cpp` is compiled into `libRIBVector` and names no core symbol); removed when the sweep (B-9 re-run) names no other referencing file; otherwise its cell is narrowed to the three rows above. The three 064 reasons (compositor, `dataLoad.cpp`, `photonMap.h`) are gone in both cases |

## Files shared with other specs (conflict map)

| File | 064 | 045 (RSL 2.0 class shaders) | 073 (binary RIB) | Note |
|---|---|---|---|---|
| `src/libshader/**`, `shading.{h,cpp}`, `rendererServices.h`, the compiler | **no edit** | edits | no | the dispatcher only reads `CShadingContext::currentXBucket/currentYBucket`; no `shade()` change |
| `src/ri/render/capabilities.cpp`, `capabilities.schema.json` | **no edit** (line 187 prints the macro: 2.2.0 appears) | no | edits (`rib` object, schema 1.1.0) | the capabilities tests that pin the integrator version, if any, are 064's to touch only if they print 2.1.0 |
| `src/ri/CMakeLists.txt` | adds `render/rendererHost.cpp`, `render/rendererFilm.cpp`, `hiders/hiderHost.cpp` to `ri_sources`, and the first two to the ribVector `REMOVE_ITEM` list | possibly | adds parser sources | adjacent-line conflicts are likely: merge master when it conflicts |
| `src/ri/render/renderer.{h,cpp}`, `rendererDisplay.cpp`, `rendererJobs.cpp`, `rendererFrame.cpp`, `rendererTransport.cpp`, `rendererFiles.cpp` | edits | no | no | |
| `src/ri/parse/**`, `src/ri/output/**`, the RIB grammar | no | no | edits | |
| `tests/architecture/allowlist.txt`, `metrics-baseline.txt` | deletes lines | adds none | adds none | |
| `tests/CMakeLists.txt`, `tests/architecture/CMakeLists.txt` | new tests | new tests | new tests | add-only conflicts |
| `CLAUDE.md`, `DEVNOTES.md`, `NEWS.md`, root `CMakeLists.txt` marker | edits | edits | edits | the marker is raised by each spec's completion PR |
| `DEVNOTES_DETAILS/PLUGIN_ABI.md`, `DIRECT_INTEGRATOR.md`, `HIDER_FRAME.md`, `DOMAIN_BOUNDARIES.md` | edits | `PLUGIN_ABI.md` only if 045 adds a format row | `PLUGIN_ABI.md` only if it versions an interface | |

## The hand-off from 064

- **Spec 065** (the renderer core out of the hiders' link): `IHiderHost`, `hiderHost()` and `hiderFrameValue()` are the whole of what the hiders read from
  the core; DB-023 is then a build-layout question.
- **Spec 051** (runtime plug-ins): the hider table becomes public; `IHiderHost` is the thing to wrap in a C table. The film table is already a C17
  structure at 2.2.0.
- **Spec 050** (`pathtrace`): may fill `deepOutput` in the film an integrator receives, as a MINOR step; it appends to the sub-structs.
- **Spec 062**: unaffected.
