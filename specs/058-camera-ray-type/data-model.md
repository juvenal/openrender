# Data Model: The Camera Ray Type at the Source

**Spec**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Research**: [research.md](research.md)

Memory only; no persistent state, no file format, no wire format.

## 1. `libshader::BatchOrigin` (new, internal)

Declared in `src/libshader/shading/situation.h`, namespace `libshader`. Append-only vocabulary.

```cpp
enum class BatchOrigin : uint8_t {
    None = 0,          // no ray: a bare execution, the imager, an undeclared batch (the default)
    CameraVisibility,  // shaded because the camera sees the surface, with no ray of its own: a REYES or z-buffer grid or point set, a raytrace cell
    TracedRay,         // the hit of a traced ray: the raytrace hider's camera rays shaded per hit, a ray a shader spawned, a shadow or transmission ray
    Displacement       // a displacement pass: displace-only, the bound or grid-size estimate, the cell shader's layout capture
};
```

- **Traced ray** includes the camera's own rays in the raytrace hider (research R3): such a hit reaches the producer through the same
  `IRayContext::shade` as a secondary hit, and its ray depth (0) is what makes it `Camera`.
- **Camera visibility** is never stated at ray depth 1 or more, nor in a shadow ray (asserted by the producer in debug builds).
- **Displacement** is stated exactly when `displaceOnly` is non-zero (asserted by the producer in debug builds).
- It is not part of `ShaderGlobals`, `CShadeBatchReport`, `CPointKeyReport` or any services type: Shading's boundary is unchanged.

## 2. `libshader::ShadingSituation` (changed)

| Member | Before | After |
|---|---|---|
| `dim`, `displaceOnly`, `inShadow`, `rayDepth`, `illuminationHook`, `cameraHitMode`, `specularHitMode`, `transmissionHitMode` | as today | unchanged |
| `rasterHider` | the frame's hider rasterises | **removed** (research R5) |
| `origin` | (none) | `BatchOrigin origin = BatchOrigin::None;`, trailing, default member initializer |

A situation built with `{}` or declared without braces has `origin == None`, which classifies as the no-ray batch (FR-006).

## 3. `classifyShading()` (changed)

The full input-output table is the contract [contracts/classification.md](contracts/classification.md). In short: the passes from
`displaceOnly`; then `None`, `Shade`, `Full` with the transport from the hook for the no-ray origins; then photon emission (traced ray only), shadow, `CameraVisibility` -> `Camera`,
`TracedRay` -> `Camera` at depth 0, `Secondary` deeper. Its inputs no longer include the hider kind; the dimension is read only by the
photon row and by the secondary hit's hit-mode rule (a 0-D hit reads none), never to decide camera-ness (FR-005).

## 4. The producer: `CHider::shadeSurface()` (changed signature)

```cpp
void shadeSurface(CSurface *surface, int uVertices, int vVertices, EShadingDim dim, unsigned int usedParameters, int displaceOnly,
                  libshader::BatchOrigin origin);
```

The parameter has no default, so every call states its origin and the compiler finds a missing one. `shadeSurface()` copies it into
`situation.origin` and asserts, in debug builds, `(origin == Displacement) == (displaceOnly != FALSE)` and
`origin != CameraVisibility || (context.rayDepth() == 0 && !context.inShadowRay())`.

| Caller | `displaceOnly` | `origin` |
|---|---|---|
| `CHider::shade` (`hider.h`, the `IRayContext` override Geometry calls for every ray hit) | FALSE | `TracedRay` |
| `CHider::displace` (`hider.h`, the `IRayContext` override) | TRUE | `Displacement` |
| `CReyes::probe` (`reyes.h`, the `IDicer` override) | 3 | `Displacement` |
| `CCellDicer::probe` (`cellShading.cpp`) | 3 | `Displacement` |
| `CReyes::snapGrid` (`reyes.cpp`) | TRUE | `Displacement` |
| `CReyes::shadeGrid`, 0-D `Ponly` (`reyes.cpp`, shutter open and close) | TRUE | `Displacement` |
| `CReyes::shadeGrid`, 0-D full (`reyes.cpp`, shutter open and close) | FALSE | `CameraVisibility` |
| `CHider::shadeGridVertices` (`gridShading.cpp`) | its own `displaceOnly` | `displaceOnly ? Displacement : CameraVisibility` |

