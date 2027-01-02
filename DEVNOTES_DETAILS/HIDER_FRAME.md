# The hider frame value (spec 063)

The hiders (`src/ri/hiders/`) used to read the frame's options, its raster window, its bucket grid and its scene through 45 static
members of `CRenderer`. Spec 063 moves those reads to a per-frame immutable value, `CHiderFrameValue`
(`src/ri/hiders/hiderFrameValue.{h,cpp}`), and to `FrameParams`, the way Geometry reads its own frame value (`CGeometryFrame`,
spec 031) and the raytracer its camera (`FrameParams`, spec 028). The statics stay in `CRenderer`: the renderer core and the
other domains still read them (assumption A4 of the spec), and the value is a copy taken when the frame
begins. Spec 064 took what was left (see "The hand-off, closed" below and `DEVNOTES_DETAILS/HIDER_HOST.md`). Every image, file and hash is identical to the tree before the
spec (the byte oracle, below).

## The value

`CHiderFrameValue` is a plain aggregate in the global namespace, trivially copyable (a `static_assert`), whose zero value is the
documented default; every member has the type of the static it copies. It has 38 members, 35 early and 3 late, and 7 further
members are read from `FrameParams` (45 moved in all; `raytracingFlags` is not among them, and `numExtraSamples` is).

`hiderFrameValue()` is an inline accessor that never returns null: outside a frame it is the all-zero value. The slot behind it
(`detail::hiderFrameSlot`) is constant-initialised, so no static-initialisation order matters, is not `const` (it is written, and a
compiler may assume that a `const` object never changes) and is written by the three install functions and by nothing else.
`libRIBRender` and `libRIBVector` each hold their own slot, as they do their own `CGeometryFrame` slot; the vector library's is
never installed and never read, because the only reader it compiles, `CCompositor::evaluateDepth`, has no caller in that library
(the answer to CHK012; `validation.md`, T048).

### The early members (35), installed by `beginFrame()`

Sources are those of the starting tree (`renderer.cpp` line numbers at `f35d5193`, unless another file is named).

| Member | Type | Last written in the frame | Read by |
|---|---|---|---|
| `flags` | `unsigned int` | `beginDisplays()`, `rendererDisplay.cpp:799`; before it 488, 490, 501 | photon, raytracer, reyes, stochastic |
| `numSamples` | `int` | `beginDisplays()`, `rendererDisplay.cpp:205, 572, 731` | raytracer, reyes, stochastic, zbuffer |
| `numExtraSamples` | `int` | `beginDisplays()`, `rendererDisplay.cpp:206, 573, 732` | raytracer, reyes, stochastic |
| `depthFilter` | `EDepthFilter` | `beginDisplays()`, `rendererDisplay.cpp:924` | raytracer, stochastic |
| `pixelLeft`, `pixelTop` | `float` | 450-451 | reyes, stochastic |
| `clipMin`, `clipMax` | `float` | 216-217 | reyes, stochastic, zbuffer; `clipMax` also compositor, raytracer |
| `numThreads` | `int` | 259; 771 (set to 1 on a network server) | reyes |
| `maxGridSize` | `int` | 262 | photon, reyes, trace |
| `maxRayDepth` | `int` | 263 | trace |
| `shootStep` | `int` | 278 | raytracer |
| `numEmitPhotons` | `int` | 277 | photon |
| `xSampleOffset`, `ySampleOffset` | `int` | 684, 693 | raytracer, reyes, stochastic, zbuffer |
| `sampleClipLeft`, `sampleClipRight`, `sampleClipTop`, `sampleClipBottom` | `float` | 696-699 | reyes |
| `opacityThreshold` | `vector` (copied) | 240 | raytracer, reyes, stochastic |
| `zvisibilityThreshold` | `vector` (copied) | 241 | raytracer, stochastic |
| `xPixels`, `yPixels` | `int` | 437-438 | raytracer, reyes |
| `xBuckets`, `yBuckets` | `int` | 460-461 | raytracer, reyes, stochastic |
| `bucketWidth`, `bucketHeight` | `int` | 265-266 | raytracer, reyes, stochastic, zbuffer |
| `xBucketsMinusOne`, `yBucketsMinusOne` | `int` | 462-463 | reyes |
| `invBucketSampleWidth`, `invBucketSampleHeight` | `float` | 456-457 | reyes |
| `clipPlanes` | `COptions::CClipPlane *` | 243 | trace |
| `root` | `CObject *` | 751 | trace |
| `world` | `CXform *` | 331 | photon (constructor and destructor) |
| `hierarchyMutex` | `TMutex *` (the address) | created in `rendererMutexes.cpp` for the session | trace |

