# Contract: the light-kind interface (`lightAbi.h`, light interface 1.0.0)

Covers FR-013 and FR-022 (D7, D8, D22, spec 037's convention). The files are `src/libshader/lights/lightAbi.h` (strict C17, compiled as
both C17 and C++20, like `bxdfAbi.h`), `lightAbi.hpp` (the C++ convenience header and `OR_REGISTER_LIGHT`) and
`lightRegistry.{h,cpp}`.

## Version

```c
#define OR_LIGHT_ABI_VERSION OR_ABI_VERSION(1, 0, 0)   /* starts at 1.0.0, as the Bxdf table did */
```

The version history table lives in the header comment and is the single source of the numbers. `DEVNOTES_DETAILS/LIGHT_SERVICE.md`
quotes it, and `LightService_DocPaths` compares the two. No test reads the documentation site.

| Version | Change |
|---|---|
| 1.0.0 | Spec 041. The table (name, aliases, create, destroy, prepare, classify, sampleDirect, pdfDirect, sampleEmission, pdfEmission, evalEmission), the batch records, the measures and the statuses. Built-ins register through it (D8). It starts at 1.0.0 (maintainer, 2026-12-10). 1.x is unstable until spec 055: a breaking change steps MINOR and says so here. Moves independently of `kRendererServicesVersion`, the closure ABI and the RSL language version (D22). |

Spec 051 (run-time loading) adds an exported `orLightAbiVersion` query symbol and loads the same table. No MAJOR step is needed for it:
the table already carries `structSize` and `abiVersion`, and the host is opaque.

## Types (the final spelling, as `lightAbi.h` has it since tasks.md T028)

The block below is the shape. Where `lightAbi.h` spells more: the enumerators carry explicit values (status `OK` 0 to `NOT_WIRED` 4, class
`DELTA_POSITION` 0 to `NOT_WIRED_CLASS` 6, measure `NONE` 0 to `AREA` 3, flags 1, 2 and 4, visibility quality `EXACT` 0 and `APPROXIMATE` 1); the
parameter types are the anonymous-enum constants `OR_LIGHT_PARAM_FLOAT` (1), `_COLOR`, `_POINT`, `_VECTOR`, `_STRING` and `_HANDLE`; `OrLightInstance` and
`OrLightHost` are `OR_DECLARE_HANDLE` handles; `OrVisibilityQuality` and `OrVisibilityResult` (visibility.md) are in the same header. The header is
strict C17, is not installed until spec 051, and the C++ service structs (`OrLightHandle`, `OrDirectAnswer`, `OrEmissionAnswer`, `OrEmissionPdfs`,
`EligibleLights`) are not in it. The sizes and offsets are pinned by `LightAbi_Layout` (LP64: `OrLightPoint` 76, `OrLightRefBatch` 56,
`OrLightFrameView` 36, `OrDirectSamples` 136, `OrEmissionSamples` 80, `OrLightKindTable` 104).

