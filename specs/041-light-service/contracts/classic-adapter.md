# Contract: the classic adapter and the bound classic light (FR-014 to FR-021, US2, US3)

The files are `src/libshader/lights/classicLight.cpp` (the `classic` and `boundarea` tables) and `src/libshader/shading/shading.{h,cpp}`
(the shared helpers and the three service entry points). Small edits touch `execute.cpp`, `shaderOpcodes.h`, `rslo.y`, `sloLoader.cpp` and
`shader.h`, `sloMetadata.h` and `llvmJitMetadata.cpp` (the evidence and the cone marker).

## The shared helpers (a refactor of `iterateLights`; it computes the same thing)

```cpp
// shading.h, private
struct LightRunScope;   // what beginLightRun overwrote: the published counts (always); for the service only (a ServiceSave the scope allocates): Ps, Ns, costheta, lightingTags,
                        // lightsExecuted, lightCategory, lights, freeLights, lightSideN, currentShaderInstance, currentLightInstance, locals[ACCESSOR_LIGHTSOURCE], the state's tags
                        // pointer, and copies of the L, Cl and Ol varyings. Built IN PLACE; never copied, never moved (SPublishedCounts is not copyable).
LightRunScope scope(ss, numActive, numPassive);   // iterateLights' block (the published counts: statement 9 of the old function)
void beginLightRun(LightRunScope &, const float *lP, const float *lN, const float *lT, int numVertices, const int *tags, int saveCat, float **varying,
                   bool sideN /* iterateLights: inShadow == FALSE */, bool forService);
void runClassicLight(CShaderInstance *light, int numVertices, float **varying);  // clearLightGlobals, memBegin, currentLightInstance, prepare, refreshMovingDefaults, illuminate, memEnd
void endLightRun(LightRunScope &, CShaderInstance *cInstance);                    // iterateLights' epilogue: lightSideN = nullptr (only if beginLightRun set it), currentShaderInstance
void restoreLightRun(LightRunScope &, int numVertices, float **varying);         // the service only: every field back, byte for byte (the counts: the scope's destructor)
```

- **`sideN`**: iterateLights snapshots `lightSideN` and clears it only when `inShadow == FALSE` (a `shadow()` called from a light runs nested lights with `inShadow` true and
  must not overwrite the outer run's snapshot). The fact is passed to `beginLightRun` and recorded in the scope, so `endLightRun` clears exactly what it set.
- **Not returned by value**: the scope owns the published counts, which restore exactly once, in its destructor, after `endLightRun`; it is constructed in place in the block.
- **No new work on iterateLights' path**: it copies none of Ps, Ns, L, Cl, Ol, saves no field and allocates nothing (`forService` false: the scope's save pointer stays null).

- **`SPublishedCounts` belongs to the scope** until `endLightRun` (the RAII object `iterateLights` constructs inside its
  `if (!curLightingValid)` block); **the closed-gate early return and the `curLightingValid` test stay in `iterateLights`** (they decide
  whether to run at all, and the service has no lighting cache to be valid). The category match (`validLight`) moves to the one
  function `libshader::lightMatchesCategory(light, saveCat)` (`src/libshader/shading/lightCategory.h`) that `eligibleLights` also calls.
- **`forService` nulls `ss->freeLights` as well as `ss->lights`** (and restores both): `saveLighting` recycles nodes of `freeLights`
  and overwrites their `lightTags`, `savedState[1]` and `savedOl`, which would destroy the caller's cached entries. With both null
  every entry is freshly allocated from the thread arena. `iterateLights` itself keeps `freeLights = lights; lights = NULL`.
- `iterateLights` becomes `beginLightRun` + a loop of `runClassicLight` or `iterateBoundAreaLight` + `endLightRun`. Its statements and
  their order do not change. The guards are:
  - the byte oracle (1144 scenes, macOS and Linux);
  - the `shading_parity` and `light_globals` suites;
  - the determinism sweep.
- `iterateBoundAreaLight` is **not edited**.

## `serviceRunClassicLight` (the `classic` kind's sample)

```cpp
// shading.h: a PUBLIC MEMBER of CShadingContext (it reads and writes the private state; the kinds in src/libshader/lights call it)
struct ClassicLightRun { int count; const CShadedLight *const *entries; /* execution order */ };
ClassicLightRun CShadingContext::serviceRunClassicLight(CShaderInstance *light, const OrLightRefBatch &ref);
```

