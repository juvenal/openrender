# Contract: `shade()`'s input: `ShaderGlobals`, the point source and the producer (Shading, Hiders)

**Status**: plan-stage proposal, assuming the recommended answers to P-Q1, P-Q3, P-Q4 and P-Q5
([../research.md](../research.md) R1, R8, R9, R10).

**Requirements**: FR-018 to FR-022, FR-015; US7; SC-005, SC-008.
**Files**: new `src/libshader/shading/pointSource.h`, `src/libshader/shading/shadingProducer.h`; edited
`shaderGlobals.h`, `situation.cpp`, `shading.{h,cpp}`; Hiders: `surfacePointSource.h`, `shadingProducer.cpp`.

## `pointSource.h` (Shading-owned, header-only)

```cpp
class CAttributes;  // Graphics State (Shading may depend on it)
class CSurface;     // opaque: never dereferenced by Shading

namespace openrender::shading {
    // What shade() asks of the primitive it shades (spec 029, S-Q1 option B of the specify stage). Implemented in
    // Hiders over CSurface (CSurfacePointSource). Version: kRendererServicesVersion; introduced in 2.1.0.
    // Thread-safety: one per shading call, on the calling thread's stack. Re-enters Shading: never.
    class IPointSource {
        public:
            virtual ~IPointSource() = default;
            virtual const CAttributes *attributes() const = 0;   // the primitive's attributes, never null
            virtual uint64_t stableId() const = 0;               // spec 039's stable identity (cell keys)
            virtual const CSurface *surface() const = 0;         // opaque, for the observers' reports
            virtual unsigned int requestedParameters() const = 0; // PARAMETER_* the caller needs sampled
            // CSurface::sample(start, count, varying, locals, parameters): fills the varyings of points
            // [start, start + count); reads and may change `parameters`, as today (shading.cpp:1074-1075).
            virtual void sample(int start, int count, float **varying, float ***locals, unsigned int &parameters) const = 0;
            // CSurface::interpolate(count, varying, locals): the primitive variables into the shader locals.
            virtual void interpolate(int count, float **varying, float ***locals) const = 0;
    };
}
```

## `shadingProducer.h` (Shading-owned, header-only)

```cpp
namespace openrender::shading {
    // The target of CShadingContext's Geometry-facing forwarding entry, shade(CSurface *, ...) (P-Q1 (a)).
    // Implemented by the hider that owns the context (CHider) and installed with setProducer(). It builds the
    // point source and the batch description and calls CShadingContext::shade(const ShaderGlobals &, IPointSource &).
    // Introduced in 2.1.0. Re-enters Shading: yes, exactly once per call.
    class IShadingProducer {
        public:
            virtual ~IShadingProducer() = default;
            virtual void shadeSurface(CShadingContext &context, CSurface *surface, int uVertices, int vVertices,
                                      EShadingDim dim, unsigned int usedParameters, int displaceOnly) = 0;
    };
}
```

## `ShaderGlobals` changes (recorded in 2.1.0; breaking within 2.x, allowed before spec 055)

- `BatchShape` gains `PointSet`, appended: a 0-D point set (`SHADING_0D`: points, curves' vertices, implicit
  hits, a phony light batch). `Span` is narrowed to 2-D ray hits (`SHADING_2D`). `Grid` is `SHADING_2D_GRID`.
- The presence rules are restated per direction:
  - **input of `shade()`**: every per-batch field is set; every per-point field is absent. The per-point values
    are in the context's varyings (written by the hider or Geometry before the call: `u`, `v`, `time`, and for
    ray hits `P`, `Ng`, `I`, `du`), or are sampled by the point source inside `shade()`;
  - **a full description** (what the doubles, `ShadingContract_ShaderGlobalsDouble` and spec 049 build): the
    rules of spec 026, unchanged ("P and time always present").
- Nothing else changes; no field is removed or reordered.

## The producer's rules (`CHider::shadeSurface`, FR-019)

| Field | Value |
|---|---|
| `shape`, `gridU`, `gridV`, `numPoints` | `SHADING_2D_GRID` -> `Grid`, `gridU = u`, `gridV = v`; `SHADING_2D` -> `Span`; `SHADING_0D` -> `PointSet`; `numPoints = u * v` |
| `pass` | `displaceOnly` FALSE / TRUE / 3 -> `Full` / `DisplaceOnly` / `DisplaceEstimate` |
| `object` | `ObjectHandle{static_cast<const CObject *>(surface)}` |
| `pathDepth` | `context.rayDepth()` |
| `rayType`, `hitMode`, `transport` | `classifyShading()` of the situation built from: `dim`, `displaceOnly`, `context.inShadowRay()`, `context.rayDepth()`, `context.rendererIlluminationHook()`, the batch's origin (stated by the caller of `shadeSurface()`: camera visibility, traced ray, displacement) and the three hit-mode attributes of `surface->attributes` (after P-Q5's correction, below) |
| `shadingCellFootprint` | `attributes->shadingRate` |
| `shutterOpen`, `dtime` | from `FrameParams` (`frameParams()`, Graphics State), as spec 026's double does |

*Amended by spec 058 (2026-12-05): the inputs name the batch's origin, stated by the caller of `shadeSurface()`, in place of `rasterizes()`: the classifier no longer reads the hider kind.*

