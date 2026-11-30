# Contract: the cell layout and the hit-to-cell mapping (Geometry, FR-063)

**Requirements**: FR-011, FR-013, FR-014, FR-063, FR-070. **Domain**: Geometry (new `src/ri/geometry/cellMap.h`, `cellMap.cpp`), plus one
virtual on `CSurface`. **Consumers**: the raytrace cell shader (Hiders) and, later, spec 042's integrator (Transport may depend on Geometry;
it may not depend on Hiders, which is why the mapping is Geometry's). **Version**: none (internal C++; see plan.md, Versioning).

## `CCellLayout`

| Member | Contract |
|---|---|
| `void add(const CCellLeaf &leaf)` | Appends one REYES grid in recording order. `leaf.udiv`, `leaf.vdiv >= 1`; the ranges are dyadic sub-ranges of [0,1]^2 that do not overlap. Single-threaded (during the build). |
| `void finish()` | Builds the dyadic lookup tree from the leaves' ranges. After it the layout is read-only and may be read by any thread without a lock; the caller publishes it (`std::call_once`). |
| `bool locate(float u, float v, CCellHit &out) const` | Fills `out` and returns true when (u, v) lies in a leaf; returns false otherwise (a node REYES culled). It is pure: the same layout and (u, v) give the same answer on every thread, run and platform. |
| `const std::vector<CCellLeaf> &leaves() const` | The recorded leaves (tests, the cell cache). |

**`locate` rules.**
1. (u, v) is clamped to [0, 1]. A NaN becomes 0.
2. The tree descent sends `u < mid` to the low half and `u >= mid` to the high half, and the same for v, at each split's midpoint
   `(min + max) * 0.5f`, the same float expression `CPatch::splitToChildren` uses.
3. Inside the leaf, `i` is the largest index in `[0, udiv-1]` with `gridParam(umin, umax, udiv, i) <= u`. `j` follows the same rule in v.
4. `s = (u - U_i) / (U_{i+1} - U_i)` and `r = (v - V_j) / (V_{j+1} - V_j)`, each clamped to [0, 1]. `U_i` and `V_j` are the `gridParam`
   values.
5. The corners are row-major `j*(udiv+1)+i`, `+1`, `+(udiv+1)` and `+(udiv+2)`. The weights are `(1-s)(1-r)`, `s(1-r)`, `(1-s)r` and `s r`.

**Interpolation (the consumer's).** `value = (x0 (1-s) + x1 s)(1-r) + (x2 (1-s) + x3 s) r`, the shape of REYES's rasterizer macros. This is
RISpec 3.2 §4.2.8's `"smooth"`. Under `ShadingInterpolation "constant"` (GitHub #204, on master) the weights become `(1, 0, 0, 0)`: the v0 corner, the grid vertex `(i, j)`, the cell's lowest-u, lowest-v corner. It is the same corner the REYES and zbuffer rasterizers use (`flatUV()`, `RASTER_CONSTANT_SHADING`).

## `CSurface::hitParameters`

```text
virtual void hitParameters(const CRay &ray, float &u, float &v) const;  // default: u = ray.u, v = ray.v
```

- Converts the parameter a ray hit reports into the domain `sample()` reads, which is the domain the surface's REYES grid vertices use.
- Overridden by `CBilinearPatch`: `u = (ray.u - uOrg) / uMult`, `v = (ray.v - vOrg) / vMult`, because its analytic intersection writes the
  mesh's global parameter (research R2, Q11).
- Any other kind found by the round-trip tests to differ gets an override and a row in research R2's table.
- The hider never tests a kind.

## Tests (contracts/tests.md)

- `CellMap_Locate`: hand-built layouts (one leaf; a 2 x 2 split; a T-junction with different divisions). Checks ties on leaf and quad edges,
  u = 1, v = 1, a NaN, a point in a culled hole, and that the weights sum to 1 within one ulp per weight.
- `CellMap_RoundTrip_<kind>` for triangle, quad, each quadric, bilinear patch (single and in a mesh with `uMult != 1`), bicubic patch, NURBS
  (untrimmed and trimmed), subdivision face and a blobby's mesh. Each test intersects rays, converts with `hitParameters`, maps, and checks
  that `sample()` at the mapped (u, v) reproduces the hit P within the kind's intersection tolerance.
- `CellMap_LayoutEqualsReyes`: for each kind, the capture's leaves (contracts/cell-shading.md) equal the grids a REYES dicer double records
  for the same surface and frame, field for field and bit for bit.
