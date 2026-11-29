# APPLIED (maintainer approval at checkpoint 2): see validation.md section 12. Kept for the record.

# Phase 2: proposed changes to approved tests and scenes (spec 054, T062; awaiting the maintainer)

Written, NOT applied. The first Linux run of the implemented tree took 29 of the 31 cellshading tests to green plus the DOF case (see validation.md
section 11); two `CellSet_*` tests stay red for reasons that lie in the tests or scenes themselves, not in the cell shader.

## 1. `CellSet_Disk`: REYES shades one grid that no camera ray can reach (test change: the set to equal is "grids with a visible sample")

Measured on Linux: reyes 81 grids, raytrace cells 80, 80 common with bit-identical vertex outputs, 1 only in reyes: surface 15033537510460411722, u [0.34375 0.375],
v [0.921875 0.9375], 10 x 9, a ring segment of the 80-unit disk that lies just outside the frame (the parametrisation puts it at radius about 6 and 124 to 135
degrees, the top-left corner region). REYES dices conservatively: a grid whose bounding box meets the frustum is shaded even when its surface is outside the
frame; the raytrace hider shades only the grids its rays land on. tasks.md T051 words the set to equal as "REYES's set of grids with a visible sample", and the
approved test compares every grid REYES shades (my deviation 2). Proposed change in `modeSet` (a third render of the same raytrace scene with `camerahits` "hits",
and a reyes-only grid is excused only when no camera hit's (u, v) of that run lies inside the grid's range; the keys of an excused grid's vertices leave the
key comparison with it; the excused count is printed). The point-key observer already sees the per-hit batches (`SHADING_2D`, depth 0), which give the hits'
parameters. Nothing is relaxed for a grid that has a camera hit: it must be in the raytrace set, with identical outputs and keys.

## 2. `CellSet_Blobby`: the scene is not frame-filling (scene change; the test is unchanged)

577 of 3072 pixels of the REYES frame are not opaque (the blobby sphere does not reach the frame corners), so the scene has a silhouette, which the set tests
exclude by construction. At the silhouette a one-triangle grid (2 x 1) is hit by a ray and not shaded by REYES (a sliver in the sample grid): 1 grid only in
raytrace, 6 differing keys. Proposed change: `gen_scenes.py` doubles the blobby field's scale (`[80 0 0 0 0 80 0 0 0 0 80 0 0 0 50 1]` in place of 40), so that
the scene fills the frame like the sphere scene does; the other 71 generated scenes are unchanged.

## 3. Already applied, within the maintainer's conditions
- `CellShade_Fallback`, depth-of-field case: the scene's lens `DepthOfField 0.5 1 5`, a 12 x 10 quad at z = 10 and `ShadingRate 0.1` (fine grids, the focus-factor relaxation off), so that lens rays of the border pixels land in grids the frustum culled. Checks unchanged. The implicit-surface case dropped its `Translate 0 0 6`: the plug-in places its sphere at z = 5 itself and the translated sphere never rendered, in per-hit mode either.
- `CellShade_Transparency` is unchanged and green: the bilinear blend in `cellShading.cpp` is written as lerps over the quad's local coordinates, so equal corner values blend to exactly that value (the weighted sum moved a constant opacity by 1.8e-7 at 60 pixels).
- Diagnostic prints only in `modeSet` and `modeTransparency` (no check changed).