The producer calls `classifyShading()`, and `ShadingContract_Situations` (edited, T-G3) pins that function to the
situation table. `ShadingContract_ProducerSituations` is **not** circular: for each rendered scene it compares the
batch the producer fills (`rayType`, `hitMode`, `transport`, `pass`) with that scene's independent expected row,
the table written out by hand in the test, and the branch `shade()` took, both read through a test observer
(`shadeBatchObserver`, null in production, the precedent of spec 039's `pointKeyObserver`; its report, `CShadeBatchReport`, and `EShadeBranch` are declared in [shading-context.md](shading-context.md), amendment D1 of the T043 approval). It never calls
`classifyShading()` itself to compute the expectation.

## `shade(const ShaderGlobals &g, IPointSource &src)`: the branches (FR-018)

| Today (`shading.cpp`) | After |
|---|---|
| `object->attributes` (`:853`) | `src.attributes()` |
| `displaceOnly == FALSE` (`:880`), `displaceOnly == TRUE` (`:1039`), `displaceOnly & 2` (`:958`) | `g.pass == Full`, `== DisplaceOnly`, `== DisplaceEstimate` |
| `inShadow == TRUE` then `transmissionHitMode == 'p'` (`:883-898`) | `g.rayType == Shadow` then `g.hitMode == Primitive` |
| `dim == SHADING_2D && specularHitMode == 'p'` (`:912`) | `(g.rayType == Camera or Secondary) && g.hitMode == Primitive` |
| `dim == SHADING_2D_GRID && cameraHitMode == 'p'` (`:1372`) | `g.rayType == Camera && g.hitMode == Primitive` (every camera hit: grid, point set, cell, per-hit hit) |
| `currentRayDepth == 0` for the atmosphere (`:1359`) | `g.pathDepth == 0` |
| `dim` elsewhere (`:1060-1062, 1152, 1224`, `fillPointKeys`) | the shape: `Grid`/`Span`/`PointSet` |
| `object->sample(...)`, `object->interpolate(...)` | `src.sample(...)`, `src.interpolate(...)`, same arguments, same order |
| `object->stableId` (`fillPointKeys`, `:809`) | `src.stableId()` |
| `currentShadingState->currentObject = object` (`:1023`) | the three fields of the state, from the batch and the source |
| `usedParameters` argument | `src.requestedParameters()`, copied into the same local before the first use |

*Amended by spec 058 (2026-12-05): the "After" column of the camera-grid row is `g.rayType == Camera && g.hitMode == Primitive`: a grid the camera sees is `Camera`, not `None`.*

The derivative-offset construction (`:1060-1146`) and the grid du/dv (`:1148-1219`) are not touched (FR-020).
Every row of the left column is reproduced because the producer sets `hitMode` to `Shade` wherever today's code
tests no hit mode, and `rayType` as today's branches imply (the corrected situation table below).

## `classifyShading()` corrected to the code (P-Q5 (a))

`shade()` never reads the illumination hook, so the hook may decide only the transport and the emission row.
Order of the rules (`situation.cpp`): the passes (rows 8, 9); then a batch whose origin is none (the default: the imager, a bare execution; rows 12 and 14) is **no ray**: `None`, `Shade`; then:

1. **Photon emission** (for a traced ray: hook on, 0-D, depth 0, not in a shadow): `Photon`, `Shade`, `Importance` (row 10).
   Today's function applies the hook rule before every other rule, so a shadow or secondary ray traced by a light
   shader *during* emission classifies as `Photon` while `shade()` tests its hit modes.
   Photon emission does not reach this row through `shade()`: the photon hider sets its 0-D state itself and runs the light with `cLight->illuminate(...)` (`src/ri/hiders/photon.cpp` contains no `shade(` call), so emission reports no batch through `shade()` or `shadeBatchObserver`, and the `Photon` rule of `classifyShading()` (row 10) is reached only by a caller that describes such a situation to it (the test doubles and `ShadingContract_Situations`); a ray a light shader traces during emission is shaded one ray level deeper as a secondary hit with the hook on (`Secondary`, `Importance`, `hitMode` from `specularhitmode`), the row `sit_photon_emission_trace` pins.
2. **In a shadow** (`inShadow`): `Shadow`, `hitMode` from `transmissionhitmode` at **every** dimension
   (`shading.cpp:883-898` has no dimension test). Today's function returns `Shade` for 0-D (row 6's shadow case).
3. **Camera visibility** (a REYES or z-buffer grid or point set, a raytrace cell): `Camera`, `hitMode` from `camerahitmode` (rows 1 and 2).
4. **A traced ray** (a ray hit, 2-D or 0-D, at any depth, in any frame): `Camera` at depth 0, else `Secondary`;
   `hitMode` from `camerahitmode` at depth 0, from `specularhitmode` for 2-D and `Shade` for 0-D deeper (rows 3, 4, 6, 7). Today's function sends every
   non-grid batch of a raster frame to rows 1/2, so a reflection traced from a REYES grid is misclassified.

*Amended by spec 058 (2026-12-05): the old rules 3 (a grid: `None`) and 4 (a 0-D batch in a raster frame: `None`) are one rule, camera visibility, `Camera`, read from the origin the producer states; the old rule 5 is the traced ray, `Camera` at depth 0; the photon rule applies to a traced ray only; a no-ray rule is added after the passes. The sentence about today's function records spec 029's own correction and stays.*

`transport` is `Importance` whenever the hook is on (rows 2 to 5 included), `Radiance` otherwise; no branch of
`shade()` reads it.

The 026 situation table (`specs/026-shading-contract-v2/contracts/shader-globals.md`) is not edited (a merged
spec's record); 029's data model carries the corrected table, and the registry's DB-018 note points to it.
