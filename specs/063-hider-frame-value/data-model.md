# Data Model: The Hider Frame Value

Types and sources were read at `f35d5193`. `CRenderer` line numbers are of `src/ri/render/renderer.cpp` unless another file is named.

## `CHiderFrameValue`

A plain aggregate in the global namespace, like `CGeometryFrame`. It is trivially copyable (a `static_assert`) and its zero value is the
documented default. Every field has the type of the static it copies.

### Early members (first install)

| Field | Type | Last written in the frame | Read by |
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

### Late members (second install)

| Field | Type | Final when | Read by |
|---|---|---|---|
| `worldBmin`, `worldBmax` | `vector` (copied) | the world block is read (`CRenderer::render()` grows them) | photon, `renderingLoop()` |
| `allLights` | `CArray<CShaderInstance *> *` | the pointer is constant from `beginRenderer()` (134) to `endRenderer()` (164); its contents may grow while the frame renders | photon, `renderingLoop()` |

Between the two installs the late members hold their defaults: a zero bound and a null list. No hider reads them in that time.

### Members read from `FrameParams`

| Static | Field | Type there |
|---|---|---|
| `pixelXsamples`, `pixelYsamples` | `sampling.nx`, `sampling.ny` | `int`, as the statics |
| `imagePlane`, `invImagePlane` | the same names | `float`, as the statics |
| `dSampledx`, `dSampledy` | the same names | `float`, as the statics |
| `projection` | `projection` | `int`; the static is `EProjectionType`. The four uses compare it with an enumerator, so the result is the same |

`Frame_ParamsEqualCore` compares the projection, the image plane and the other lens and raster fields with their statics, but `sampling`
only with the shading contexts' configuration. The new test compares all seven with the statics.

## Counts

| | Early | Late | `FrameParams` | Total |
|---|---|---|---|---|
| Members | 35 | 3 | 7 | 45 |

The spec's inventory has 45 members. `raytracingFlags` stays (Q1) and `numExtraSamples` is added (Q2), so 45 move. The hiders name 68
members today and 23 after.

## States of the slot

```text
empty (all zero)
  -- beginFrame(), after beginFrameParams() ------------------> early    (late members at their defaults)
early
  -- renderFrame(), after the emitter resolve ----------------> complete
early or complete
  -- endFrame(), with endFrameParams(), after the hiders -----> empty
```

- A refused or aborted frame goes from early to empty: `renderFrame()` returns before the second install.
- All three transitions run on the main thread while no render thread exists.
- Nothing else writes the slot.

## `SHiderFrame`

One field is appended: `const CHiderFrameValue *value`, the address of the slot. The structure is internal and has one initialiser in
the tree (`renderer.cpp:864`).
