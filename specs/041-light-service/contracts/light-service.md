# Contract: the light service (`CLightService`), the frame, and the seam

Covers FR-001 to FR-008, FR-023, FR-025 and FR-027.

The files are `src/libshader/lights/lightService.{h,cpp}`, `lightFrame.h`, `lightSeam.{h,cpp}` and `lightKeys.h`. The setters are in
`CShadingContext` (`shading.h`).

## Installation (FR-023)

```cpp
// shading.h, next to setAreaLightSampler()
void setLightService(openrender::shading::CLightService *service);   // CHider's constructor; nullptr: none (doubles, the imager)
openrender::shading::CLightService *lightService() const;
void setLightFrame(const openrender::shading::LightFrame *frame);     // the renderer core, per frame (as setClosureFrame)
const openrender::shading::LightFrame *lightFrame() const;
```

- `CHider` holds `openrender::shading::CLightService lightService{context}` and installs it in its constructor, next to
  `setTracer(this)`, `setIrradianceSampler(...)` and `setAreaLightSampler(this)`. Every hider gets it the same way: there is no
  hider-specific code.
- `kRendererServicesVersion` stays 2.9.0. Neither `CRendererServices` nor `ITracer` gains a member, and `IAreaLightSampler` is unchanged.
- The service draws, writes and allocates nothing until a consumer calls it. A frame with no consumer is byte-identical (FR-026).
- **Threading** (A5): the service is called by the thread that owns its context, inside or outside a shading call. It re-enters
  Shading only for the `classic` and `boundarea` kinds: a direct query in that thread's current shading state, a bound light's emission
  query in a 0-D state of its own, restored on every exit.
