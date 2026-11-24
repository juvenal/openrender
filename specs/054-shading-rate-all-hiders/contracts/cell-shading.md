# Contract: camera-hit cell shading on the raytrace hider (Hiders)

**Requirements**: FR-001, FR-002, FR-010-FR-017a, FR-020, FR-021, FR-030-FR-032, FR-040, FR-060-FR-062. **Domain**: Hiders.
- New files: `src/ri/hiders/cellShading.h`, `cellShading.cpp`, `gridShading.cpp`.
- Edited: `hider.h`, `trace.cpp`, `reyes.cpp`/`reyes.h`, `raytracer.cpp`/`raytracer.h`.

It uses Geometry (`IDicer`, `CSurface::dice`, `cellMap.h`, `geometryFrame()`), Shading (`CShadingContext` through `CHider`) and Graphics
State (`frameParams()`). All of these are allowed edges. `kRendererServicesVersion` stays at its starting value, 2.6.1 (FR-062).

## 1. `CHider::shadeGridVertices` (shared by REYES and raytrace; FR-061)

```text
protected:
void shadeGridVertices(CSurface *surface, int udiv, int vdiv, float umin, float umax, float vmin, float vmax,
                       float time, unsigned int up, int displaceOnly);
```

- Writes `u = gridParam(umin, umax, udiv, i)`, `v = gridParam(vmin, vmax, vdiv, j)` and `time` for the `(udiv+1)(vdiv+1)` vertices in
  row-major order into the context's current varyings, then calls `shadeSurface(surface, udiv+1, vdiv+1, SHADING_2D_GRID, up, displaceOnly)`.
- After a full shading (`displaceOnly == FALSE`) it calls the grid-shade observer, if one is installed (data-model.md §7).
- `CReyes::shadeGrid` uses it for its four grid shadings: time 0 and 1, positions only and full. The stores and the call are the ones REYES
  makes today, so REYES's output is byte-identical (checked by the oracle and by `CellShade_ReyesByteIdentical`).

## 2. The capture dicer `CCellDicer : IDicer`

| Member | Behaviour |
|---|---|
| `rayContext()` | the owning hider (`CHider` is the `IRayContext`) |
| `drawObject(o)` | `o->attach(); o->dice(*this); o->detach();` at once, with no bucket queue |
| `drawGrid(s, udiv, vdiv, umin, umax, vmin, vmax, snap)` | appends a `CCellLeaf` to the layout being built; ignores `snap` (snaps move positions, never shading parameters) |
| `drawPoints(s, n)` | records nothing (points are never hit: #195) |
| `probe(s, u, v, dim, up)` | `shadeSurface(s, u, v, dim, up, 3)`, the same displacement estimate as `CReyes::probe` |
| `inFrustum(bmin, bmax)` | the Geometry `inFrustum(geometryFrame(), bmin, bmax)` over the frustum planes in `CGeometryFrame`, the same function `CReyes::inFrustum` calls (research R12; Q18 approved) |

- A surface's layout is built by `leaf->dice(cellDicer)` on that surface's first camera hit in the frame, inside `std::call_once`, in an
  isolated shading state (`saveShadingState()` / `restoreShadingState()`).
- A surface whose capture records no grid is marked not dicable: all of its hits fall back.

## 3. The branch in `CHider::traceGroups`

The branch is taken when `bundle == cellBundle && cellShader != nullptr && frameParams().cameraHits == CameraHitShading::Cells`:
- `cellBundle` and `cellShader` are protected `CHider` members, null by default;
- `CRaytracer` sets `cellBundle = &primaryBundle` and `cellShader` to the frame's shader;
- with the condition true, the call `object->shade(*this, numShading, rays)` becomes `cellShader->shadeHits(*this, object, numShading, rays, varying)`.

With the condition false the code path is today's, byte for byte.

`shadeHits` steps:
1. For each hit: `object->hitParameters(*ray, u, v)`, then `layout.locate(u, v, hit)`, then the time pair (data-model.md §6).
2. **Fallback hits** (not dicable, or `locate` false):
   - shaded first as one call of today's path: the rays' keys, the chunk's batch key, `pointKeysFromRays`;
   - each ray's `da` and `db` are multiplied by `object->attributes->shadingRate` for the call and restored after (FR-020);
   - their outputs (Ci, Oi, the channels) are copied to a scratch buffer;
   - `stats.numCellFallbackHits` is incremented.
3. **Cells.** Every distinct (leaf, time) a cell hit needs is ensured: an acquire load of `Ready`, else lock, re-check, `saveShadingState()`,
   `shadeGridVertices(..., time_k, flag_k, FALSE)` with the keys of data-model.md §6, a copy of Ci, Oi and the channels into the entry,
   `restoreShadingState()`, a release store of `Ready`, unlock.
4. **Write-back.** For each hit, in ray order, its Ci, Oi and channel values go into the chunk's varyings at the hit's index. A cell hit
   writes the blend over its 4 corners and 2 times; a fallback hit writes its scratch copy.
5. The caller's existing `bundle->postShade(numShading, rays, varying)` composites. Depth, opacity compositing, matte, coverage and `z` are
   the raytracer's (FR-016).

## 4. Invariants

- **One shading per grid per time per frame** (FR-012). An entry turns `Ready` once and is never evicted (Q9).
- **No dependence on the triggering ray, thread or bucket** (FR-012, FR-031). The keys are the cell rule; the irradiance cache is read-only
  within a frame and a grid is one batch (FR-040); the photon lookup is pure.
- **No deadlock.** A thread waits on an entry only from the depth-0 branch before shading. Grid shading traces only depth >= 1 rays, which
  never take the branch.
- **Secondary hits are unchanged** (FR-015). Their bundles never equal `cellBundle`.
- **Frame static for shading** (data-model.md §10). Only time index 0, at time 0 with `BEGIN_SAMPLE`, as REYES (FR-017).
- **Other frames** (research R4, R16). Time indices 0..K, K = 16. A hit blends its two bounding times. Since RQ3, REYES grids use
  the same strata through the same `shadeGridVertices` and keys (data-model.md §11): one mechanism for the camera hiders that support motion blur (zbuffer keeps time 0: RQ5).
- **Visibility** (FR-016). The intersection is unchanged (FR-004); only Ci, Oi and the channel values are replaced.
- **Architecture** (FR-060). No new `CRenderer::` reference from any hider file. The frame values come from `frameParams()`,
  `geometryFrame()` and the `CPrimaryBundle` fields `raytracer.cpp` already fills.

## 5. Frame lifetime

- `raytraceCreate` (thread 0, single-threaded in `beginFrame`) creates the frame's `CCellShader` when the hider kind is raytrace. The other
  threads' `create` share it.
- `raytraceDestroy` drops a reference, and the last one deletes it in `endFrame` after the threads are joined.
- The shader is created whatever the Option says (it costs one allocation). The branch reads the Option.