### The late members (3), installed by `renderFrame()`

| Member | Type | Final when | Read by |
|---|---|---|---|
| `worldBmin`, `worldBmax` | `vector` (copied) | the world block is read | photon, `renderingLoop()` |
| `allLights` | `CArray<CShaderInstance *> *` | the pointer is constant from `beginRenderer()` to `endRenderer()`; its contents may grow while the frame renders | photon, `renderingLoop()` |

Between the two installs the late members hold their defaults (a zero bound, a null list); no hider reads them in that time.

### The members read from `FrameParams` (7)

| Static | Field | Type there |
|---|---|---|
| `pixelXsamples`, `pixelYsamples` | `sampling.nx`, `sampling.ny` | `int`, as the statics |
| `imagePlane`, `invImagePlane` | the same names | `float`, as the statics |
| `dSampledx`, `dSampledy` | the same names | `float`, as the statics |
| `projection` | `projection` | `int`; the static is `EProjectionType` and its four uses compare it with an enumerator |

## Install and uninstall points

| Function | Called from | Does |
|---|---|---|
| `beginHiderFrame()` | `CRenderer::beginFrame()`, directly after `beginFrameParams(...)` (which is after `beginDisplays()`, the last writer of the early members) and before the first hider is built | copies the 35 early members from the statics and installs them |
| `completeHiderFrame()` | `CRenderer::renderFrame()`, after the emitter resolve and before `installFrameShadingTime()` | installs the world bound and the light list (`installHiderFrameScene()`) |
| `endHiderFrame()` | `CRenderer::endFrame()`, directly after `endFrameParams()`, on every path | clears the slot back to the zero value |

Installs run on the main thread while no render thread exists, so a reader needs no lock. `beginHiderFrame()` runs for a refused
and for an aborted frame too. The value is installed while the hiders are destroyed (their destructors read it:
`HiderFrame_Lifetime`). `SHiderFrame` (`hiderAbi.hpp`) has one new last field, `value`, the address of the value, for a `create`
function; `hiderAbi.h` and `OR_HIDER_ABI_VERSION` (2.0.0) did not change.

## Read rules for hider code

1. Read a member of the value at its site: `hiderFrameValue().numSamples`. It is a plain load, so no local is needed.
2. Read a `FrameParams` member through a `const openrender::FrameParams &fp` bound once per function or grid, never inside a
   per-vertex or per-sample loop; a helper called in such a loop takes `fp` as a parameter (`rasterTimeStrata(fp)`,
   `rasterCameraMotionTransform(..., fp)`).
3. Keep the expression exactly: the same operands, order, casts and number of reads (gotcha 26). Where `-Wbitwise-instead-of-logical`
   fires on an opacity chain of `|` (the compiler sees an inline call, not a static load), the first operand is cast, `(int)(...) | (...)`,
   which keeps the `|`.
4. A `FrameParams` member is not added to the value, and a hider does not read `geometryFrame()` for a member of the value: one
   source per member.
5. `worldBmin`, `worldBmax` and `allLights` are read only from a rendering loop.
6. `raytracingFlags` is not in the value; its two writes went to the hider host in spec 064 (`requirePrimaryVisibleRays`, `hiderHost.h`), and the hiders do not read it.

`HiderFrame_MovedNames` (`ctest -L architecture`) enforces the first two: no file of `src/ri/hiders/`, comments included, names
`CRenderer::<name>` for any of the 45 names of `tests/architecture/hider_frame_moved_names.txt`, and no file of `src/` or `tests/`
other than `hiderFrameValue.{h,cpp}` and `tests/architecture/` names `hiderFrameSlot`. Its fixture
(`tests/architecture/fixtures/hider_frame_moved/`) holds four seeded violations and two lines that must not be reported.

## Why `LightFrame` is not used for the photon hider's lights (R5)

The value carries the pointer to the live list, `CRenderer::allLights`, and the photon hider reads its length and array per job,
where it did. `LightFrame` holds only the lights bound since the previous frame ended and those active at `WorldBegin`, and it is a
copy taken when the frame is built: a later frame of the same session has a list that grew with each light, and a light created
while the frame renders (by a procedural) joins the list after the copy. A light's position in the list also seeds its photons,
so the same set in another order would change a map.

## How the spec was verified