- **Where a direct query is defined.** The `classic` and `boundarea` direct queries (and `referenceFromState`, `eligibleLights` over
  the attributes' lights) are defined **inside a shading call only**: they read the current shading state, whose `currentAttributes`
  is set by `setShadedObject()` for the length of `shade()` and restored by `shade()` on every path (`shading.cpp:1313` and `:1701`;
  `shade()` has no early return between them). **"No state" is `currentShadingState == nullptr` or `currentAttributes == nullptr`**:
  the second is a reliable signal because `shade()` restores the previous value on exit (a fresh state starts at `nullptr`,
  `newState()`), so a hider's rendering loop between shading calls sees `nullptr`, not a stale pointer. With no state the eligible
  set is the seam lights only, a `classic`/`boundarea` direct query answers `UNAVAILABLE`, and the analytic and `mesh` kinds answer
  as usual. A test of this rule runs on a hider-owned context after a `shade()` call (`LightService_Eligibility_NoState`).
- **Repeatability** (spec 039). The analytic and `mesh` kinds are pure: the same inputs give the same bits at any time and on any
  thread. `classic` and `boundarea` direct queries are functions of **the call sequence within a shading call**: a light shader's
  `random()` and traced rays advance the call-site occurrence counters of the state, so two identical calls in one shading call may
  differ. What is guaranteed is the same sequence of calls giving the same answers at any thread count (SC-006).

## The API (batched)

A direct answer is valid until the shading call ends. An emission answer lives in the service's own buffers and is valid until the next
emission query on the same service, so it can be asked for outside a shading call.

```cpp
namespace openrender::shading {
class CLightService {
public:
    explicit CLightService(CShadingContext &owner);

    // A reference batch from the current state: P and N of every vertex (numVertices: VARIABLE_P and VARIABLE_N, the state's own arrays, set before
    // any light runs), cosAngle = cos(angle) as illuminance(P, N, angle) (a buffer of the service, overwritten by the next referenceFromState()),
    // time = the shutter fractions (0..1: ss->shutterFraction; 0 for a state that has none), keys = the point keys. Call it inside a shading call;
    // nullopt when the context has no shading state.
    std::optional<OrLightRefBatch> referenceFromState(float angle);

    // The eligible lights (FR-008): the current attributes' lightSources in RIB order, filtered by `category` (illuminance's saveCat: 0 every light, positive the
    // lights in that category, negative those outside it; the rule iterateLights applies, libshader::lightMatchesCategory) and the bound-light self-skip, then
    // the frame's seam lights. Each with its handle, key and class at that batch (classes per point for classic). The category is an ARGUMENT, not a field of
    // the batch (the batch is the C struct of the ABI, and a reference to a buffer that is reused between shading calls cannot carry it).
    EligibleLights eligibleLights(const OrLightRefBatch &ref, int category = 0);

    // Selection: uniform over the sampleable eligible lights, or by `weights` (one per eligible light, >= 0) when given.
    // u: one number per point. Out: the handle and pdfSelect per point (NO_SAMPLE when nothing is sampleable or all weights are 0).
    void selectLight(const OrLightRefBatch &ref, const EligibleLights &, const float *u, const float *weights, OrLightHandle *light, float *pdfSelect);

    // One light at every point of the batch: u is 2 numbers per point (ignored by delta and classic kinds).
    OrDirectAnswer sampleLight(const OrLightRefBatch &ref, const EligibleLights &, OrLightHandle light, const float *u);

    // sampleDirect(ref, u) == selectLight(u[2]) then sampleLight(u[0], u[1]) per point (u: 3 numbers per point). Pure.
    OrDirectAnswer sampleDirect(const OrLightRefBatch &ref, const EligibleLights &, const float *u, const float *weights = nullptr);

    // The density sampleDirect would have drawn a given (light, point on it, wi) with, per point: pdf and measure (pdfSelect separately: it is the
    // UNIFORM selection's, 1 / m for a sampleable light and 0 otherwise; a consumer that passed weights to sampleDirect computes its own from them).
    void pdfDirect(const OrLightRefBatch &ref, const EligibleLights &, const OrLightHandle *light, const OrLightPoint *points, const float *wi,
                   float *pdf, uint8_t *measure, float *pdfSelect);

    // Visibility (visibility.md)
    void visibility(const OrLightRefBatch &ref, const OrDirectAnswer &, OrVisibilityQuality quality, OrVisibilityResult *out);

    // Emission (frame-wide; needs a LightFrame), inside a shading call or outside: u is 4 numbers per sample, time 1, keys 1
    // (the subpath roots, sampling-keys.md). Any n.
    OrEmissionAnswer sampleEmission(int n, const float *u, const float *time, const uint64_t *keys);
    void pdfEmission(int n, const OrLightHandle *light, const OrLightPoint *points, const float *dir, OrEmissionPdfs *out);
    void evalEmission(int n, const OrLightHandle *light, const OrLightPoint *points, const float *dir, const float *time, const uint64_t *keys, float *Le, uint8_t *status);
};
}
```

### The types the API names (written by the Phase 5 tests, `serviceTestSupport.h`)

```cpp
namespace openrender::shading {
struct OrLightHandle  { int index = -1; const OrLightKindTable *kind = nullptr; };   // index into the eligible list, or LightFrame::lights then the seam lights; kind null = no light
struct EligibleLight  { OrLightHandle handle; uint64_t key; uint8_t lightClass; bool seam; };   // lightClass: OrLightClass of the batch's point 0 (a classic light's per-point classes: classic-adapter.md)
struct EligibleLights { std::vector<EligibleLight> lights; };                     // in order: the attributes' lights, then the seam lights; the not-sampleable ones are listed too

**An `EligibleLights` is valid only for the reference batch it was made for** (decided with the Phase 9 tests, 2026-12-11). `eligibleLights(ref)` runs each classic light once over `ref` and
keeps the run in the list (classic-adapter.md "Phase 8 decisions"); the class of a light in the list is the class it has at that batch. So a list is not a handle on the light: it is a
property of `ref`. The rule is **detection by value**, not a warning to callers: a list that holds a stored run also holds a 64-bit fingerprint of the inputs the run depended on (`n`, and
the values of `P`, `Ns`, `cosAngle` and `time`, a NULL `Ns`, `cosAngle` or `time` hashed as the buffer of zeros the run treats it as, so NULL and an explicit zero buffer are the same batch; `Ng` and `wo` are not inputs of a classic run), and `sampleLight` and `sampleDirect` given a batch whose fingerprint
differs answer **UNAVAILABLE at every point** (status UNAVAILABLE, measure NONE, pdf 0, a zero contribution) rather than a sample of another batch. A copy of the batch with the same
values in other buffers is the same batch. A list with no stored run (seam and bound lights only) is not checked: its answers are recomputed on every call, and its classes are those of
the batch it was made for. `LightService_EligibleLights_OtherBatch` pins it.
struct OrDirectAnswer {                                                           // SoA, indexable like OrDirectSamples; a test reads numPoints, first[p], count[p] and the entry arrays
    int numPoints; /* per point: */ first, count; /* per entry: */ status, lightClass, measure, flags, light (OrLightHandle), wi, contribution, opacity, distance, pdf, pdfSelect, point, ordinal, category, nonDiffuse, nonSpecular;
};
struct OrEmissionAnswer { int n; status, positionMeasure, directionMeasure, flags, light, origin, direction, Le, pdfPosition, pdfDirection, pdfSelect, point; };   // per sample
struct OrEmissionPdfs   { float *pdfPosition, *pdfDirection; uint8_t *positionMeasure, *directionMeasure, *status; };                                         // caller's arrays, one entry per sample
struct LightFrame { const CShaderInstance *const *lights; int numLights; const CAttributes *worldAttributes; float worldMin[3], worldMax[3]; const SeamLight *seamLights; int numSeamLights; uint32_t frame, seed; };
}
```

The arrays of an answer are indexed by entry (`first[p] + j`); how they are stored (the calling thread's arena, as the text above says, or vectors the answer owns) is the implementation's. Rules the Phase 5 tests pin beyond the text above:
- `selectLight` with no sampleable light, or with every sampleable weight 0, returns `OrLightHandle{-1, nullptr}` and `pdfSelect` 0, and `sampleDirect` then answers `NO_SAMPLE` (measure `NONE`, pdf 0, zero contribution, `pdfSelect` 0).
- `sampleLight` on a handle that is not sampleable (`AMBIENT`, `CONE`) answers a status other than `OK` and never calls the kind; on a seam light whose instance is null (the `rsl2` slot) it answers `NOT_WIRED` with the handle's own kind and substitutes no other.
- With **no shading state** (`currentShadingState == nullptr` or its `currentAttributes == nullptr`) a direct query of a `classic` or `boundarea` light answers `UNAVAILABLE` (measure `NONE`, pdf 0, zero contribution) before the kind is called.
- `sampleDirect`'s `u` is three numbers per point: `u[3p]` and `u[3p+1]` go to the chosen kind (as its two numbers), `u[3p+2]` selects; the chosen light's `pdfSelect` is its own field and `pdf` is the kind's own.
- Selection by weights uses one weight per **eligible** light; a weight on a light that is not sampleable is ignored; the CDF runs over the sampleable lights in eligible order, `pdfSelect = w / sum w`.
- The seam's lights reach a context only through `LightFrame::seamLights` (the core copies the provider's list into the frame when it builds it); the service reads nothing from the provider.

The keyed helpers (`lightKeys.h`, header-inline, pure, `openrender::shading::lightkeys`) turn identities into the numbers the pure entries take
(sampling-keys.md): `selectDraw(backend, point, j, n, depth)`, `lightDraw(backend, point, lightKey, j, n, depth)` and
`subpathDraws(backend, frame, seed, index, lightKey)`, with `subpathRoot` and `lightKey32`.

## Measures (the table `LIGHT_SERVICE.md` quotes; FR-004)

| Field | Measure | Unit | Notes |
|---|---|---|---|
| `wi` | direction | unit vector | from the reference point toward the light; camera space |
| `distance` | length | camera-space units | +∞ for `DELTA_DIRECTION` and `INFINITE` |
| `contribution`, area C++ kinds | radiance | W m⁻² sr⁻¹ | `Le`, with no cosine and no 1/r² |
| `contribution`, delta C++ kinds | irradiance-carrying | `I/r²` (point, spot) or `E` (distant) | RISpec standard-shader forms; the receiver applies its own cosine |
| `contribution`, `classic` | the light's `Cl` | as the shader computes it | exactly what `illuminance` reads |
| `contribution`, `boundarea` | the light's `Cl` | as the shader computes it | **includes** the emitter cosine and 1/r² (`GEOMETRY_IN_CONTRIBUTION`, C-1) |
| `pdf`, `measure SOLID_ANGLE` | direction density | sr⁻¹ | `rect`, `sphere`, `mesh`, `environment` |
| `pdf`, `measure AREA` | position density | (camera unit)⁻² | `boundarea` only: `1 / totalArea`; no solid-angle density is given (C-1; MIS is spec 042's) |
| `pdf`, `measure DELTA` | none | 0 | never divide by it; the estimator for a delta light divides by `pdfSelect` only |
| `pdfSelect` | probability | 1 | never folded into `pdf` |
| emission `pdfPosition` | area density, or `DELTA` | (camera unit)⁻² | `DELTA` for point and spot |
| emission `pdfDirection` | solid-angle density, or `DELTA` | sr⁻¹ | `DELTA` for distant |
| emission `Le` | radiance (area kinds), intensity (point, spot), irradiance (distant), the shader's `Cl` at unit distance (`boundarea`) | | `boundarea` carries the emitter cosine (`GEOMETRY_IN_CONTRIBUTION`) |

**Conventions that need a sentence.**
- `sphere` emits **outward only** (A4). From inside or on the sphere the whole sphere is sampled uniformly by area with `pdf = r^2/(A |cos θl|)`, finite, and the contribution is zero (research R4).
- `pdfDirect` **recomputes from the sample's returned floats** (`lightPoint`, `wi`), never from the draw `u`, with the same one
  `pdf()` function `sampleDirect` calls (so the two agree bit for bit).
- The world bound an emission start from `distant` or `environment` needs is read as `libshader::solarWorld()` reads it
  (`solarCone.h`): an absent, empty or non-finite bound gives a diagonal of 1, so `R_w = diagonal / 2` is always finite and positive.

**Emission estimators** (what `LightKind_*_EmittedPower` and `LightBound_EmittedPower` compute, one per kind): with
`w = |dot(direction, N)|` for the area kinds and `w = 1` for the others, and a `DELTA` density counted as 1,

```
power = mean over samples of  Le * w / (pdfPosition * pdfDirection * pdfSelect)
```

| Kind | Estimator terms | Closed form |
|---|---|---|
| `point` | `I`, `pdfPosition` DELTA, `pdfDirection = 1/(4π)` | `4π I` |
| `spot` | `I falloff(dir)`, `pdfPosition` DELTA, `pdfDirection` uniform sphere | the falloff integral of light-abi.md |
| `distant` | `E`, `pdfPosition = 1/(π R_w²)`, `pdfDirection` DELTA | `E π R_w²` |
| `rect`, `mesh`, `boundarea` | `Le w`, `pdfPosition = 1/A`, `pdfDirection = w/π` (cosine; two-sided `rect`: `w/(2π)`; `1/(2π)` uniform and `Le` = `Cl` at unit distance for `boundarea`) | `π I A` (one-sided; two-sided `2π I A`; `boundarea`: `π intensity totalArea`) |
| `sphere` | `Le w`, `pdfPosition = 1/(4π R²)`, `pdfDirection = w/π` | `4π² I R²` |
| `environment` | `Le`, `pdfPosition = 1/(π R_w²)`, `pdfDirection = 1/(4π)` | `4π² I R_w²` |

**The consumer's estimators** (documented, not computed here; A6):
- Non-delta: `f · contribution · V · |cos θ| / (pdf · pdfSelect)`.
- Delta: `f · contribution · V · |cos θ| / pdfSelect`.
- `boundarea`: `f · contribution · V · |cos θ| / (pdf · pdfSelect)`, with **no** second `cos θl / r²`.

## Eligibility and selection (FR-008)

- **Order.** The current shading state's `currentAttributes->lightSources` in RIB order, filtered by the `category` argument of `eligibleLights` by **the
  one function `iterateLights` also calls** (`libshader::lightMatchesCategory(light, saveCat)`, `src/libshader/shading/lightCategory.h`,
  the statements of `iterateLights`' `validLight` block moved unchanged in tasks.md Phase 6: no second copy of the rule), then the
  seam lights in their order. With no current state (above) the order is the seam lights only.
- **Excluded lights.**
  - A light switched off by `Illuminate`: it is not in `lightSources`.
  - A light outside the category.
  - A bound light whose emitter set contains the receiver (`receiver->areaLight == light`).
  - A bound light whose controls resolve to `off` or that has no emitting area (the rules of `iterateBoundAreaLight`).
- **Classification.** A light whose `areaLight()` answer says `bound` is `boundarea`. A light with `SHADERFLAGS_NONAMBIENT` is
  `classic`, and its class per point comes from the entries it leaves (classic-adapter.md). A light without that flag is `AMBIENT`.
- **Sampleable lights.** Every class except `AMBIENT`, `CONE` and `NOT_WIRED`. A `classic` light is classified by running it once
  (the run its sample reuses). Uniform selection is over the m sampleable lights: `pdfSelect = 1/m`, index
  `min(floor(u * m), m - 1)`.
- **Weights.** Given one per eligible light, a weight on a non-sampleable light is ignored. With Σw over the sampleable lights > 0,
  selection is by CDF and `pdfSelect = w/Σw`; otherwise `NO_SAMPLE`.
- **Emission set.** `LightFrame::lights` followed by its seam lights. Selection is uniform over those that support emission, and
  `pdfSelect = 1/m_e`. A `classic` light is not counted, nor is a bound light whose controls are `off` or that has no emitting area,
  which the photon pass skips too.

## `LightFrame` (per frame)

- **Who builds it.** The renderer core, in `renderFrame()`, on the main thread, after the world block is read and before the render
  threads start.
- **`lights`.** `CRenderer::allLights[frameLightsMark .. numItems)`. The mark is the count recorded by the previous frame's
  `endFrame()`, which runs on every path including a refused or aborted frame, and 0 at `beginRenderer()`. **Plus** the lights already
  active at the frame's `WorldBegin` (`frameActiveLights`, taken in `beginFrame()`), so that a light declared before the first
  `FrameBegin` is in every frame it is active in. One walk of `allLights` in binding order takes both, so each light is listed once.
- **Other fields.** The world bound in camera space, the attributes at `WorldBegin` (`worldAttributes`, counted), the sampling `frame` and `seed`, and the seam lights from the provider (if one
  is set).
- **Where it is set.** In `renderFrame()`, on the main thread, near `installFrameShadingTime()` and the `prepareToRender()` loop
  (`renderer.cpp`, after the world block is read), on every context. It is **not** set where `setClosureFrame()` is (inside
  `beginFrame()`): the world block, and so the frame's lights, is not read then.
- **Lifetime.** Released in `endFrame()`. A frame refused or aborted by the transport pair check (gotcha 38) builds none.
  `frameActiveLights` is a raw, non-owning list (`allLights` owns the instances until `endRenderer()`), cleared in `beginRenderer()`
  and in `endFrame()`. `worldAttributes` is a counted reference attached in `beginFrame()` from its **argument** (the attributes at
  `WorldBegin`, not the ones in force at `WorldEnd`), released in `endFrame()` and, as a backstop, in `endRenderer()` **before**
  the end-of-session `stats.check()` (the lesson of `81c03839`: a counted reference kept past that check aborts a Debug build).
- **Preparation.** The table's `prepare(instance, host, frameView)` is unchanged. **It is never called concurrently on a shared
  instance.** The seam instances are shared by every thread, so the renderer core calls `prepare` of each seam instance **once, on
  the main thread, when it builds the `LightFrame` and before any render thread starts** (with the frame view and the main thread's
  context as `host`). The per-thread wrappers of `classic` and `boundarea` (the cache of data-model.md `CLightService`) are owned by
  one thread and prepare their own state lazily on their first query. **A prepare failure leaves the light ineligible**: the kind
  reports one diagnostic and thereafter classifies as `NOT_WIRED_CLASS` (listed, never selected) and answers `UNAVAILABLE` to every
  query, so a half-prepared light is never evaluated (light-abi.md rule 7).

## The seam (FR-027, B1)

```cpp
// lights/lightSeam.h: C++, in libRSLRuntime, not in OPENRENDER_PUBLIC_HEADERS
namespace openrender::shading {
    struct SeamLight { const OrLightKindTable *kind; OrLightInstance *instance; uint64_t key; };
    SeamLight makeSeamLight(const char *kindName, int numParams, const OrLightParam *params, uint64_t key); // instance null + one error on failure
    void destroySeamLight(SeamLight &light);
    class ISeamLightProvider { public: virtual ~ISeamLightProvider() = default; virtual int seamLights(const SeamLight **out) = 0; };
    void setSeamLightProvider(ISeamLightProvider *provider);   // process-wide test hook; null in production
    ISeamLightProvider *seamLightProvider();
}
```

- Seam lights are eligible at **every** reference point. They have no scope, category or `Illuminate` state, and come after the
  attributes' lights. This documented bypass of FR-008's scope rules is what lets spec 042's tests exercise the C++ kinds.
- Their parameters are in camera space, and they do not move: no transform motion. Every query answers at any `time` with the same
  light.
- Nothing reachable from RIB, `orender` or the Python and Lua bindings calls `setSeamLightProvider`. `LightService_NoRibRoute` checks
  the sources for it and checks that `LightSource "point" 1` still names a shader called `point` (which is not shipped, so it reports
  `Failed to find shader` exactly as today).