```c
typedef struct OrLightInstance OrLightInstance;   /* opaque, owned by the kind */
typedef struct OrLightHost     OrLightHost;       /* opaque, owned by the host; a built-in casts it to CShadingContext */

typedef enum OrLightStatus  { OR_LIGHT_STATUS_OK, OR_LIGHT_STATUS_NO_SAMPLE, OR_LIGHT_STATUS_UNSUPPORTED, OR_LIGHT_STATUS_UNAVAILABLE,
                              OR_LIGHT_STATUS_NOT_WIRED } OrLightStatus;   /* one spelling: OR_LIGHT_STATUS_*; the class is OR_LIGHT_NOT_WIRED_CLASS */
typedef enum OrLightClass   { OR_LIGHT_DELTA_POSITION, OR_LIGHT_DELTA_DIRECTION, OR_LIGHT_AREA, OR_LIGHT_INFINITE,
                              OR_LIGHT_AMBIENT, OR_LIGHT_CONE, OR_LIGHT_NOT_WIRED_CLASS } OrLightClass;
typedef enum OrLightMeasure { OR_LIGHT_MEASURE_NONE, OR_LIGHT_MEASURE_DELTA, OR_LIGHT_MEASURE_SOLID_ANGLE, OR_LIGHT_MEASURE_AREA } OrLightMeasure;
enum { OR_LIGHT_FLAG_DELTA = 1u, OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION = 2u, OR_LIGHT_FLAG_TRACES_OWN_VISIBILITY = 4u };

#define OR_LIGHT_MAX_CHANNELS 4      /* the colour channel count a boundary array can carry (D18: Spectrum has kSpectrumChannels = 3) */
typedef struct OrLightAlias { const char *name; int deprecated; } OrLightAlias;   /* the shape of the hider and integrator registries' aliases */
typedef struct OrLightParam { const char *name; int type; int count; const void *values; } OrLightParam; /* type: OR_LIGHT_PARAM_FLOAT, _COLOR, _POINT, _VECTOR, _STRING, _HANDLE */

typedef struct OrLightPoint { float P[3], N[3], Ng[3], dPdu[3], dPdv[3]; float u, v, s, t; } OrLightPoint;

typedef struct OrLightRefBatch {
    int n;
    const float *P, *Ns, *Ng, *wo;   /* 3 floats per point; Ng and wo may be NULL */
    const float *cosAngle;           /* 1 per point, NULL: 0 */
    const float *time;               /* 1 per point: the shutter fraction */
} OrLightRefBatch;

typedef struct OrLightFrameView { float worldMin[3], worldMax[3]; uint32_t frame, seed; int numChannels; } OrLightFrameView;

/* The SoA output of a direct query: the host allocates `capacity` entries; a kind writes count[i] entries at first[i]. */
typedef struct OrDirectSamples { /* per entry */ uint8_t *status, *lightClass, *measure; uint32_t *flags; float *wi, *contribution,
    *opacity, *distance, *pdf; OrLightPoint *point; int *ordinal; int *category; float *nonDiffuse, *nonSpecular;
    /* per point */ int *first, *count; int capacity; } OrDirectSamples;

typedef struct OrEmissionSamples { uint8_t *status, *positionMeasure, *directionMeasure; uint32_t *flags; float *origin, *direction,
    *Le, *pdfPosition, *pdfDirection; OrLightPoint *point; } OrEmissionSamples;

typedef struct OrLightKindTable {
    OrTableHeader header;
    const char *name;
    const OrLightAlias *aliases;
    int numAliases;
    OrLightInstance *(*create)(int numParams, const OrLightParam *params);
    void (*destroy)(OrLightInstance *);
    void (*prepare)(OrLightInstance *, OrLightHost *, const OrLightFrameView *);
    void (*classify)(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, uint8_t *lightClass /* n */);
    void (*sampleDirect)(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const float *u /* 2 per point */, OrDirectSamples *out);
    void (*pdfDirect)(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const OrLightPoint *points, const float *wi, float *pdf, uint8_t *measure);
    void (*sampleEmission)(OrLightInstance *, OrLightHost *, int n, const float *u /* 4 per sample */, const float *time, const uint64_t *keys /* 1 per sample */, OrEmissionSamples *out);
    void (*pdfEmission)(OrLightInstance *, OrLightHost *, int n, const OrLightPoint *points, const float *dir, float *pdfPosition, float *pdfDirection, uint8_t *status);
    void (*evalEmission)(OrLightInstance *, OrLightHost *, int n, const OrLightPoint *points, const float *dir, const float *time, const uint64_t *keys, float *Le, uint8_t *status);
} OrLightKindTable;
```

## Rules

1. **Purity.** `sampleDirect`, `pdfDirect`, `sampleEmission`, `pdfEmission` and `evalEmission` are pure functions of their arguments
   and of the instance's parameters. They never draw, never count and never read a global. The analytic kinds and `mesh` give bit for
   bit the same output on any thread. `classic` and `boundarea` run shader code: their answers are functions of **the call sequence
   within a shading call** (a light's `random()` and traced rays advance the state's call-site occurrence counters), so two identical
   calls in one shading call may differ, and the same sequence of calls gives the same answers at any thread count (keyed draws,
   spec 039): a direct query in the host's current shading state, an emission query of `boundarea` in a state of its own whose draws
   are keyed by `keys`. The other kinds ignore `keys`.
2. **Agreement.** For every entry with `status OK` and `measure` other than `DELTA`, `pdfDirect` at the returned `point` and `wi`
   returns the same `pdf` and `measure`, bit for bit; it recomputes from the returned `point` and `wi`, never from the draw. For emission, `pdfEmission` and `evalEmission` at a sample's own `point` and
   `direction` return what the sample carried (FR-002, SC-005).
