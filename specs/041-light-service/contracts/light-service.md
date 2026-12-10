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

## The API (batched)

A direct answer is valid until the shading call ends. An emission answer lives in the service's own buffers and is valid until the next
emission query on the same service, so it can be asked for outside a shading call.

```cpp
namespace openrender::shading {
class CLightService {
public:
    explicit CLightService(CShadingContext &owner);

    // A reference batch from the current state: P and N of every vertex (numVertices), cosAngle = cos(angle) as illuminance(P, N, angle),
    // time = the shutter fractions, keys = the point keys. Call it inside a shading call; nullopt when the context has no shading state.
    std::optional<OrLightRefBatch> referenceFromState(float angle, int category = 0);

    // The eligible lights (FR-008): the current attributes' lightSources in RIB order, filtered by category and the bound-light
    // self-skip, then the frame's seam lights. Each with its handle, key and class at that batch (classes per point for classic).
    EligibleLights eligibleLights(const OrLightRefBatch &ref);

    // Selection: uniform over the sampleable eligible lights, or by `weights` (one per eligible light, >= 0) when given.
    // u: one number per point. Out: the handle and pdfSelect per point (NO_SAMPLE when nothing is sampleable or all weights are 0).
    void selectLight(const OrLightRefBatch &ref, const EligibleLights &, const float *u, const float *weights, OrLightHandle *light, float *pdfSelect);

    // One light at every point of the batch: u is 2 numbers per point (ignored by delta and classic kinds).
    OrDirectAnswer sampleLight(const OrLightRefBatch &ref, const EligibleLights &, OrLightHandle light, const float *u);

    // sampleDirect(ref, u) == selectLight(u[2]) then sampleLight(u[0], u[1]) per point (u: 3 numbers per point). Pure.
    OrDirectAnswer sampleDirect(const OrLightRefBatch &ref, const EligibleLights &, const float *u, const float *weights = nullptr);

    // The density sampleDirect would have drawn a given (light, point on it, wi) with, per point: pdf and measure (pdfSelect separately).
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

The keyed helpers (`lightKeys.h`, header-inline, pure) turn identities into the numbers the pure entries take (sampling-keys.md):
`selectDraw(point, j, n)`, `lightDraw(point, lightKey, j, n, depth)` and `subpathDraws(frame, seed, index, lightKey)`.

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

**The consumer's estimators** (documented, not computed here; A6):
- Non-delta: `f · contribution · V · |cos θ| / (pdf · pdfSelect)`.
- Delta: `f · contribution · V · |cos θ| / pdfSelect`.
- `boundarea`: `f · contribution · V · |cos θ| / (pdf · pdfSelect)`, with **no** second `cos θl / r²`.

## Eligibility and selection (FR-008)

- **Order.** The current shading state's `currentAttributes->lightSources` in RIB order, filtered by the batch's category exactly as
  `iterateLights` filters (`saveCat`), then the seam lights in their order.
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
- **Lifetime.** It is set on every context with `setLightFrame()` and released in `endFrame()`. A frame refused or
  aborted by the transport pair check (gotcha 38) builds none.
- **Preparation.** Each kind's `prepare(instance, host, frameView)` is called once per frame per context, lazily, on the first query.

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