`shadeGridVertices()` maps its flag instead of taking a second parameter: it is documented as the one function that shades a camera
grid (REYES's grids and strata, the raytrace cells through `shadeGridStratum`) or a displacement pass of one, and mapping there keeps
`reyes.cpp`'s four grid calls and `cellShading.cpp`'s stratum call unchanged (research R11). Its comment says so. `IRayContext`,
`IDicer` and every Geometry file are unchanged.

## 5. `ShaderGlobals` and `RayType` (unchanged layout, corrected meaning)

No member, field or enumerator is added, removed or reordered; `RayType::None` stays 0 (FR-010). The meaning, as the header comment
will state it:

| `RayType` | Before (2.8.0) | After (2.9.0) |
|---|---|---|
| `None` | a rasterised grid or point, a displacement pass, the imager, a bare execution | a batch with no ray: a displacement pass, the imager, a bare execution |
| `Camera` | a raytrace camera hit shaded per hit | every batch shaded because the camera sees it, in every camera hider and on every path (grid, point set, cell, per-hit hit) |
| `Secondary`, `Shadow`, `Photon` | as today | unchanged |

## 6. `ClosureBatch::rayType` (unchanged field, uniform value)

Still copied from `ShaderGlobals::rayType` (`closureStep.cpp`); it now carries `Camera` for every camera-visible batch (FR-012).
A cell-shaded camera hit still reaches the consumer as the cell's vertices, once per (cell, time stratum), with the grid shape and the
cell's keys (spec 054); only the label changes.

## 7. The situation table after the change

| Row | Situation | Origin stated | `rayType` before | `rayType` after | Hit mode | Transport | Pass |
|---|---|---|---|---|---|---|---|
| 1 | REYES or z-buffer grid; a raytrace cell (and every REYES and cell time stratum) | camera visibility | `None` | **`Camera`** | `camerahitmode`, after the shaders | Radiance | Full |
| 2 | REYES or z-buffer points (0-D), depth 0 | camera visibility | `None` | **`Camera`** | `camerahitmode`, after the shaders | Radiance | Full |
| 3 | raytrace camera hit shaded per hit (2-D or 0-D), depth 0 | traced ray | `Camera` | `Camera` | `camerahitmode` | Radiance | Full |
| 4 | secondary hit, depth >= 1 | traced ray | `Secondary` | `Secondary` | `specularhitmode` (2-D), none (0-D) | Radiance, Importance with the hook | Full |
| 5, 6 | shadow or transmission hit | traced ray | `Shadow` | `Shadow` | `transmissionhitmode`, every dimension | Radiance, Importance with the hook | Full |
| 7 | DSO-object hit (0-D since #234) | traced ray | as rows 3 to 6 | unchanged | as rows 3 to 6 | | Full |
| 8 | displacement-only pass | displacement | `None` | `None` | `Shade` | Radiance | DisplaceOnly |
| 9 | displacement bound or grid-size estimate, the cell layout capture | displacement | `None` | `None` | `Shade` | Radiance | DisplaceEstimate |
| 10 | photon emission (reached by doubles only) | traced ray | `Photon` | `Photon` | `Shade` | Importance | Full |
| 11 | a photon hits a surface | (no shading) | | | | | |
| 12 | the imager | none (it builds no classified batch) | `None` (default) | `None` (default) | `Shade` | from the hook | Full |
| 13 | probe rays | (no shading) | | | | | |
| 14 | a bare execution | none (default) | `None` | `None` | `Shade` | from the hook | Full |

"From the hook": `Importance` when the illumination hook is on, `Radiance` otherwise; outside a photon frame the hook is off, so rows 12 and 14 are
`Radiance` in practice (contract [classification.md](contracts/classification.md), rule 3).

The volume steps (`Interior`, `Exterior`) and the `Atmosphere` run without a classification and are out of scope (spec, Assumptions).
