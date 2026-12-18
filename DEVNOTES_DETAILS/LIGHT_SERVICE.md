# The light service (spec 041)

Spec 041 (GitHub #80) adds the one place where an integrator asks "what does this light give this point?", and "where would a light start a
path?". The **light service** (`CLightService`, `src/libshader/lights/lightService.{h,cpp}`) answers both for every kind of light the
renderer has: the lights written in RSL, the lights bound by `AreaLightSource`, and a family of C++ kinds (point, spot, distant, rect,
sphere, environment, mesh) that exist only as a table of functions. Its consumer is spec 042's `Integrator "direct"` (`DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md`); nothing else calls it, and a frame with no consumer is byte-identical to the tree before the spec (the byte oracle: 1144 scenes on macOS and on
Linux, none differing).

The contracts and the reasons behind each decision are in `specs/041-light-service/` (`contracts/light-service.md`,
`contracts/light-abi.md`, `contracts/classic-adapter.md`, `contracts/visibility.md`, `contracts/sampling-keys.md`, `research.md`,
`validation.md`). This guide is the maintainer's summary and `LightService_DocPaths` keeps it honest: it compares the version below with
the header, the history table with the header's table, the measure table with the contract's, and every repository path quoted here with
the tree.

## Interface and version history

The interface is `OrLightKindTable` in `src/libshader/lights/lightAbi.h` (strict C17, with `lightAbi.hpp` for C++ registration). The header's
history table is the single source of the numbers; this guide quotes it.

The light ABI version 1.1.0 is the current one (`OR_LIGHT_ABI_VERSION`). It is internal until spec 051: the header is not in
`OPENRENDER_PUBLIC_HEADERS`. It moves independently of `kRendererServicesVersion` (the service adds no member to
`CRendererServices` or `ITracer`; the 2.10.0 step of spec 042 is `IAreaLightSampler::intersectEmitters`), the closure ABI, the Bxdf interface and the RSL language version.

| Version | Change |
|---|---|
| 1.0.0 | Spec 041. The table (name, aliases, create, destroy, prepare, classify, sampleDirect, pdfDirect, sampleEmission, pdfEmission, evalEmission), the batch records, the measures and the statuses. Built-ins register through it. It starts at 1.0.0 (maintainer, 2026-12-10); 1.x is unstable until spec 055: a breaking change steps MINOR and says so in the header. |
| 1.1.0 | Spec 042 (decision M3, 2026-12-15). Additive: the optional `evalDirect` slot after `evalEmission` (the light's entry along a direction the caller gives, its density and measure: the light strategy's partner in the power-heuristic combination of the direct integrator); the table grows from 104 to 112 bytes on LP64 and the size floor stays at `evalEmission`, so a 1.0.0 table is accepted and has no BSDF strategy. The built-ins that can answer it (`rect`, `sphere`, `environment`, `mesh`, `boundarea`) do; `point`, `spot`, `distant` (delta) and `classic` leave it NULL. |

A kind is a table of nine functions over an opaque instance and an opaque host. They work on **batches** (a reference batch is the
position `P`, the normal `Ns` and `Ng`, a cone `cosAngle`, a `time` and a point key for each of `n` points, `OrLightRefBatch`), and write
structure-of-arrays answers (`OrDirectSamples`, `OrEmissionSamples`). The registry (`lightRegistry.{h,cpp}`) has the checks of every plug-in
family: `checkPluginVersion` with the family `light`, `checkPluginTable` with the `structSize` floor at `evalEmission`, and the name and
alias rules of `common/kindRegistry.h`; `OR_REGISTER_LIGHT` registers a kind outside the core.

## The ten kinds

Parameters are in camera space. There is no RIB route to a C++ kind (`LightSource "point" 1` still names a shader called `point`, which is
not shipped, and reports `Failed to find shader`: `LightService_NoRibRoute`); the **seam** (`lightSeam.{h,cpp}`: `SeamLight`,
`setSeamLightProvider`) is the way a test, and spec 042's tests, put one in a frame.