1. If there is no current shading state (`currentShadingState == nullptr` or `currentAttributes == nullptr`), or `ref.n != numVertices`,
   the result is `UNAVAILABLE`. The adapter is defined inside a shading call only.
2. `beginLightRun(ref.P, ref.Ns, cosAngle, n, zeroTags, n, 0, 0, varying, true)`: every point is active, as `illuminance` outside any
   conditional. With `forService` it sets **both** `lights` and `freeLights` to null and restores both (see the helper notes above). A light runs with `currentShadingState->tags` (`execute.cpp:497`, `tagStart`). So for the service the scope also points
   `ss->tags` at a zeroed buffer for the run, sets the published counts to (n, 0), and restores both afterwards. The SC-004 reference
   call does the same (the test zeroes the tags before calling `iterateLights`).
3. `runClassicLight(light, ...)`, which calls `refreshMovingDefaults()` itself (FR-014).
4. Collect the entries pushed since step 2 and reverse them into **execution order**.
5. `restoreLightRun(scope)`: the state is the state before step 2, byte for byte (`LightAdapter_StateRestored`).

The lighting gate is not consulted: an integrator's call is outside the surface step (FR-017, US2-5). The gate's `LightingGate` RAII
closes only around `executeClosures` (`closureStep.cpp`), and `deliverClosures` runs after it.

## Samples of a classic light

- One sample per **entry** the light left, in execution order (`ordinal` 0, 1, ...). An entry exists for each execution of an
  `illuminate` or `solar` construct that ended with at least one active point (`saveLighting` skips the save when `numActive == 0`).
  A construct in a loop gives one entry per execution. `count` is the same for every point of the batch. This is the definition of
  FR-016's "one sample per construct".