3. **No division hazard.**
   - `pdf = 0` exactly when `measure` is `DELTA` or `NONE`, or when `status` is not `OK`.
   - Every `NO_SAMPLE` entry has a zero `contribution`.
   - No output is NaN or infinite, except `distance`, which is +∞ by convention for `DELTA_DIRECTION` and `INFINITE`.
   - Two places where a finite answer needs a rule of its own (the Phase 4 review, `LightKind_Finite`): a `sphere` seen so far away that its cone density does not fit a float (`R/d` below about 1e-19, the pdf above `FLT_MAX`)
     answers `NO_SAMPLE` (measure `NONE`, pdf 0, zero contribution), from `sampleDirect` and `pdfDirect` alike; the density itself is computed without the cancellation of `1 - cos a` (`(1 + cos a) / (2 pi sin^2 a)`),
     so it is finite and within float rounding of the closed form down to `R/d` of 1e-12. A `spot` whose `coneangle` is above pi/2 and whose `beamdistribution` is not an integer has directions inside the cone with a negative
     cosine, where `pow` is undefined: its falloff there is 0 (status `OK`, a zero contribution).
4. **Unsupported is never zero.** A kind that cannot answer a query writes `OR_LIGHT_STATUS_UNSUPPORTED`. It never writes a zero sample that
   reads as "no light" (FR-016, US4-3). Two kinds do this:
   - `classic`: every emission entry;
   - `rsl2`: it is never created.
5. **Instances.** `create` returns null and reports exactly one diagnostic for a refused parameter list; `destroy` takes null. A parameter is refused when it is
   - **unknown** (`CODE_BADTOKEN`: unknown parameters are refused, never ignored);
   - of the **wrong type** or the **wrong count** (`CODE_RANGE`);
   - **out of range** (`CODE_RANGE`): a NaN or an infinity in any value of any kind, a sphere's `radius` below 0, a spot's `coneangle` below 0 or above pi,
     `conedeltaangle` below 0, `beamdistribution` below 0. The boundary values (`radius` 0, `coneangle` 0 and pi, `conedeltaangle` 0, `beamdistribution` 0) are
     accepted: the light then answers `NO_SAMPLE` where it cannot light.
   The message names the kind and the parameter. `LightKind_Params` pins every case.
6. **The host.** It is opaque. For the built-ins it is the calling thread's `CShadingContext`. the direct queries of `classic` and
   `boundarea` require `ref->n == currentShadingState->numVertices`, and answer `UNAVAILABLE` for every point when there is no current shading state
   (`currentShadingState == nullptr` or its `currentAttributes == nullptr`: light-service.md "Where a direct query is defined") or the count differs. The emission queries of `boundarea` have no such condition (classic-adapter.md).
7. **Preparation.** `prepare` is never called concurrently on a shared instance (light-service.md "Preparation": the core prepares
   the seam instances once on the main thread; a per-thread wrapper prepares itself). A kind whose `prepare` fails reports one
   diagnostic, classifies as `OR_LIGHT_NOT_WIRED_CLASS` and answers `OR_LIGHT_STATUS_UNAVAILABLE` to every later query: it is never
   evaluated half-prepared and is never selected. The table's layout is unchanged by this rule.

## Registry

- The names are `openrender::shading::registerLightKind`, `findLightKind`, `lightRegistry()` (a `CLightRegistry`), `kLightFamily`, `registerBuiltinLights(CLightRegistry &)` and the
  ten table getters (`pointLightTable()` ... `rsl2LightTable()`) in `lightRegistry.h`; `OR_REGISTER_LIGHT` and `orLightAddPending` are global, in `lightAbi.hpp`
  and `lightRegistry.cpp`. A refusal reports **exactly one** diagnostic and registers nothing; a newer MINOR loads with exactly one warning; the family
  is named `light` ("the light plug-in ...", from `checkPluginVersion`).
- `bool registerLightKind(const OrLightKindTable *table, const char *origin)` applies the checks in this order:
  1. null or empty name: refused;
  2. `checkPluginVersion(kLightFamily, table->header.abiVersion, origin)`: an unsupported MAJOR is refused, a newer MINOR loads with
     one warning;
  3. `checkPluginTable(...)` with the `structSize` floor at `evalEmission`;
  4. name and alias collision through `TKindNameTable`, which refuses the whole table.