| Kind | Parameters (defaults) | Convention |
|---|---|---|
| `point` | `intensity` 1, `lightcolor` (1,1,1), `from` (0,0,0) | `Li = I c / r^2`, RISpec `pointlight` |
| `spot` | `intensity`, `lightcolor`, `from`, `to` (0,0,1), `coneangle` radians(30), `conedeltaangle` radians(5), `beamdistribution` 2 | RISpec `spotlight`; the angles are radians |
| `distant` | `intensity`, `lightcolor`, `from`, `to` (0,0,1) | `Li = I c` along `-(to - from)`, RISpec `distantlight` |
| `rect` | `intensity`, `lightcolor`, `P0`, `edge1`, `edge2`, `twosided` 0 | `Le = I c`, one-sided along `edge1 x edge2` |
| `sphere` | `intensity`, `lightcolor`, `center`, `radius` 1 | `Le = I c`, outward only; from inside or on the sphere the whole sphere is sampled by area and the contribution is zero |
| `mesh` | `intensity`, `lightcolor`, `emitters` (a bound light's identity) | `Le = I c` on the side of the emitter's normal, through `IAreaLightSampler` |
| `environment` | `intensity`, `lightcolor` | constant `Le = I c` from every direction |
| `classic` | `shader` (a light instance) | the adapter, below |
| `boundarea` | `shader`, `info` (`AreaLightInfo`) | the bound light, below |
| `rsl2` | none | refused: "RSL 2.0 plausible lights are not available in this build (spec 047)" |

`create` returns null with exactly one diagnostic for a parameter list it refuses: an unknown name (`CODE_BADTOKEN`), a wrong type or
count, a NaN or an infinity, a negative radius or cone angle (`CODE_RANGE`). The boundary values are accepted and the light then answers
`NO_SAMPLE` where it cannot light (`LightKind_Params`). A kind that cannot answer a query writes `UNSUPPORTED`, never a zero sample that
reads as "no light": `classic` has no emission, and `rsl2` is never created.

## The measures

Every number a consumer divides by has a measure, and the measure says what the number is. The table below is quoted from
`specs/041-light-service/contracts/light-service.md` and compared with it, row by row, by `LightService_DocPaths`.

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

Rules that follow from the table (`light-abi.md`, "Rules"):

- `pdf` is 0 exactly when the measure is `DELTA` or `NONE`, or the status is not `OK`; a `NO_SAMPLE` entry has a zero contribution; nothing
  is NaN or infinite except `distance`, which is +infinity for a direction at infinity.
- `pdfDirect` recomputes from the sample's returned point and `wi`, never from the draw, with the one function `sampleDirect` calls, so the
  two agree bit for bit. For emission, `pdfEmission` and `evalEmission` at a sample's own point and direction return what the sample carried.
- The analytic kinds and `mesh` are pure: the same inputs give the same bits on any thread. `classic` and `boundarea` run shader code, so
  their answers are functions of the call sequence within a shading call, and the same sequence gives the same answers at any thread count.

## Classes and statuses

Each eligible light has a class at a batch: `DELTA_POSITION`, `DELTA_DIRECTION`, `AREA`, `INFINITE`, `AMBIENT`, `CONE`, `NOT_WIRED`. Every
class is sampleable except `AMBIENT`, `CONE` and `NOT_WIRED`: `AMBIENT` (a light with no `nonambient` flag, never run), `CONE` (a `solar` construct with a
cone) and `NOT_WIRED` (a kind that failed `prepare`, or the `rsl2` slot) are listed and never selected. A status is `OK`, `NO_SAMPLE` (a
point the light cannot light: zero contribution), `UNSUPPORTED` (the kind cannot answer the query), `UNAVAILABLE` (the host has nothing to
answer from: no shading state, no area-light sampler) or `NOT_WIRED`.

## The service, eligibility and selection

`CHider` owns one `CLightService` per hider thread and installs it on the context it owns, next to the tracer and the samplers, so every
hider gets it the same way with no hider-specific code. It draws, writes and allocates nothing until a consumer calls it
(`LightService_Purity`, the byte oracle).

- **The reference batch.** `referenceFromState(angle)` makes one from the current shading state (`P`, `N`, the shutter fractions, the point
  keys); a consumer may also build its own, for example from a hit.
- **Eligible lights** (`eligibleLights(ref, category)`): the current attributes' light sources in RIB order, filtered by the category with
  `libshader::lightMatchesCategory` (`src/libshader/shading/lightCategory.h`, the rule `iterateLights` uses; there is no second copy), minus
  a bound light whose emitters include the receiver, whose controls are `off`, or that has no emitting area; then the frame's seam lights,
  which are eligible at every point. Outside a shading call (no state) the set is the seam lights only, and a `classic` or `boundarea` direct
  query answers `UNAVAILABLE`.
- **A list belongs to its batch.** `eligibleLights` runs each classic light once over the batch and keeps the run; a list carries a 64-bit
  fingerprint of the batch (`n`, `P`, `Ns`, `cosAngle`, `time`), and `sampleLight`/`sampleDirect` given another batch answer `UNAVAILABLE`
  at every point (`LightService_EligibleLights_OtherBatch`).
- **Selection.** `selectLight` is uniform over the sampleable lights (`pdfSelect = 1/m`) or by one weight per eligible light
  (`pdfSelect = w / sum w`); `sampleDirect(ref, list, u)` is `selectLight(u[2])` then `sampleLight(u[0], u[1])` per point. With nothing
  sampleable the answer is `NO_SAMPLE`.
- **The frame's light set.** `LightFrame` (`lightFrame.h`) is built once per frame by the renderer core on the main thread after the
  world block is read: the lights bound since the previous frame ended plus the lights active at `WorldBegin`, the world bound, the attributes
  at `WorldBegin`, the sampling frame and seed, and the seam lights. It is released in `endFrame()`, and a refused or aborted frame builds
  none. The core prepares the seam instances once, before any render thread starts: `prepare` is never called concurrently on a shared
  instance, and a kind whose `prepare` fails is never evaluated.
- **The seam** is a process-wide test hook, null in production. Nothing reachable from RIB, `orender` or the bindings sets it
  (`LightService_NoRibRoute`).

## The classic adapter

A light written in RSL is a `classic` light. The adapter runs it over the batch in the caller's own shading state and reads what it left
in `lights`, with the same code `iterateLights` runs (`beginLightRun`, `runClassicLight`, `endLightRun`, `restoreLightRun`, shared helpers in
`src/libshader/shading/shading.cpp`): `SC-004` is that the adapter's `L`, `Cl` and `Ol` equal the lighting loop's, bit for bit, for the
shipped lights, in `.rslo` and `.slo` (`LightAdapter_Equals_*`).

- **One sample per entry**, in execution order: an entry exists for each execution of an `illuminate` or `solar` construct that kept at least
  one point. A construct in a loop gives one entry per execution, and a construct that culled every point leaves none. A point a construct
  culled is a `NO_SAMPLE` entry with a zero contribution. `sampleDirect` picks one entry per point and folds `1 / numEntries` into
  `pdfSelect`; `sampleLight` returns every entry.
- **Named classes.** A construct that illuminates is `DELTA_POSITION`; `solar` with no cone is `DELTA_DIRECTION` (its `distance` is
  +infinity); a `solar` with a cone is `CONE` (measure `NONE`, status `OK`, never selected). The cone is a marker the `solar` begin sites set
  (`CShadingState::solarCone`) and every save site copies into `CShadedLight::cone`; no existing reader reads it.
- **The state is restored.** After the run every field the run touched (the published counts, `Ps`, `Ns`, `L`, `Cl`, `Ol`, the tags, the
  light caches, the current instance, the shutter pointer) is as it was, byte for byte (`LightAdapter_StateRestored`), and the thread arena
  is where it was when the call returns. The lighting gate is not consulted: an integrator's call is outside the surface step.
- **The batch's time.** The run evaluates what depends on the shutter (the moving parameter defaults, the shader's own space lookups, a bound
  light's emitter points) at the batch's `time`, not at the state's own fractions.
- **Self-shadowing evidence.** A light that calls `shadow`, `visibility`, `transmission` or `environment` carries the flag
  `TRACES_OWN_VISIBILITY` (`CShader::lightVisibilityEvidence`, set by both loaders). The eleven shipped lights with it are `shadowspot`,
  `shadowarea`, `shadowpoint`, `shadowdistant`, `rayarea`, `raypoint`, `raydistant`, `uberlight`, `mtorDirectionalLight`, `quadlight` and
  `spherelight` (the last two are deprecated since spec 057 in favour of `AreaLightSource`; `LightAdapter_SelfShadowingClassification`
  measured the set in both formats).
- **Emission** is `UNSUPPORTED` for a classic light.

## The bound light

A light made by `AreaLightSource` is the `boundarea` kind, class `AREA`. Its direct sample is one iteration of `iterateBoundAreaLight`'s
loop with the caller's draws: the context's `IAreaLightSampler` draws the emitter point, and the light shader runs once, 0-D, over a
composite of the receiver's globals with the nine light-surface globals replaced. The sample's `Cl` is the **sum** of the `Cl` of every
entry that keeps the point (a light with two `illuminate` constructs gives both) and its `Ol` is the first executed such entry's:
`illuminance` walks the light list newest first, so the last entry a surface processes is the first construct executed
(`LightBound_TwoConstructs`).

**C-1: the geometry is inside the contribution.** The shipped `arealight` shader multiplies by the emitter's cosine and 1/r^2, so a
bound light's `contribution` already carries them (`GEOMETRY_IN_CONTRIBUTION`) and its `pdf` is the position density `1 / totalArea` with
measure `AREA`. A consumer divides by that pdf and by `pdfSelect` and applies no second `cos theta_l / r^2`. The service gives no solid-angle
density for it; MIS between it and a BSDF sample is the direct integrator's, which asks the emitter query (`IAreaLightSampler::intersectEmitters`) for the emitter's own density. `LightBound_Measure` pins the form, and the irradiance of a bound
rectangle agrees with the closed form (`LightBound_Irradiance`).

**Emission.** `sampleEmission` of a bound light takes its position through `sampleEmitters` from the photon-site draws of the sample's key
(`u[0]` and `u[1]` are not read for it), its direction uniform on the hemisphere about the emitter's normal (`u[2]`, `u[3]`), and `Le` as the
sum of the shader's `Cl` with the receiver at unit distance along the direction. The run uses a 0-D state of its own, in chunks of at most
`maxGridSize()` samples; the guard `EmissionStateScope` saves the current state, `inShadow` and the draw cursor, and restores them and
returns the state to the free list on every exit, so emission may be asked inside a shading call or outside one, and an answer depends on its
key, its four draws and its time alone, never on its place in a chunk (`LightBound_EmissionOutsideShading`). The run's batch key is the
light's alone (`mix(boundLightKey, tag)`), so a uniform draw in an emitting light shader would be one number for every sample; no RSL source
reaches it today (the compiler refuses a uniform `random()`), and `LightBound_EmissionBatchKey` pins the expression with a source scan. The
estimator `mean(Le w / (pdfPosition pdfDirection pdfSelect))` gives the power `pi intensity totalArea` for `arealight`
(`LightBound_EmittedPower`). The emission set is the frame's lights that `AreaLightSource` bound, with an emitting area and controls that are
not `off`, then the seam lights; a classic handle answers `UNSUPPORTED`.

**GitHub #294** (a parameter default in a moving space read at shutter open by a bound light and by an ambient light) is fixed: `iterateBoundAreaLight`
(inside its sample loop), `callAmbient`, `prepareAmbient` and the interpreter's `runAmbientLights` call `refreshMovingDefaults` after `prepare()` at the receiver
point's own shutter fraction, as `iterateLights` and the service do. `LightBound_MovingDefault294` now pins that the reference and the service agree on 10 - 2 t at every point;
`ShutterSpaceLight294_ambient_*` (`-L cellshading`) pin the ambient pixel.

## Visibility

`visibility(ref, answer, requested, out)` gives one result per entry of a direct answer: a transmittance (binary), a quality (`EXACT` or
`APPROXIMATE`) and `valid`. An entry with no contribution is `EXACT` 0. A probe runs `libshader::occluded` from the reference point to the
light point (the world bound's exit along `wi` for a direction at infinity), with the ray flag `ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE`, the
receiver's trace bias and the light's own emitters excluded by identity; it never runs a volume step. Four situations answer `APPROXIMATE`,
transmittance 1 and `valid` false for an `EXACT` request, never a silent "unblocked": a classic light that traces its own visibility, a
context with no tracer, a context at the maximum ray depth (the hider itself would refuse the probe and say "unblocked", GitHub #288), and a
context whose limit the services cannot answer. `LightVisibility_ExactNeverSilent` checks every row with a double that can only answer
approximately; `LightVisibility_MaxDepth` runs the depth rule against a real hider. The probe's key is
`childKey(pointKey, depth + 1, kLightVisibilitySite, lightKey32, ordinal)`.

## Sampling sites and keys

`src/common/sampling.h` reserves `0xFF30` to `0xFF3F` for the service: `kLightSelectSite` (0xFF30, the selection), `kLightDirectSite`
(0xFF31, the position or direction on the chosen light), `kLightVisibilitySite` (0xFF32, the probe ray) and `kLightSubpathSite` (0xFF33,
a light-subpath start); the rest are reserved. The helpers are header-inline and pure (`lightKeys.h`, namespace
`openrender::shading::lightkeys`): `selectDraw`, `lightDraw`, `subpathRoot` and `subpathDraws`. Every key is a function of the point's
identity, the light, the sample index, the frame and the seed, with no counter and no thread index, so the same calls give bit-identical
numbers on one thread and on four (`LightService_ThreadIdentity`, in the default determinism set). A subpath root is also an emission
query's `keys` argument.

## What a consumer does

Documented, not computed by the service (`light-service.md`):

- non-delta: `f * contribution * V * |cos theta| / (pdf * pdfSelect)`;
- delta: `f * contribution * V * |cos theta| / pdfSelect`;
- `boundarea`: `f * contribution * V * |cos theta| / (pdf * pdfSelect)`, with no second `cos theta_l / r^2`.

The direct integrator (spec 042) is the first consumer: it weights both strategies with the power heuristic of `misContract.h` (`DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md`, section 8), asks `evalDirect` for the light's value along a BSDF sample's direction, and says in one notice per kind when a light kind has no `evalDirect` (it is then sampled without MIS).

## What stays as it is, and what was found

- `iterateLights` is refactored into shared helpers and computes the same thing: the oracle, the `shading_parity` and `light_globals`
  suites and the determinism sweep guard it. `iterateBoundAreaLight` is not edited.
- No services, `.rslo` or `.slo` format step. The `.slo` loader and the compiler gain only the evidence and the cone marker, which add to
  the metadata of a module that has them.
- Open and recorded in `specs/041-light-service/validation.md`, not fixed here: `uberlight` is black under `.slo` (`rsl_smoothstep` with two
  equal edges); a recycled `CShadedLight` entry keeps the instance it was first made for; `sampleEmitters` takes its time as a fraction in
  one path and as a rescaled value in another when the receiver reads `time` or the shutter is not 0 to 1; `windowlight`'s first session
  differs by one unit in the last place.
- Measured: `-L light_service` passes on macOS and on Linux (Ubuntu 24.04, GCC 13 `-Werror`), `-L '^determinism$'` 172 of 172, the
  determinism sweep 1028 of 1028 on macOS, `-L architecture` 49 of 49 on both, and the byte oracle has no differing render on either.
  No threshold was widened and no test disabled; the counts per phase are in `validation.md`.
