# Contract: `kRendererServicesVersion` 2.9.0

**File**: `src/libshader/shading/rendererServices.h` (the constant at line 188 and the history comment above it).

## The step

`kRendererServicesVersion{2, 8, 0}` becomes `{2, 9, 0}`: one MINOR step above the version at the starting tree (FR-009, ruling of
2026-12-02). The number does not depend on the merge order: spec 060 (#286) does not step the version (confirmed 2026-12-03).

No member, struct, field or enumerator changes, so no implementer or test double has to change: every one `static_assert`s MAJOR 2
only (`hider.h`, `rendererServicesImpl.h`, `tests/shading_contract/{contract_services,contract_forwarder,photon_services,
recording_tracer}.h`, `case_globals_double.cpp`).

## The history entry (to be inserted above the 2.8.0 entry)

```text
//   2.9.0  spec 058 (GitHub #267). Breaking within 2.x (allowed before spec 055, see the rule above); no member, field or enumerator
//          changed, RayType::None keeps the value 0 and ShaderGlobals' layout is unchanged:
//          Changed:  ShaderGlobals::rayType is Camera for every batch shaded because the camera sees it, in every camera hider and on
//                    every path: a REYES or z-buffer grid or point set, a raytrace cell (camerahits "cells") and a raytrace camera hit
//                    shaded per hit. It used to be None for the rasterised grids, points and cells, so a consumer had to treat None
//                    and Camera together as "a camera hit". None now means "no ray" only: a displacement pass, the imager, a bare
//                    execution. A consumer that tested None for a grid or point batch tests Camera instead; a test of
//                    rayType == None || rayType == Camera becomes rayType == Camera. The producer states each batch's origin
//                    (camera visibility, traced ray, displacement, none) to classifyShading(), an internal input; the label no longer
//                    depends on the batch's shape, the hider or the shading rate.
```

## The comment of `RayType` in `shaderGlobals.h`

Before: `// None covers a rasterised grid or point, a displacement pass, the imager and a bare execution.`

After:

```text
// Camera: every batch shaded because the camera sees it, whatever the hider and the shape (a grid, a point set, a cell, a per-hit
// hit; 2.9.0). None: a batch with no ray only (a displacement pass, the imager, a bare execution). Secondary: a hit at ray depth 1 or
// more; Shadow: a shadow or transmission hit; Photon: photon emission.
```

## Documents that quote the version

`CLAUDE.md` gotcha 28 (the sentence list "It is 2.8.0 since GitHub #285 ..." gains "It is 2.9.0 since spec 058 (a MINOR step that is
breaking within 2.x: ...)"), `NEWS.md` (the entry for the change). `DEVNOTES_DETAILS/HIDER_PARITY.md` quotes 2.7.0 as #278's version
and stays.