- The family is `const uint32_t kSupportedMajors[] = {OR_LIGHT_ABI_VERSION}; SPluginFamily kLightFamily = {"light", "orLightAbiVersion", OR_LIGHT_ABI_VERSION, kSupportedMajors, 1, true}`
  (`supported` holds the host's full version of each supported MAJOR, as `bxdfRegistry.cpp` does it, not the bare MAJOR number).
- `const OrLightKindTable *findLightKind(const char *name)` does exact, case-sensitive lookup. An alias resolves to its table.
- `registerBuiltinLights()` registers the ten built-ins. It is reached from `lightRegistry()`'s first call, so no static registrar is
  needed.
- `OR_REGISTER_LIGHT(getter)` registers a table defined outside Shading's built-in list. The pending list is defined once, out of
  line, in `lightRegistry.cpp`.

## The built-in kinds and their parameters

All built-in parameters are in camera space. A RIB route, when one exists, will transform them; there is none in 041.

| Kind | Parameters (defaults) | Convention |
|---|---|---|
| `point` | `intensity` 1, `lightcolor` (1,1,1), `from` (0,0,0) | `Li = I c / r²`, RISpec `pointlight` |
| `spot` | `intensity`, `lightcolor`, `from` (0,0,0), `to` (0,0,1), `coneangle` radians(30), `conedeltaangle` radians(5), `beamdistribution` 2 | RISpec `spotlight`; the angles are **radians**, as in the shipped shader, the defaults radians(30) and radians(5) stored as float |
| `distant` | `intensity`, `lightcolor`, `from` (0,0,0), `to` (0,0,1) | `Li = I c` along `-(to - from)`, RISpec `distantlight` |
| `rect` | `intensity`, `lightcolor`, `P0`, `edge1`, `edge2`, `twosided` 0 | `Le = I c`; one-sided along `edge1 x edge2` |
| `sphere` | `intensity`, `lightcolor`, `center`, `radius` 1 | `Le = I c`, outward only: inside or on the sphere the whole sphere is sampled uniformly by area with `pdf = r^2/(A |cos θl|)`, finite, and the contribution is zero |
| `mesh` | `intensity`, `lightcolor`, `emitters` (handle: a bound light's identity) | `Le = I c`, one-sided along the emitter normal, through `IAreaLightSampler` reached by the host (the shading context); with no sampler or no emitting area every query answers UNAVAILABLE (classic-adapter.md "Phase 9 decisions") |
| `environment` | `intensity`, `lightcolor` | constant `Le = I c` from every direction |
| `classic` | `shader` (handle: a light `CShaderInstance *`) | the adapter (classic-adapter.md) |
| `boundarea` | `shader` (handle), `info` (the `AreaLightInfo`) | the bound light (classic-adapter.md) |
| `rsl2` | none | `create` reports `CODE_INCAPABLE` "RSL 2.0 plausible lights are not available in this build (spec 047)" and returns null |

Since tasks.md Phase 3 every built-in has its `create` (the parameters above are checked: an unknown name is `CODE_BADTOKEN`, a wrong type or count `CODE_RANGE`, each one diagnostic and a null return) and every query entry set. The queries of every kind except `rsl2` are stubs answering `OR_LIGHT_STATUS_UNSUPPORTED` until their phase (4: the six analytic kinds, 8: `classic`, 9: `mesh` and `boundarea`); the `rsl2` queries answer `OR_LIGHT_STATUS_NOT_WIRED`. Since Phase 10 the emission entries of `boundarea` and `mesh` are real too (classic-adapter.md "Emission"); `classic` emission stays `UNSUPPORTED`. The stubs and the shared parameter check are `lightKindSupport.h`.

Emission conventions (pinned by `LightKind_*_EmittedPower`):
- `rect` and `sphere` sample the position uniformly by area (`pdfPosition = 1/A`) and the direction by cosine about the emitter's normal: one-sided `pdfDirection = |d.N|/pi`;
  a two-sided `rect` picks either side with probability 1/2, so its `pdfDirection = |d.N|/(2 pi)`.
- `distant` and `environment` start on the disk of radius `R_w` perpendicular to the ray's direction, centred `R_w` behind the **centre** of the world bound
  (against the direction); `pdfPosition = 1/(pi R_w^2)`. `R_w` is half the diagonal of the bound passed to `prepare`; an empty bound (+infinity / -infinity), a bound with a NaN or an
  infinity, or an absent one gives a diagonal of 1, so `R_w = 0.5` (`libshader::solarWorld`'s rule), with finite, positive densities and finite origins.
- `point` and `spot` emit from `from` with `pdfPosition` DELTA (0) and `pdfDirection = 1/(4 pi)`; a spot sample outside the cone has `Le` 0 and status OK or `NO_SAMPLE`.

Emission support:
- `point`, `spot`, `distant`, `rect`, `sphere`, `mesh`, `environment` and `boundarea` support emission;
- `classic` answers `UNSUPPORTED`.

The estimators that `LightKind_*_EmittedPower` checks:
- point `4π I`;
- spot: the closed-form integral of the falloff over the cone;
- distant `I π R_w²`;
- rect `π I A` (one-sided; `2π I A` two-sided);
- sphere `4π² I R²`;
- environment `4π² I R_w²` (over the disk);
- mesh `π I totalArea`;
- boundarea: for `arealight.sl`, `π intensity totalArea` (photon-pass convention).