- **The byte oracle** (`specs/063-hider-frame-value/tools/oracle.py`, a copy of spec 042's tool): renders the scene set through
  `<build>/src/orender/orender` and hashes every file a scene writes (images, depth, AOVs, photon maps, irradiance caches, deep
  shadow maps, baked textures). Cases: `t1` (`-t:1`, 1297 scenes on macOS, 1420 files), `t4` (`-t:4`, one scene per hider and
  effect and every photon and GI scene), `p2` (`-P:2`, five scenes). The baseline is the record `base`, captured from a build of the
  starting tree (`build-base`); each phase ran `--check base --skip-slow` over its hider's scenes and the other sets, with zero
  differences. The six slow `tests/direct` scenes (`tools/scenes-slow.txt`) are rendered in the converge stage. A scene whose two
  renders differ on the starting tree is left out and listed with its reason in `oracle/excluded-scenes.txt` (`tsm-mixed.rib` at `-t:4`,
  GitHub #413).
- **The timing gate** (`tools/timing.py`): the two builds are timed alternately in one session on nine scenes at `-t:1` and `-t:4`,
  and the finished tree's median must lie within the spread of the starting tree's three runs (`oracle/timing-base-macos.json`). It
  runs alone, on an idle machine (the lock free and at least 80% CPU idle in a 3 s `top` sample), never judged on a loaded one.
- **Mutation evidence** per phase: one `CRenderer::` read put back makes `Architecture_DomainBoundaries` fail with a `VIOLATION link`
  line, and makes `HiderFrame_MovedNames` fail with the file and line; undone.
- The tests of the value itself, label `hider_frame`: `HiderFrame_Default`, `HiderFrame_EqualsCore` (the 45 members equal their
  statics at the constructor, `prepareToRender()`, the loop and the destructor) and `HiderFrame_Lifetime`.

## The two approved references

The generated rasterizer header `src/ri/hiders/stochasticPrimitives.h` read `CRenderer::depthFilter` in its dispatch switch, written
by `src/precomp/precomp.cpp`. With the maintainer's approval (2026-12-21, after the one-line diffs were shown) the literal precomp
writes is now `hiderFrameValue().depthFilter`, which moved exactly two references, one line each:
`tests/precomp/reference/stochasticPrimitives.raw.h` (line 5) and the SHA-256 in `tests/direct/fixtures/stochasticPrimitives.sha256`
(`D20_HookClassicInert`), together with the tracked header (line 24). No other reference changed.

## The hand-off, closed

This section recorded what spec 063 left to spec 064; spec 064 (`DEVNOTES_DETAILS/HIDER_HOST.md`) took all of it and resolved DB-011 (`DOMAIN_BOUNDARIES.md`). At the end of this spec the allowlist
held 49 lines (6 include, 43 link) and the hiders made 78 `CRenderer::` references in 7 files (`stochastic.cpp` 29, `raytracer.cpp` 28, `reyes.cpp` 9, `compositor.cpp` 5, `photon.cpp` 5,
`zbuffer.cpp` 1, `pixelFilter.h` 1). The clusters, and where each one went:

- **D, the film's channel layout (17 link lines)**: `sampleDefaults`, `compChannelOrder`, `nonCompChannelOrder`, `sampleOrder`, `numExtraChannels`, `numExtraCompChannels`, `numExtraNonCompChannels`.
  Now `hiderFilm().layout` (an `OrFilmLayout`, integrator interface 2.2.0).
- **E, the pixel filter (11)**: `pixelFilter`, `pixelFilterMode`, `pixelFilterWidth`, `pixelFilterHeight`, `pixelFilterKernel`. Now `hiderFilm().filter` (an `OrFilmFilter`).
- **F, work dispatch and commit (5)**: `dispatchJob`, `commit`. Now `IHiderHost::nextWork` and `IHiderHost::commitBucket`.
- **G, the `-P:N` send (4)**: `netClient`, `sendBucketDataChannels`. Now the second half of `commitBucket`.
- **H, the deep-shadow output (4)**: `deepShadowFile`, `deepShadowIndex`, `deepShadowMutex`, `tsmThreshold`. Now `hiderFilm().deepOutput` (an `OrFilmDeepOutput`: `beginTile`, `endTile`, the threshold).
- **W, the two writes of `raytracingFlags` (2)**, in `photon.cpp` and `raytracer.cpp`. Now `IHiderHost::requirePrimaryVisibleRays`.

The six include lines of `renderer.h` (`compositor.cpp`, `photon.cpp`, `pixelFilter.h`, `raytracer.cpp`, `reyes.h` and `occlusion.cpp`, which named no `CRenderer` member) went in spec 064's Phase 6, with the
two reads of the constant `FILTER_MODE_PRECOMPUTED` (`COptions::FILTER_MODE_PRECOMPUTED`, its own definition) and the type `CRenderer::CJob` (3 each in `photon.cpp`, `raytracer.cpp` and `reyes.cpp`),
which no allowlist line had of their own but which the metric counted. The allowlist now holds no line and the Hiders metric is 0 references and 0 members.