- Per point `i` and entry `e`:
  - if `e->lightTags[i] != 0` (culled by the light's own cone or back-face test), the sample is `NO_SAMPLE` with a zero contribution;
  - otherwise:
    - `L` = `e->savedState[0]`, `Cl` = `e->savedState[1]`, `Ol` = `e->savedOl`, as `ILLUMINATION_COPYIN` copies them;
    - `wi = normalize(L)`;
    - `distance` = `|L|`, or +∞ when `e->distant`;
    - `measure DELTA`, `pdf 0`, `flags DELTA`;
    - `lightClass` = `DELTA_POSITION` (illuminate), `DELTA_DIRECTION` (solar, angle 0) or `CONE` (`e->cone`: `measure NONE`, never
      selected).
- `lightPoint` (the point on the light, for the visibility segment and `pdfDirect`): `P = ref.P[i] + savedState[0][i]` (the receiver's
  `Ps` plus the saved vector). `savedState[0]` already holds **-L of the light block**, i.e. the vector from the receiver toward the
  light (`saveLighting` and `jitIlluminateEnd` store `-L`, `shading.cpp:2937-2944`; `ILLUMINATION_COPYIN` copies it into the
  surface's `L`), so `wi = normalize(savedState[0])` points toward the light and `P` is the light point. For a `distant` entry `P`
  lies past the world bound (spec 060's `L` length) and the visibility segment uses the world bound's exit instead (visibility.md).
  `N`, `Ng`, `dPdu`, `dPdv`, `u`, `v`, `s`, `t` are zero: a classic light has no surface.
- `category` is the light's first category ID (0 for none). `nonDiffuse` and `nonSpecular` are read from the entry through
  `CLightShaderData::nonDiffuseIndex/Step` and `nonSpecularIndex/Step` (the same slots `callDiffuse`/`callSpecular` read).
- A light that never sets `Cl` gives `Cl = 0` and `Ol = (1,1,1)` with `status OK` (spec 059's clean start). It is not an error.
- `flags |= TRACES_OWN_VISIBILITY` when `CShader::lightVisibilityEvidence` is set.
- Emission: `UNSUPPORTED` for every query (FR-019).

**SC-004.** For every shipped light with `illuminate` or `solar` (17), in `.rslo` and `.slo`, the adapter's `(L, Cl, Ol)` per (point,
ordinal) equal, bit for bit, the entries a separate render of the same scene leaves after calling
`iterateLights(P, N, costheta, ...)` at the same point. The bounds are #115 (`lightsource()` between formats: a claim per format, not
across formats) and the format's own precision.

## Phase 8 decisions (coordinator-approved with the Phase 8 tests, 2026-12-11)

- **A CONE sample** (`e->cone`: `solar()`, or `solar(axis, angle > 0)`) has **status OK** at a point the construct did not cull, with `measure NONE`, `flags` 0 (no DELTA bit),
  `L`, `Cl` and `Ol` filled as for any entry, and is never selected (`lightClass CONE` is not sampleable). A culled point of it is NO_SAMPLE like any other.
- **A construct that culled every point leaves no entry**, so such a light's answer has `count 0` at every point (`lt_cull_all`). A construct that culled some points leaves an
  entry whose culled points are NO_SAMPLE with a zero contribution. Every point therefore has the same number of entries.
- **One run per `eligibleLights` call.** `eligibleLights(ref)` runs each classic light that has an `illuminate` or `solar` construct once over `ref` and keeps the run in the
  returned `EligibleLight` (`run`); its `lightClass` is the class of the light's entries (the first entry's; `DELTA_POSITION` for a light that left none; `NOT_WIRED_CLASS` when the
  batch is not the state's). `sampleLight` and `sampleDirect` answer from that run and never run the light again, so a light that draws from the sample stream (`random()`, a keyed
  ray) draws the numbers `illuminance`'s own first run draws (R13). An ambient light (no `SHADERFLAGS_NONAMBIENT`) is never run: class AMBIENT, one NO_SAMPLE entry per point.
  A light bound by `AreaLightSource` is not classic and is not wired here (Phase 9).
- **`sampleDirect` over a classic light** picks one of its entries per point with `u[0]` (each with probability `1 / numEntries`, folded into `pdfSelect`, so `contribution /
  pdfSelect` stays unbiased); `sampleLight` returns every entry. A point with no entry answers NO_SAMPLE.
- **The arena.** `serviceRunClassicLight` returns a `ClassicLightRun` that holds the pointers of the entries (`saveLighting` allocates the nodes from `threadMemory`) and a
  `TMemCheckpoint` taken before the run: when the object dies the arena is given back to the checkpoint. `runClassic` (`classicLight.h`) copies every entry into the service's own
  storage (heap vectors, owned by the answer) before the object dies, so the thread arena is where it was when the call returns, however many samples a call makes: it does not grow
  across calls inside one shading call. Nothing the service allocates from `threadMemory` outlives the call, and the entries of the caller's cache (`lights`, `freeLights`) are never
  recycled (both are null for the run).
- **The ABI form.** `OrDirectSamples` has a fixed capacity the host chooses before the kind runs, which a light with a loop cannot know; the classic kind's table entries
  (`classify`, `sampleDirect`) are real and fill up to the capacity given, but the light service uses `runClassic` directly.

## Phase 9 decisions (coordinator-approved with the Phase 9 tests, 2026-12-11)

- **`ref.time` is what the run uses.** For the service, the classic run and the bound run both evaluate everything that depends on the shutter at the reference batch's `time`, not at the
  state's own fractions: the moving parameter defaults (`refreshMovingDefaults(locals, n, ss->shutterFraction)` reads the fractions of the RUN), the shader's own coordinate-system
  lookups (`CSpaceCursor` reads the same field) and, for a bound light, the emitter points (`sampleEmitters` is given `ref.time`). `beginLightRun(forService)` points `ss->shutterFraction`
  at the batch's `time` for the run and `restoreLightRun` puts the state's pointer back (`LightAdapter_StateRestored` snapshots it). A NULL `time` is a buffer of zeros (shutter open), as a
  NULL `cosAngle` is (light-abi.md) and a NULL `Ns` is a buffer of zero normals; the batch's fingerprint hashes the same zeros (light-service.md). Pinned by `LightAdapter_MovingDefaults`
  (`lt_moving_default` over the batch with every fraction replaced by 0 gives the shutter-open value, by 0.75 the value there) and `LightBound_MovingDefault294`, `LightBound_EmitterMotion`.
  The light's own `time` GLOBAL (a shader that reads `time`) is the state's, unchanged: the globals of the receiver are not the batch's inputs.
- **`serviceSampleBoundLight(light, info, ref, u1, u2)`** is one iteration of `iterateBoundAreaLight`'s loop with the caller's draws (`iterateBoundAreaLight` is not edited): the context's
  `IAreaLightSampler` draws the emitter points at `ref.time`, the light runs once, 0-D, over a composite table of the receiver's globals with the nine light-surface globals replaced,
  the moving defaults are refreshed at `ref.time`, and **every entry the light pushed** is read, as `iterateBoundAreaLight` keeps and sums every one: the sample's `Cl` is the SUM of the
  `Cl` of the entries whose tag is 0 at the point (a light with two `illuminate` constructs gives both), a point is a sample when ANY entry keeps it (a point the first construct's cone
  culls and the second keeps is a sample with the second's `Cl` and `Ol`), and its `Ol` is the **first executed** such entry's: `illuminance` walks the light list newest first, so the last entry a surface processes, and the `Ol` it sees after the loop (gotcha 48), is the first construct executed (measured by 052 against the engine). The category and the direction stay
  the emitter point's. A light that pushed no entry, a point every entry culled and a point the sampler could not draw are culled points. No `V / (n pdfA)` and no probe. Pinned by
  `LightBound_TwoConstructs` (`lt_bound_two`: two constructs that together equal `arealight`, the first inside a narrower cone, the second over the hemisphere and 0 inside that cone). The `boundarea` kind's `sampleDirect` fills `measure AREA`, `pdf (float)(1 / totalArea)` (one
  expression for the sample and `pdfDirect`), `flags GEOMETRY_IN_CONTRIBUTION`, `wi` and `distance` toward the emitter point, and the point's nine globals; a culled point is NO_SAMPLE.
- **Who is eligible.** A light made by `AreaLightSource` is `boundarea`, class AREA, in the list, unless the receiver is among its own emitters (`receiver->areaLight == light`), the controls
  resolve to `off` or to no samples (`resolveAreaLightControls`, as `iterateBoundAreaLight` resolves them), or the light has no emitting area: those are not listed at all. Spec 057's
  one-time report is made by the first `areaLight()` call and is never repeated per call.
- **`mesh`** reaches the context through the host (the service passes the shading context to every seam kind). `Le = intensity x lightcolor` on the side the emitter's normal faces;
  `pdf = (float)((r^2 / |cos thetaL|) / totalArea)`, the one expression of the sample and `pdfDirect`; a point behind the emitter, in its plane or below a cosine of 1e-6 is NO_SAMPLE
  (measure NONE, pdf 0, zero contribution). With no area-light sampler on the context, or an identity that names no bound light or one with no emitting area, every query answers
  **UNAVAILABLE** (status UNAVAILABLE, measure NONE, pdf 0, a zero contribution, nothing non-finite; the list carries the class NOT_WIRED, so it is never selected; `pdfDirect` gives 0 and
  NONE): the light has nothing to sample from, which is the state the host has not got, not a point that happens to have no sample. `LightKind_Mesh_NoSampler` and `_NoEmitters` pin it.

## Classes decided statically

- **`AMBIENT`.** `!(light->flags & SHADERFLAGS_NONAMBIENT)`: not run, `NO_SAMPLE`, `measure NONE`.
- **Self-shadowing.** `CShader::lightVisibilityEvidence`:
  - `.rslo`: the loader resolved a function named `shadow`, `visibility`, `transmission` or `environment`;
  - `.slo`: `SLOShaderInfo::declaresVisibilityBuiltin` (the module declares `op_shadow*`, `op_environment*`, `op_transmission*` or
    `op_visibility*`), computed for every module. The existing `declaresTimeBuiltin` is not used: it stays false for a module that has
    the `openrender.shader.timeglobals` node, that is, for a light that reads `time`.

  The shipped set (FR-021, pinned by `LightAdapter_SelfShadowingClassification`): `shadowspot`, `shadowarea`, `shadowpoint`,
  `shadowdistant`, `rayarea`, `raypoint`, `raydistant`, `uberlight`, `mtorDirectionalLight`, `quadlight` and `spherelight`. A
  difference measured by the test is reported to the maintainer, not silently accepted.

## The cone marker

- `CShadingState::solarCone` is set by the `solar` begin sites: `SOLAR1EXPR_PRE` (bare `solar()`: true); `SOLAR2EXPR_PRE` (true if any
  active point's angle is > 0); `jitSolar0Begin`; `jitSolarBegin`. It is false outside a solar block.
- `CShadedLight::cone` is written at **every** save site, on fresh and recycled entries alike (`ralloc` does not zero), as `distant`
  is:
  - `saveLighting(__L, __distant)`: the illuminate end passes false, the solar end passes `solarCone`;
  - `jitIlluminateEnd`: false;
  - `jitSolarEnd`: `solarCone`;
  - the ambient entries of `callAmbient`, `prepareAmbient` and `runAmbientLights`: false;
  - the photon hook's entries: false.
- No existing reader reads it, so no image changes.

## `serviceSampleBoundLight` (the `boundarea` kind's sample)

```cpp
// a PUBLIC MEMBER of CShadingContext, like serviceRunClassicLight
struct BoundLightSample { const float *Cl, *Ol; OrLightPoint *points; float *pdfA; const int *tags; };
BoundLightSample CShadingContext::serviceSampleBoundLight(CShaderInstance *light, const AreaLightInfo &info, const OrLightRefBatch &ref, const float *u1, const float *u2);
```

1. If there is no current shading state, `ref.n` differs from `numVertices`, or there is no area-light sampler, the result is
   `UNAVAILABLE`.
2. If the receiver is among the light's own emitters, or the controls are `off`, or `totalArea <= 0`: not eligible (the light never
   reaches here).
3. `beginLightRun(...)` with `forService`. Then `areaLightSampler()->sampleEmitters(..., u1, u2, time, lightBuffer, pdfA)`, the
   composite table with the nine light-surface globals replaced, `clearLightGlobals(composite)`, and the 0-D run:
   `prepare`, **`refreshMovingDefaults(locals, n, ss->shutterFraction)`**, `illuminate`.
4. Per point: `Cl`, `Ol` and the light tags from the entry the run pushed; `pdf = pdfA`; `measure AREA`;
   `flags GEOMETRY_IN_CONTRIBUTION`; `lightPoint` = the nine globals. A point with `pdfA == 0` or a culled tag is `NO_SAMPLE`. No
   `V / (n pdfA)` is applied, and no probe is traced.
5. `restoreLightRun(scope)`.

**Emission** (FR-019; Phase 10 decisions, 2026-12-11):
- `sampleEmission`: the position through `sampleEmitters` with the draws of the photon-site stream of the sample's key, `substream(root, lightKey, kAreaLightPhotonSite, 0, 0, 1)` (spec 057's
  keying, `lightKey = CShadingContext::boundLightKey(shader)`), so `u[0]` and `u[1]` are NOT read for a bound light (`pdfPosition = (float)(1 / totalArea)`); the direction uniform on the hemisphere
  about the emitter's `N` from `u[2]` and `u[3]` (`pdfDirection = 1/(2π)` on the emitter's side of `N`, 0 off it: one function shared by the sample and `pdfEmission`); and `Le` = the shader's
  `Cl` with the receiver at `Ps = P + direction` (unit distance), the SUM over the entries that keep the point, as the direct sample (`GEOMETRY_IN_CONTRIBUTION`). A sample is a sample when
  the sampler drew a point and any entry kept it; otherwise `NO_SAMPLE` (a run that pushes no entry gives `NO_SAMPLE` at every sample). `UNAVAILABLE` only for what the member below lists, and
  for a frame that has lights of its own but a context with no area-light sampler (the service cannot say which of them is bound).
