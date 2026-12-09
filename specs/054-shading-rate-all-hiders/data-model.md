# Data model: ShadingRate in Every Hider (spec 054)

All state is in memory and lives for one frame at most. Nothing persistent is added, and no file format changes. Names marked (ASK) depended on
plan questions; Q1, Q2, Q3 and Q4 were approved as recommended on 2026-11-23.

## 1. The Option value (Graphics State, Scene Interface tokens)

| Item | Where | Values | Default |
|---|---|---|---|
| `Option "shadingrate" "string camerahits"` (approved Q1) | RIB / `RiOption` | `"hits"`, `"cells"` | `"hits"` before the flip phase, `"cells"` after it |
| `COptions::cameraHits` | `state/options.h` | `CameraHitShading::Hits`, `::Cells` | as above |
| query `"shadingrate:camerahits"` | `COptions::find()` | the string | |
| `FrameParams::cameraHits` | `state/frameParams.h` (the enum is `stateVocabulary.h`'s) | copied by `beginFrameParams()` | |

- An unknown value is `CODE_RANGE` and leaves the setting unchanged. An unknown token is `CODE_BADTOKEN`.
- Reyes and zbuffer: since RQ3 the value also gates their time strata (plan.md NQ7, approved): with `"hits"` every hider keeps the starting
  tree's model; with `"cells"` reyes shades frames that are not static for shading over the shutter (§10); zbuffer ignores the strata (RQ5).
- `"hits"` is the documented legacy value for one release after the flip (FR-053).

## 2. `CameraHitShading` (Graphics State, `state/stateVocabulary.h`, global namespace, next to `EAreaLightMode`)

`enum class CameraHitShading : int { Hits = 0, Cells = 1 };` Hiders and the core read it. It is internal and has no ABI.

## 3. Cell layout (Geometry, new `geometry/cellMap.h`, `.cpp`)

The leaves a surface's REYES dicing produces, as recorded by the capture dicer (research R1).

```text
struct CCellLeaf {            // one REYES grid
    float umin, umax, vmin, vmax;   // the leaf's parametric range (dyadic, as CPatch splits it)
    int   udiv, vdiv;               // its divisions (after CPatchLayout::finalize when the surface has a layout)
    int   index;                    // position in CCellLayout::leaves (the cell cache's entry index)
};

class CCellLayout {
    std::vector<CCellLeaf> leaves;  // in the order drawGrid recorded them (deterministic: CPatch::dice's order)
    // a dyadic lookup tree over [0,1]^2 built by finish() from the leaves' ranges
    void add(const CCellLeaf &);
    void finish();                  // build the lookup; read-only afterwards
    bool locate(float u, float v, CCellHit &out) const;   // research R2
};
```

**Validation and invariants.**
- Leaves do not overlap. Their union is the surface's domain minus REYES's culled nodes.
- `udiv`, `vdiv >= 1` and `(udiv+1)(vdiv+1) <= maxGridSize`.
- Vertex parameters are `gridParam(umin, umax, udiv, i)`, the same expression REYES shades, so they are bit-identical.

## 4. Cell hit, the FR-063 mapping (Geometry, `cellMap.h`)

```text
struct CCellHit {
    int   leaf;          // CCellLeaf::index
    int   i, j;          // the quad inside the leaf
    int   corner[4];     // vertex indices in the leaf's grid, row-major (udiv+1 per row): (i,j), (i+1,j), (i,j+1), (i+1,j+1)
    float weight[4];     // (1-s)(1-r), s(1-r), (1-s)r, s r; they sum to 1 within rounding
    float s, r;          // the local coordinates the weights come from
};
```

**Rules.**
- (u, v) is in `sample()`'s domain: `CSurface::hitParameters` has already converted it.
- Ties go to the upper/right leaf and quad. u = 1 and v = 1 stay in the last leaf and quad. A NaN is treated as 0.
- `locate()` returns false when (u, v) falls in no leaf (a culled node), and the caller then shades per hit.

Time is not part of `CCellHit`. The hider adds the stratum pair and its weight (§6). The structure is internal C++ with no version (plan.md,
Versioning).

## 5. Per-frame cell shader (Hiders, new `hiders/cellShading.h`, `.cpp`)

```text
class CCellShader {                                   // one per frame, shared by every raytrace thread
    struct Entry {                                    // one (leaf, time index)
        std::mutex lock;
        std::atomic<int> state;                       // Empty -> Ready (release); readers acquire
        std::unique_ptr<float[]> data;                // (udiv+1)(vdiv+1) x (6 + E) floats: Ci, Oi, then the channels in sampleOrder
    };
    struct SurfaceCells {
        std::once_flag built;                         // the layout is built once (call_once publishes it)
        CCellLayout layout;
        bool dicable;                                 // FALSE: the capture recorded no grid (every hit falls back)
        std::vector<std::unique_ptr<Entry[]>> entries;// per leaf, numTimes entries
    };
    // surface -> SurfaceCells, sharded map with a mutex per shard (approved Q4)
    int numTimes;                                     // 1 (static frame) or K + 1 (a frame that samples motion)
    // the channel layout copied from CPrimaryBundle: numExtraChannels, sampleOrder pairs, numExtraSamples (E)
};
```

**Lifecycle.**
- Created by the first raytrace hider of a frame (thread 0's `create`, single-threaded in `beginFrame`) and shared by reference with the
  other threads.
- Destroyed with the last raytrace hider in `endFrame`, after the render threads are joined. Surfaces outlive it, because the raytrace
  hierarchy is destroyed after the hiders.

**Entry state transitions.**
- `Empty -> (lock) -> shading -> Ready (release store) -> (unlock)`. Readers test `Ready` with an acquire load first.
- There is no other transition and no eviction (FR-012; ASK Q9).

**`numTimes`.**
- 1 when the frame is static for shading (§10; NQ1, approved, replaced Q2's shutter-only test).
- `kCellTimeStrata + 1` otherwise, with `kCellTimeStrata = 16` (approved Q3). The same count applies to REYES grids (§11); zbuffer keeps time 0 (RQ5).

## 6. Time strata (Hiders)

| Time index k | Shading time `t_k` | `sample()` flag | Point keys | Batch key |
|---|---|---|---|---|
| 0 | 0 | `PARAMETER_BEGIN_SAMPLE` | the cell rule (`fillPointKeys`) | the cell rule |
| 1 .. K-1 (motion frames only) | k / K | none (interpolated at the varying time, as a ray hit) | `cellKey(id, u, v, k, frame, seed)`, set by the hider (`pointKeysFromRays`) | `mix(cellKey(id, u0, v0, k, frame, seed).full, 0xBA7C4, k)` |
| K (motion frames only) | 1 | `PARAMETER_END_SAMPLE` | `cellKey(id, u, v, K, frame, seed)` (NQ3, approved: one scheme for all 17 times; Q3a dropped) | `mix(cellKey(id, u0, v0, K, frame, seed).full, 0xBA7C4, K)` |

A hit at time `t` reads `k = min(floor(t K), K - 1)` and `f = t K - k`, and blends `x_k (1 - f) + x_{k+1} f`, REYES's lerp shape. In a static
frame it reads k = 0 alone.

## 7. Grid-shade observer (Hiders, test seam)

```text
struct CGridShadeReport { const CSurface *surface; uint64_t stableId; float umin, umax, vmin, vmax; int udiv, vdiv;
                          int timeIndex; float **varying; int hiderKind; };
void setGridShadeObserver(void (*)(const CGridShadeReport &));   // nullptr uninstalls; test programs only
```

- Called by `CHider::shadeGridVertices` after a full (non-displacement) shading, by REYES and by raytrace alike.
- Tests compare the two hiders' vertex outputs with it (SC-002) and count shading times (FR-017).
- Shading's existing point-key observer (`CPointKeyReport`) keeps reporting keys, and the rate and the cell-set tests use it.

## 8. Statistics (Infra `stats`)

`numCellGridsShaded`, `numCellFallbackHits` and `numCellLayouts`: counters printed with the existing statistics, used by SC-007 and the
fallback tests.

## 9. Line-up records (spec documents only)

`lineup.md` row:
- scene;
- tests that name it;
- hider;
- difference (8 x 8 block average);
- old threshold;
- class (`unchanged` | `within noise` | `changed`);
- reason code (contracts/lineup.md);
- action (`keep` | `re-render` | `pin hits` | `finding`).

`rerendered-references.md` row: reference, reason code, before and after difference, approval date.

## 10. Static for shading (Graphics State, new per-frame value; RQ3; NQ1 and NQ2 approved)

```text
struct FrameShadingTime {          // name fixed in tasks
    bool staticForShading;         // TRUE: every hider shades at time 0 only (the starting tree's model)
    int  numTimes;                 // 1, or kCellTimeStrata + 1 = 17
};
const FrameShadingTime &frameShadingTime();   // lock-free; default {TRUE, 1} when nothing is installed
```

- Decided once per frame by the renderer core after `WorldEnd`, before the render threads start, and uninstalled when they are joined.
- Static when the shutter is closed or motion sampling is off. Otherwise static only when the frame has:
  - no camera motion;
  - no object with `moving()`;
  - no light bound under a moving transformation (RISpec §6; the renderer reads no motion keys on `LightSource` or `Surface`);
  - no bound shader that uses `time`, `dtime` or `dPdtime`;
  - no unexpanded procedural.
- Read by reyes and raytrace (zbuffer keeps time 0: RQ5). Nothing decides it during rendering, so it does not depend on thread order.

## 11. REYES strata (Hiders; RQ3; zbuffer keeps time 0: RQ5)

- `CRasterGrid` of a non-static frame gains a per-vertex block of `15 x (6 + E)` floats: Ci, Oi and the extra samples for `t_1` .. `t_15`.
  Stages 0 and 1 keep `t_0` and `t_16` and the positions at shutter open and close (NQ5).
- Grids whose positions do not move carry `RASTER_MOVING` with equal positions in both stages (NQ4).
- The rasterizer blends strata `k = min(floor(16 jt), 15)` and `k + 1` with `f = 16 jt - k`, in REYES's lerp shape.
- zbuffer is unchanged: it shades at time 0 in every frame (RQ5; NQ6's trapezoid average is withdrawn). `CZbuffer` derives from `CReyes`, so it overrides the protected virtual `CReyes::shadesOverShutter()` to return false; the strata branch, the per-vertex block allocation (`newGrid`, `numVertexSamples`, `copySamples`) and `RASTER_MOVING` promotion all read that value.
