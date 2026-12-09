# Contract: `classifyShading()` after spec 058

**Owner**: Shading (`src/libshader/shading/situation.{h,cpp}`). **Callers**: the producer `CHider::shadeSurface()` (Hiders) and the
tests. Internal: not installed, not part of `kRendererServicesVersion`'s members (the version steps because the documented meaning of
`RayType::None` narrows, [services-version.md](services-version.md)).

## Signature (unchanged)

```cpp
namespace libshader {
    ShadingClass classifyShading(const ShadingSituation &s); // pure: no state, no allocation, thread-safe
}
```

## Inputs

`ShadingSituation` as in [data-model.md](../data-model.md) section 2: `dim`, `displaceOnly`, `inShadow`, `rayDepth`,
`illuminationHook`, the three hit modes and `origin` (default `None`). There is no hider-kind input.

## Rules, in order (the first that applies decides)

| # | Condition | `rayType` | `hitMode` | `transport` | `pass` | Rows |
|---|---|---|---|---|---|---|
| 1 | `displaceOnly == 3` | `None` | `Shade` | `Radiance` | `DisplaceEstimate` | 9 |
| 2 | `displaceOnly != 0` | `None` | `Shade` | `Radiance` | `DisplaceOnly` | 8 |
| 3 | `origin` is `None` or `Displacement` | `None` | `Shade` | from the hook | `Full` | 12, 14, an undeclared batch |
| 4 | `origin == TracedRay`, hook on, `dim == SHADING_0D`, `rayDepth == 0`, not in a shadow | `Photon` | `Shade` | `Importance` | `Full` | 10 |
| 5 | in a shadow | `Shadow` | `transmissionhitmode` | from the hook | `Full` | 5, 6 |
| 6 | `origin == CameraVisibility` | `Camera` | `camerahitmode` | from the hook | `Full` | 1, 2 |
| 7 | `origin == TracedRay`, `rayDepth == 0` | `Camera` | `camerahitmode` | from the hook | `Full` | 3 |
| 8 | `origin == TracedRay`, `rayDepth >= 1` | `Secondary` | `Shade` for `SHADING_0D`, `specularhitmode` otherwise (today's code) | from the hook | `Full` | 4, 6, 7 |

"From the hook": `Importance` when `illuminationHook` is on, `Radiance` otherwise. Rule 3's `Displacement` case is reached only with
`displaceOnly == 0`, which the producer never states (asserted); it is classified as a no-ray batch rather than guessed.

## Invariants (what `ShadingContract_OriginClassification` asserts)

1. **Shape independence (SC-007, US4 AS1).** For each origin and each fixed (depth, shadow, hook, hit modes), the result for
   `SHADING_2D_GRID`, `SHADING_2D` and `SHADING_0D` is the same, except rule 4 (`TracedRay` with the hook, a photon is a 0-D emission
   point) and rule 8's hit mode (a 0-D secondary hit reads no hit mode, oddity 3). `CameraVisibility` has no exception: with the hook on
   a camera point set is `Camera` with `Importance`, never `Photon`.
2. **No hider-kind input (SC-007, US4 AS2).** `ShadingSituation` has no member that names the hider or whether it rasterises; the
   rendered matrix `ShadingContract_CameraRayType_*` shows reyes, zbuffer and raytrace giving one label for one origin.
3. **Origin dependence (SC-007, US4 AS3).** A `CameraVisibility` grid (`displaceOnly` 0) is `Camera`/`Full`; a `Displacement` grid with
   `displaceOnly` TRUE or 3 is `None`/`DisplaceOnly` or `DisplaceEstimate`.
4. **The default (FR-006).** `classifyShading(ShadingSituation{...})` with `origin` left at its default is `None`, `Shade`, `Full`, with the transport from the hook, for
   every shape, depth, shadow state, hook state and hit mode with `displaceOnly == 0`.
5. **Unchanged rows (FR-004, SC-003).** For `origin == TracedRay` and `dim` `SHADING_2D` or `SHADING_0D` (a ray hit is never a grid),
   every (depth, shadow, hook, hit modes) gives the same `ShadingClass` as the function at the starting tree with
   `rasterHider == false`; for `origin == Displacement` with `displaceOnly != 0`, the same as the starting tree's. A `TracedRay` grid is
   not compared: no producer states it, and the old function sent every grid to its grid rule (`None`) whatever the depth, which is
   the inference this spec removes (rules 7 and 8 classify it like any traced ray).
6. **The values.** `(int)RayType::None == 0` and `(int)BatchOrigin::None == 0` (`static_assert`).

## The consumers of the result (FR-007)

`CShadingContext::shade()` (`shading.cpp`) reads `g.rayType` and `g.hitMode`: `Shadow` + `Primitive` (the attribute opacity),
`Secondary` + `Primitive` (the attribute colour and opacity), and **`Camera` + `Primitive`** (the shaders run, then the opacity is the
attribute's; the observer reports `SHADEBRANCH_CAMERA_PRIMITIVE`). The test `rayType == None || rayType == Camera` exists nowhere in
`src/` (`CameraRayType_SourceScan`).