- `pdfEmission` and `evalEmission` take the caller's `OrLightPoint` (the nine globals the sample returned, or a hit's) and recompute the same quantities without sampling; `evalEmission`
  runs the shader at the caller's point, direction, `time` and key, so it equals the sample's `Le` bit for bit. A direction off the emitter's side has no emission density (`NO_SAMPLE`).
- **The batch key of an emission run is the light's alone** (`mix(boundLightKey, tag)`, decided at the start of Phase 11; the Phase 10 code mixed in the chunk's first key and offset). It is the stream of a
  light shader's UNIFORM draw, the one draw a point does not own, so a uniform draw in an emitting light's shader is one number for every sample of the light, in any chunk, alone or in a batch. (No RSL
  source reaches it today: the compiler refuses `uniform float r = random();` and `= urandom();`, "Can not assign to uniform variable", measured with oshader.) `LightBound_EmissionBatchKey` pins the
  expression by a source scan with a fixture that must fail.
- A sample's answer depends on its key, its four draws and its time alone: not on the other samples of the query, on its place in a chunk of `maxGridSize()` samples, or on the current state.
  `LightBound_EmissionOutsideShading` asks samples at the ends and across the boundary of a chunk alone and in the batch.
- **The emission set** (`CLightService::emissionLights`): the frame's own lights that `AreaLightSource` bound, with an emitting area and controls that are not `off` (the photon pass's rule),
  in frame order, then the seam lights; `pdfSelect = 1/m_e`. A classic light is never in it and a classic handle answers `UNSUPPORTED`. Handles returned by `sampleEmission` are the only
  ones `pdfEmission` and `evalEmission` take (a frame light's index is its place in `LightFrame::lights`, a seam light's is `numLights + i`); they are not the handles of `eligibleLights`.
