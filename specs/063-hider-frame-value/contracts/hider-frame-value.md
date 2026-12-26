# Contract: The Hider Frame Value

Internal to the renderer: nothing here is installed or versioned (FR-012).

## The header, `src/ri/hiders/hiderFrameValue.h`

```cpp
#include "common/algebra.h"    // vector
#include "common/containers.h" // CArray
#include "common/os.h"         // TMutex
#include "state/options.h"     // EDepthFilter, COptions::CClipPlane (Graphics State)

class CObject;
class CShaderInstance;
class CXform;

struct CHiderFrameValue {
        // The options of the frame and its raster window
        unsigned int flags;
        int numThreads, maxGridSize, maxRayDepth, shootStep, numEmitPhotons;
        int numSamples, numExtraSamples;
        int xSampleOffset, ySampleOffset;
        int xPixels, yPixels;
        float pixelLeft, pixelTop, clipMin, clipMax;
        float sampleClipLeft, sampleClipRight, sampleClipTop, sampleClipBottom;
        vector opacityThreshold, zvisibilityThreshold;
        EDepthFilter depthFilter;

        // The bucket grid
        int xBuckets, yBuckets, xBucketsMinusOne, yBucketsMinusOne;
        int bucketWidth, bucketHeight;
        float invBucketSampleWidth, invBucketSampleHeight;

        // The scene. The pointers do not change during the frame; what they point to is the renderer core's
        COptions::CClipPlane *clipPlanes;
        CObject *root;
        CXform *world;
        TMutex *hierarchyMutex;

        // Set by installHiderFrameScene(), zero and null until then
        vector worldBmin, worldBmax;
        CArray<CShaderInstance *> *allLights;
};

// The renderer core only, on the main thread, while no render thread exists
void installHiderFrameValue(const CHiderFrameValue &value); // beginFrame()
void installHiderFrameScene(const float *worldBmin, const float *worldBmax, CArray<CShaderInstance *> *allLights); // renderFrame()
void uninstallHiderFrameValue();                            // endFrame(): back to the zero value

namespace detail {
    extern CHiderFrameValue hiderFrameSlot; // written by the three functions above and by nothing else
}

// The frame's value. Never null: all zero outside a frame
inline const CHiderFrameValue &hiderFrameValue() {
    return detail::hiderFrameSlot;
}
```

- The header names no `CRenderer` member and includes no renderer-core header.
- The slot is constant-initialised to zero, so no static-initialisation order matters.
- `static_assert(std::is_trivially_copyable_v<CHiderFrameValue>)`.
- The slot is not declared `const`: it is written, and a compiler may assume that a `const` object never changes.
- `libRIBRender` and `libRIBVector` each hold their own slot, as they each hold their own `CGeometryFrame` slot. The
  vector library's slot is never installed and never read: the only reader it compiles is `CCompositor::evaluateDepth`, whose only callers,
  `raytracer.cpp` and `stochastic.cpp`, are not in that library.

## The renderer core's side, `src/ri/render/rendererFrame.{h,cpp}`

| Function | Called from | Does |
|---|---|---|
| `beginHiderFrame()` | `CRenderer::beginFrame()`, directly after `beginFrameParams(...)` | copies the 35 early members from the statics and installs them |
| `completeHiderFrame()` | `CRenderer::renderFrame()`, after the emitter resolve and before `installFrameShadingTime()` | installs the world bound and the light list, through `installHiderFrameScene()` |
| `endHiderFrame()` | `CRenderer::endFrame()`, directly after `endFrameParams()` | clears the slot |

`beginHiderFrame()` runs for a refused and for an aborted frame too. `endHiderFrame()` runs on every path of `endFrame()`.

## `SHiderFrame` (`hiderAbi.hpp`)

One field is appended last:

```cpp
const CHiderFrameValue *value; // &hiderFrameValue(), for create functions
```

`renderer.cpp:864` is its only initialiser. `hiderAbi.h` and `OR_HIDER_ABI_VERSION` (2.0.0) do not change.

## Read rules for hider code

1. Read a member of the value at its site: `hiderFrameValue().numSamples`. It is a plain load, so no local is needed.
2. Read a `FrameParams` member through a `const openrender::FrameParams &fp` bound once per function or grid, never inside a per-vertex
   or per-sample loop. A helper called in such a loop takes `fp` as a parameter.
3. Keep the expression exactly: the same operands, order, casts and number of reads (gotcha 26).
4. A `FrameParams` member is not added to the value, and a hider does not read `geometryFrame()` for a member of the value: one source
   per member (FR-003).
5. `worldBmin`, `worldBmax` and `allLights` are read only from a rendering loop.
6. `raytracingFlags` is not in the value. The two writes stay on the static for spec 064 (Q1).

## Signature changes inside `reyes.h`

| Function | Change | Callers |
|---|---|---|
| `rasterTimeStrata()` | takes `const openrender::FrameParams &fp` | `stochastic.cpp:210`, `reyes.cpp:1737` |
| `rasterCameraMotionTransform(...)` | takes `fp` as its last parameter | `reyes.cpp:1761`, `stochasticQuad.h:654-657, 940-943` |

No test calls either.