- **The `mesh` kind** emits from the emitters of its bound light: position by area (`1/totalArea`, `u[0]`, `u[1]`), direction cosine-weighted about the emitter's normal (`|d . N| / π`,
  `u[2]`, `u[3]`), `Le = intensity x lightcolor` on the side the normal faces (no cosine inside it, no `GEOMETRY_IN_CONTRIBUTION`), so the power is `π totalArea Le`; with no sampler or no emitting
  area every emission query answers `UNAVAILABLE`.

**The state an emission run uses.** Inside a shading call or outside, the one entry is:

```cpp
// shading.h: a PUBLIC MEMBER of CShadingContext: Cl (3 floats per sample) of `light` at points[i] toward dir[i], the receiver at unit distance
bool CShadingContext::serviceEmitBoundLight(CShaderInstance *light, const LightFrame &frame, int n, const OrLightPoint *points, const float *dir, const float *time,
                           const uint64_t *keys, float *Cl, uint8_t *kept = nullptr);   // kept[i] = 1 when any entry keeps sample i (Cl[i] is their sum)
```

1. A guard, `EmissionStateScope`, saves `currentShadingState`, `inShadow` and the draw cursor, takes a state off the free list (or
   `newState()`) and makes it current. **Its destructor restores all of them and returns the state to the free list, on every exit**:
   success, a failed run or an early return. The previous state's fields are never written.
2. For each chunk of at most `maxGridSize()` samples, the state is set up with **the full list `shadeVolumeSegments()` uses**
   (`shading.cpp:690-790`, the model for a 0-D state of its own) plus what `fillPointKeys()` resets (`shading.cpp:1037-1045`):
   - `numVertices` = `numRealVertices` = m, `numUvertices` = `numVvertices` = 0, `SHADING_0D`, `numActive` m, `numPassive` 0, tags 0,
     `lights`, `alights`, `currentLight`, `currentGather`, `freeLights` null, `lightsExecuted` and `ambientLightsExecuted` false,
     `lightCategory` 0, `lightSideN` null, every `locals[a]` null, no lighting gate, `inShadow` false;
   - the call-site occurrence counters reset (`resetCallSiteOccurrences` / `resetDrawOccurrences()`), `irradianceBatch.reset()`, the
     draw cursor `drawCursor = {0, 0}`, and **`drawCursorDim` saved on entry, set to 0 and restored by the guard** (as
     `shadeVolumeSegments()` does at `:693` and `:788`);
   - **each chunk is wrapped in `memBegin(shaderStateMemory)` and `memBegin(threadMemory)` and ended with `memEnd`; `Cl` is copied out
     before the `memEnd`s**, so a chunk leaves no arena allocation behind;
   - every varying 0, then the nine globals from `points`, `Ps = P + dir`, `time` (also the shutter fraction), and
     `clearLightGlobals`;
   - `Ns` 0 and `costheta` -1, so that no construct culls the sample;
   - the point keys from `keys`, and a batch key from the light and the chunk's first key;
   - the shaded object null, the attributes `frame.worldAttributes`;
   - the state is the photon pass's in the points it also fixes (`SHADING_0D`, no lights, `Ns` 0), as `photon.cpp:170-236` sets its own.
3. `prepare`, `refreshMovingDefaults`, `illuminate`; `Cl` is read from the entry the run pushed and copied out.

The point key of sample i is `keys[i]` alone (a subpath root), never its place in the chunk. It answers `UNAVAILABLE` (returns false) only when there is no `LightFrame` (no `worldAttributes`), no area-light sampler, no shading state can be created (no services), or
the illumination hook is on (a photon pass, where the light constructs call the hook and push no entry).

**#294 (FR-019).** Only the service's entries call `refreshMovingDefaults`. `iterateBoundAreaLight`, `callAmbient`, `prepareAmbient`
and `runAmbientLights` are unchanged. `LightBound_MovingDefault294` pins three things:
- agreement at shutter fraction 0;
- a difference at fraction t > 0, equal to the space's motion at t;
- a header that says the expectation flips when #294 is fixed.

SC-003's agreement with `iterateBoundAreaLight` is claimed for static defaults only.
