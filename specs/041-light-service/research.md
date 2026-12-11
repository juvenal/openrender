# Research: Light Service (spec 041)

**Date**: 2026-12-09, revised 2026-12-10 (plan approval and a drift check). **Branch**: `041-light-service` at `dc6e599b` (base
`c37040e2`). **Baseline for the design**: `master` at `fc3977b0`. Of the twenty commits master has beyond the branch, the only edits
under `src/` (outside its tests) are `src/ri/texture/pointCloud.*`, `src/ri/core/map.h` (GitHub #122) and a comment in
`RSLCompile.h`. This spec edits none of them, so every source line number below holds on both trees. What master changed that this
spec must follow is in plan.md, "Drift". Nothing was built or rendered for this stage: every finding comes from reading the source.

Each item gives the decision, the evidence, and the alternatives that were rejected. "M" marks a fact measured or read in the source.
"D" marks a design decision, approved by the maintainer on 2026-12-10 (plan.md, "Decisions approved at the plan pause").

---

## R1. Where the service lives and how a context reaches it (FR-023, FR-024, D30)

**D (decision).** The code lives in a new directory, `src/libshader/lights/`, and is compiled into `libRSLRuntime`. It is listed in
`src/libshader/shading/CMakeLists.txt` the way `../closures/*.cpp` already are (M: lines 66-77). The directory sits under the existing
prefix `src/libshader/` → Shading in `tests/architecture/domain-map.txt:63` (M), so it needs no domain-map line and no allowlist line.

The service is a Shading class, `openrender::shading::CLightService`. One instance per thread is owned by `CHider` as a member and
installed in `CHider::CHider` with `context.setLightService(&lightService)`, next to the three installs already there
(`hider.cpp:28-30`, M: `setTracer`, `setIrradianceSampler`, `setAreaLightSampler`).

**Why in the constructor and not per frame.** The area-light sampler sets the precedent: its header says "installed only when the frame
has a bound light", but the code installs it unconditionally in the constructor (M, `hider.cpp:30`). Installing unconditionally means:
- one code path for every hider (Principle VIII rule 3);
- nothing runs unless a consumer calls the service.

The service draws nothing, writes no shading state and allocates nothing until it is called, so installing it is inert. FR-026 holds
by construction, and the byte oracle checks it (R14).

**The pieces that change per frame** come from the renderer core through a per-frame Shading object,
`openrender::shading::LightFrame`. The core sets it on every context with `setLightFrame()`, at the same place it already sets the
closure frame's pattern (`setClosureFrame(s_closureFrame)`, inside `beginFrame()`, M), but **at a later place: `renderFrame()`, near
`installFrameShadingTime()` and the `prepareToRender()` loop**, because the frame's lights are known only after the world block is
read (`beginFrame()` runs at `WorldBegin`). The core is the composition root, so this edge is allowed.

**Alternatives rejected:**
- *A `CRendererServices` member.* FR-023 forbids it (no services step).
- *The service reads the frame's lights through the hider.* The hider would have to read `CRenderer::allLights`, which extends DB-011
  (`photon.cpp:142` is an existing line). Forbidden by Principle VIII rule 8.
- *An interface the hider implements for the frame's lights* (shaped like `IAreaLightSampler`). It has the same DB-011 problem, and
  it gives the hider a job that belongs to the composition root.
- *One service per frame, shared by every thread.* The classic adapter runs in the calling thread's shading state, and the per-light
  wrapper cache is per thread. A per-thread object avoids locks, as `IAreaLightSampler` does.

**Domains touched (constitution rule 6):**
- Shading: the service, the kinds, the adapter entry points, the loader evidence.
- Hiders: `CHider` owns and installs the service.
- Renderer core: `LightFrame` and the frame mark (R7).
- Infra: the call sites in `sampling.h`.

Graphics State, Geometry, Transport and Scene Interface are not edited.

## R2. The light interface: a versioned C table, a registry, and the built-ins (FR-022, FR-013, D7, D8)

**D.** A strict C17 header, `src/libshader/lights/lightAbi.h`, defines:
- `OrLightKindTable`: `OrTableHeader` first, then name, aliases, `create`, `destroy`, `prepare`, `classify`, `sampleDirect`, `pdfDirect`,
  `sampleEmission`, `pdfEmission` and `evalEmission`;
- the batch records;
- `OR_LIGHT_ABI_VERSION`.

`lightAbi.hpp` is the C++ convenience header, and `OR_REGISTER_LIGHT(getter)` is the external registrar (the `OR_REGISTER_INTEGRATOR`
shape; the pending list is defined once, out of line, per gotcha 22/38).

The registry, `lightRegistry()` in `lightRegistry.{h,cpp}`, works like `bxdfRegistry.cpp` (M: lines 34, 83, 89):
- `TKindNameTable` holds the names (`common/kindRegistry.h`, M: line 40), with the name and alias rules of the hider, integrator and Bxdf
  registries;
- `checkPluginVersion`'s in-process overload checks the version (`pluginAbi.h:72`, M);
- `checkPluginTable` checks the `structSize` floor;
- a collision refuses the whole table.

There are ten built-in tables, each in its kind's own source file and reached through `registerBuiltinLights()` (the call-graph pattern of
`registerBuiltinHiders()`, gotcha 38, so a static link needs no `-u` anchor):
`point`, `spot`, `distant`, `rect`, `sphere`, `mesh`, `environment`, `classic`, `boundarea`, `rsl2`.

**The `rsl2` slot (FR-013).** It is a registered table whose `create` returns null after one `CODE_INCAPABLE` error naming spec 047:
"RSL 2.0 plausible lights are not available in this build (spec 047)". The service maps that null to `OR_LIGHT_STATUS_NOT_WIRED` and
never substitutes another kind.

**The tables are batched.** Every entry point takes a reference batch of `n` points in SoA layout, the shape `ClosureBatch` already has.
The reason is the classic adapter: it runs a light shader over the whole shading state, as `iterateLights` does, and SC-004's bit
identity needs exactly that. A per-point C table would force `n` separate light runs of one vertex each, and those would not even be
bit-identical, because `Du`/`Dv` in a light read neighbours (spec 059). The analytic kinds loop over the points themselves.

**The host is opaque.** Each entry receives an opaque `OrLightHost *`. For the built-ins it is the `CShadingContext`, which the
`classic` and `boundarea` kinds cast back; a future external kind (spec 051) treats it as a token it passes back to host callbacks,
which 041 does not add. Nothing in the C header names a C++ type.

**Alternatives rejected:**
- *A C++ abstract class only.* D7 and FR-022 require a C table from day one.
- *Per-point C entries.* Rejected for the bit-identity reason above.
- *Leaving the classic adapter and the bound light out of the registry.* FR-022 and the spec's Key Entities make them built-in kinds,
  and D8 says built-ins register through the same tables.

**Starting version: 1.0.0** (decision 1), the precedent of the Bxdf table (`bxdfAbi.h:20-21`, M). No light-kind table existed before,
and classic light shaders are an RSL construct, not a version of this interface.

## R3. The measures and conventions of the samples (FR-003, FR-004, FR-010, C-1)

**D.** Every direct sample carries `measure`, an enum with four values:
- `OR_LIGHT_MEASURE_DELTA`: there is no density. `pdf` is 0 and must never be divided by.
- `OR_LIGHT_MEASURE_SOLID_ANGLE`: sr^-1 at the reference point.
- `OR_LIGHT_MEASURE_AREA`: m^-2 on the emitter, in camera-space units.
- `OR_LIGHT_MEASURE_NONE`: the light has no sample here (status `NO_SAMPLE`, or an ambient or cone class).

Two more flags travel with each sample:
- `OR_LIGHT_FLAG_GEOMETRY_IN_CONTRIBUTION`: set for `boundarea` only (C-1, settled).
- `OR_LIGHT_FLAG_DELTA`: a delta light.

The selection probability is always its own field, `pdfSelect`. It is never folded into `pdf`.

The full table of fields, measures and units is in `contracts/light-service.md` §"Measures". `DEVNOTES_DETAILS/LIGHT_SERVICE.md`
(FR-029) quotes it, and `LightService_DocPaths` checks that it is there.

**The radiometric conventions of the C++ delta kinds equal RISpec 3.2's standard light shaders** (Appendix A; M: `shaders/pointlight.sl`,
`spotlight.sl`, `distantlight.sl` in this tree):
- `point`: `Li = intensity * lightcolor / r^2`.
- `spot`: `Li = intensity * lightcolor * pow(cosangle, beamdistribution) * smoothstep(cos(coneangle), cos(coneangle - conedeltaangle), cosangle) / r^2`.
- `distant`: `Li = intensity * lightcolor`, with the direction `-(to - from)` normalised.

The parameters keep the shader names (`intensity`, `lightcolor`, `from`, `to`, `coneangle`, `conedeltaangle`, `beamdistribution`) and
their RISpec defaults.

This gives a second, independent check for each delta kind: the C++ kind agrees with the classic adapter running the shipped shader at
the same points, within the measured float difference (`LightKind_AgreesWithShipped_{point,spot,distant}`, R13). RISpec 3.2 defines
these shaders, so the convention is RISpec's, not one this plan invents.

The non-delta C++ kinds use radiance `Le = intensity * lightcolor` (W m^-2 sr^-1):
- `rect`: a parallelogram given by `P0`, `edge1` and `edge2`; one-sided along `normalize(edge1 x edge2)` unless `twosided` is 1
  (assumption A4).
- `sphere`: `center`, `radius`; it emits outward from every point.
- `mesh`: the emitter set of a bound light (R9); one-sided along the emitter normal.
- `environment`: constant `Le` from every direction.

**Alternatives rejected:**
- *A solid-angle density for `boundarea` converted at the reference point.* That applies the geometry term twice (C-1, settled at
  clarify).
- *Folding `pdfSelect` into `pdf`.* §4.3 and FR-003 forbid it.

## R4. Sampling math: a new Shading file, reusing only bsdfMath.h's basis helpers (FR-012, D19)

**D.** The math goes in `src/libshader/lights/lightSampling.{h,cpp}`, in namespace `openrender::shading::lightmath`. It contains:
- **Spherical rectangle sampling** (Ureña, Fajardo and King 2013), for `rect` seen from in front. It gives exact solid-angle sampling
  over the projected rectangle, and `pdf = 1 / solidAngle`. A degenerate rectangle (area, or solid angle, below `1e-12`) gives
  `NO_SAMPLE`. A reference point behind a one-sided `rect` gets `NO_SAMPLE` and `pdf = 0`, documented so that a consumer never divides.
  A general parallelogram that is not a rectangle falls back to area sampling converted to solid angle, `pdf = r^2 / (A |cos θl|)`.
  **That fallback is a documented branch of the same kind with its own unit test, not a silent one.**
- **Sphere: cone sampling** of the visible cap from outside (`cosThetaMax = sqrt(1 - R²/d²)`, pdf `1 / (2π(1 - cosThetaMax))`). From
  inside or on the sphere it samples area uniformly over the whole sphere, converted to solid angle (`pdf = r^2 / (A |cos θl|)`), and the
  kind's documentation states this convention. That density is finite there (inside at distance `d` from the centre, `|cos θl|` is at least
  `sqrt(1 - d²/R²)`; on the surface `r = 2R |cos θl|`, so it is `|cos θl|/π`), and the contribution is zero, because the sphere emits outward
  only (A4). A sample that coincides with the reference point, and a zero radius, give `NO_SAMPLE`.
- **Uniform sphere directions** for `environment` (pdf `1/(4π)`, as acceptance scenario 4 states). There is no importance sampling,
  because the radiance is constant (F7).
- **Disk sampling** (concentric map) for an emission start from `distant` and `environment`. The disk is perpendicular to the direction,
  has radius `R_w` (half the diagonal of the world bound passed in, R7, read as `libshader::solarWorld()` reads it: an absent, empty or non-finite bound gives a diagonal of 1), and its centre is offset by `R_w` against the direction.
  `pdfPosition = 1 / (π R_w²)`.
- **Cosine-hemisphere** and **uniform-hemisphere** directions for the emission of `rect`, `sphere` and `mesh` (cosine) and of
  `boundarea` (uniform, R9).

Reused from `closures/bsdfMath.h` (M: lines 54, 70): `orthonormalBasis` and `sampleCosineHemisphere`. Nothing else is taken from it, and
`bsdfMath.h` is not edited (D19's library is not restructured).

Computation is in `double` with a `float` result, as `bsdfMath.cpp` does it, so that `pdfDirect` reproduces `sampleDirect`'s density bit
for bit: both call one `pdf()` function per kind, never two expressions of the same quantity.

**Alternatives rejected:**
- *Putting the light math in `bsdfMath`.* FR-012 forbids restructuring it.
- *Area sampling for every analytic kind.* FR-012 names solid-angle sampling of a quad and a sphere.
- *Geometry's area tables for `rect` and `sphere`.* FR-012 forbids it, and Shading cannot include Geometry.

## R5. Who draws: pure entry points plus a keyed helper (FR-001, FR-006, FR-007, §4.3)

**D.** `sampleDirect(ref, u)` and `sampleEmission(u)` are pure functions of their inputs: a `Sample3D` for direct, a `Sample4D` for
emission, as §4.3 shapes them. A consumer that has its own sequences passes its own numbers. A consumer that wants spec 039's
sub-streams calls the keyed helpers of `lightKeys.h`. Those take the identity and return the numbers. The service itself never calls
a generator.

The order of the keyed draws, stated in `contracts/sampling-keys.md`:
1. **Selection** (1D) is keyed by the point and the sample index only: site `kLightSelectSite`, with no light in the key.
2. **Position and direction** on the chosen light (2D) are keyed by the point, the light's key
   (`mix(shaderNameKey(name), instanceKey)` for a classic or bound light, exactly as `iterateBoundAreaLight` keys,
   `shading.cpp:2350`, M; for a seam light, the key it was given), and the sample index: site `kLightDirectSite`.
3. A **probe ray** gets `childKey(point, depth + 1, kLightVisibilitySite, lightKey32, k)`, the shape of `kAreaLightShadowSite`
   (`shading.cpp:2433`, M).
4. A **light subpath** has a key of this spec's own (R6).

`sampleDirect(ref, u)` is therefore exactly `selectLight(ref, u.w)` followed by `sampleLight(ref, light, {u.u, u.v})`. Both halves are
public, so a consumer that loops over the lights itself (the strategy of §6.4 "per-light direct evaluation") skips selection.

**Alternatives rejected:**
- *The service draws internally from a counter.* That is not a pure function, and a rerun at the same point would not repeat itself
  (the lesson of spec 057, `shading.cpp:2379-2380`).
- *One 3D draw keyed without the light.* FR-006 asks for the light in the key, and keying the 2D draw by the light keeps two lights'
  draws decorrelated when a consumer evaluates several lights at one point.

## R6. The call-site range and the light-subpath key (FR-006, FR-007)

**M (the sites in use):**
- `sampling.h:616-627` lists `0xFF11` and `0xFF12` (`photon.cpp`) and `0xFF20` to `0xFF22` (spec 057), and reserves `0xFF23` to `0xFF2F`.
- A grep of `src/` on master `fc3977b0` and in every worktree finds no value from `0xFF30` to `0xFF3F`: only `0xFF11`, `0xFF12` and
  057's range as sites, plus the byte masks `0xFF00` and `0xFFFF`.
- Spec 052's plan takes no site and leaves `0xFF30` to `0xFF3F` to this spec.

**D.** This spec reserves `0xFF30` to `0xFF3F`. The block is 16-aligned, the next one after 057's, and touches no shader site: the
compiler numbers shader sites from 0, and renderer sites sit above `0xFF00`.

| Site | Value | Use |
|---|---|---|
| `kLightSelectSite` | `0xFF30` | the 1D light selection of a direct query |
| `kLightDirectSite` | `0xFF31` | the 2D position or direction on the chosen light |
| `kLightVisibilitySite` | `0xFF32` | the probe ray key of an exact visibility query |
| `kLightSubpathSite` | `0xFF33` | a light-subpath start (selection, position and direction) |
| reserved | `0xFF34` to `0xFF3F` | spec 041 |

The constants are defined in `sampling.h` next to 057's, and the comment list gains one line per site naming spec 041.
`LightService_SamplingSites` (modelled on `AreaLight_SamplingSites`) checks four things:
- the values;
- the absence of overlap with `0xFF11`, `0xFF12` and `0xFF20` to `0xFF2F`;
- that every listed site is unique;
- that the comment names the owner of each site.

**Light-subpath key (the keying FR-006 requires).** A subpath does not descend from a camera, a cell or a child, so it gets a root of
its own:

```
subpathRoot(frame, seed, index) = mix(0x11A5ull, frame, seed, index)          // a SampleKey {full = path = root, pixelSampleIndex = -1}
selection                       = substream(root, 0, kLightSubpathSite, 0, 0, 1), dimension 0, index 0   // 1D, no light in the key
position, direction             = substream(root, lightKey, kLightSubpathSite, 1, 0, 1), dimensions 0 and 1, index 0  // two 2D draws
```

`frame` and `seed` come from `CShadingContext::samplingConfig()` (the frame's immutable `CSamplingConfig`). `index` is the consumer's
subpath index. `lightKey` is the light's key, as in R5 (its `instanceKey` is mixed in). The constant salt `0x11A5` keeps the root out of
the camera (`0xCA3E4A`) and cell (`0xCE11`) families. `pixelSampleIndex = -1` makes `substream()` seed from `full`, as a cell does.

**A bound light's emission sampling (FR-019)** keeps spec 057's photon-site keying: the position draw is
`substream(root, lightKey, kAreaLightPhotonSite, 0, 0, 1)`. The photon pass itself is unchanged (A7).

**Alternatives rejected:**
- *Reusing `0xFF23` to `0xFF2F`.* Spec 057 reserved them, and FR-007 forbids it.
- *A key derived from a camera sample.* It does not exist for a light subpath, and FR-006 forbids claiming it.

## R7. The frame's lights, the world bound, and `LightFrame` (FR-008 emission half, F7)

**M.**
- `CRenderer::allLights` is created in `beginRenderer()` and deleted in `endRenderer()` (`renderer.cpp:132-158`). It is **session-wide**:
  it accumulates across `FrameBegin`/`WorldBegin` blocks and holds every light ever bound, including lights that were never active.
- The photon hider reads all of it (`photon.cpp:142`). (`frameActiveLights` is a raw, non-owning list over the same instances; the world attributes the `LightFrame` carries are a counted reference attached in `beginFrame()` and released in `endFrame()` and, as a backstop, `endRenderer()` before `stats.check()`, the lesson of `81c03839`.) That is a latent multi-frame quirk of the photon pass. It is not a precedent this
  spec adopts, and A7 leaves the photon pass unchanged.
- `beginFrame()` runs at `RiWorldBegin` (`rendererContext.cpp:1181`).
- `renderFrame()` runs at `RiWorldEnd` (`:1219`), after every light of the world block is bound.

- `LightSource` is legal before the first `FrameBegin` (`VALID_ATTRIBUTE_BLOCKS` holds `RENDERMAN_BLOCK`, `ri.cpp:90`), and
  `attributeBegin()` copies the active-light list. Such a light stays active in every later frame, as does a frame block's pre-world
  light in each of that block's world blocks.

**D.** "Every light of the frame" means the lights bound since the previous frame ended **plus the lights already active at the
frame's `WorldBegin`**, each light once (decision 5):
- In `endFrame()`, which runs on every path including a frame refused or aborted by the transport pair check (gotcha 38, where
  `renderFrame()` returns at once), the core records `s_frameLightsMark = allLights->numItems`. It is 0 at `beginRenderer()`.
- In `beginFrame()`, which `RiWorldBegin` calls with the world's attributes, the core snapshots that attribute object's `lightSources`
  as `s_frameActiveLights`. A light an earlier statement switched off with `Illuminate` is not in the list, so it is not in the
  snapshot.
- In `renderFrame()`, on the main thread, after the world block is read and before any render thread starts (where
  `frameShadingTime()` is decided, gotcha 50), the core walks `allLights` once, in binding order, and takes the lights at or after the
  mark and the lights of the snapshot. One walk of the owning list gives each light once and one order: a light that is both, such as
  one bound before the first frame when that frame renders, is not listed twice.
- `LightFrame` also carries:
  - the world bound in camera space (`worldMin`, `worldMax`, from the core's world bound): "the bound passed in", F7;
  - `worldAttributes`, a counted reference to the attributes at `WorldBegin`, for R9's emission state;
  - `numSeamLights` and `seamLights` (R11), empty in production.
- It is set on every context with `setLightFrame()` **in `renderFrame()`, near `installFrameShadingTime()` and `prepareToRender()`** (not where the closure frame is set, inside `beginFrame()`: the lights are not known then), after the core has called `prepare` of each seam instance once on the main thread (a shared instance is never prepared concurrently), and released in `endFrame()`.

Tests: `LightService_FrameLights_MultiFrame` (each frame's own lights, a refused frame) and `LightService_FrameLights_SessionLight`
(a light declared before the first `FrameBegin`).

**Alternatives rejected:**
- *All of `allLights`.* It breaks FR-008 in multi-frame RIBs.
- *Only the lights bound since the previous frame ended.* A light declared before the first `FrameBegin` would light every frame and
  emit in the first one only.
- *The lights active in some attribute scope of the world block.* That needs a walk of every object's attributes. The snapshot at
  `WorldBegin` reads one list.
- *Reading the world bound from `CRendererServices::worldBmin()`.* F7 says "passed in", and a test double then supplies it without
  services.

## R8. The classic adapter: one shared light-run helper, a state of its own restored, entries in execution order (FR-014 to FR-018, SC-004)

**M (what `iterateLights` does per light, `shading.cpp:2237-2322`).**
- The prologue, once per call:
  - copy `lP` into `varying[VARIABLE_PS]` and `lN` into `ss->Ns`;
  - set `ss->costheta = lT`;
  - copy the tags into `ss->lightingTags`;
  - `SPublishedCounts` (the JIT reads the entry counts, GitHub #100);
  - `ss->freeLights = ss->lights; ss->lights = NULL`;
  - snapshot the `lightSideN` (a traced `shadow()` inside a light reads it, spec 056 and 060).
- Per light:
  - `clearLightGlobals`;
  - `memBegin`, `currentLightInstance`, `prepare`, `refreshMovingDefaults` (#285), `illuminate`, `memEnd`.
- After the loop: `lightSideN = nullptr`, then `currentShaderInstance = cInstance`.
- Each executed `illuminate`/`solar` construct pushes one `CShadedLight` at the head of `ss->lights` through `saveLighting`
  (`execute.cpp:58`), `jitIlluminateEnd` or `jitSolarEnd`. **No entry is pushed when the construct ended with `numActive == 0`**. The
  entry holds L in `savedState[0]`, Cl in `[1]`, Ol in `savedOl`, the per-point `lightTags` and `distant`.
- `illuminance` copies `savedState[0]`, `[1]` and `savedOl` into L, Cl and Ol for each point whose tag is 0 (`ILLUMINATION_COPYIN`,
  `shaderOpcodes.h:48`).

**D. One helper, not a copy.** (`SPublishedCounts` is owned by the scope until `endLightRun`; the closed-gate return and the `curLightingValid` test stay in `iterateLights`; `forService` nulls `freeLights` as well as `lights`, because `saveLighting` recycles `freeLights` nodes and overwrites their contents: classic-adapter.md.) The prologue and the per-light body move out of `iterateLights` into two private members of
`CShadingContext`:
- `beginLightRun(lP, lN, lT, numVertices, tags, counts, varying)`, which returns a `LightRunScope` that records what it overwrote;
- `runClassicLight(light, numVertices, varying)`, the five per-light lines.

`iterateLights` calls them, and so does the adapter entry `serviceRunClassicLight`. It is a refactor (decision 8): the statements and
their order stay, so what `iterateLights` computes is unchanged (FR-014). The byte oracle and the existing suite guard it (R14).

Only the adapter calls `LightRunScope::restore()`. It puts back exactly what the run overwrote:
- `Ps`, `Ns`, `costheta`, `lightingTags`, `lightsExecuted`, `lightCategory`;
- `lights` and `freeLights`. The entries the adapter collected are read before the restore and live in the thread's arena until the
  shading call ends;
- `lightSideN`, `currentShaderInstance`, `currentLightInstance`, `locals[ACCESSOR_LIGHTSOURCE]`;
- the state's `tags` and published counts (a light runs with the state's tags, `execute.cpp:497`);
- the L, Cl and Ol varyings (copied before the run).

So a later `illuminance` in the same shading call (an atmosphere, gotcha 48) sees the lighting cache exactly as it was.
`LightAdapter_StateRestored` checks every one of these fields byte for byte.

**D. What a sample is.**
- One sample per entry the light left, in **execution order**: the reverse of the list order, since entries are pushed at the head.
- A construct that left no entry (every point culled, `numActive == 0`) contributes no sample.
- A construct executed in a loop contributes one sample per execution.
- The count is the same for every point of the batch. Per point, a sample is valid only where the entry's `lightTags[i] == 0`; an
  invalid point has `NO_SAMPLE` with zero contribution (acceptance scenario US2-2).
- `count` and each sample's `ordinal` (its position in execution order) are returned, and FR-016's "count is part of the contract" is
  this definition: executions that left an entry.

**D. The values.** `L` is `savedState[0]` and `Cl` is `savedState[1]`, as `ILLUMINATION_COPYIN` copies them. `Ol` is `savedOl`.
`wi = normalize(L)`. `distance` is `length(L)` for an `illuminate` entry, and +∞ for a `distant` (solar) entry. The service reads the
entry with one function, `readShadedLight()`, written from the documented layout (gotcha 48). `__category`, and `__nondiffuse` and
`__nonspecular` through `CLightShaderData`'s indices (`shader.h`, M), are copied onto the sample.

**D. Classes.**
- `Ambient`: decided statically from `!(flags & SHADERFLAGS_NONAMBIENT)`. The adapter does not run such a light and returns the class
  with `NO_SAMPLE`.
- `Cone`: needs a new per-entry marker `CShadedLight::cone`. It is true when the entry was saved by the end of a `solar` with no
  arguments, or of a `solar(axis, angle)` with `angle > 0` at any active point.
  - The begin site knows this, and stores it in a new `CShadingState::solarCone` that the end site reads, the way the `distant` flag is
    passed.
  - It is written at **every** save site, fresh and recycled entries alike, because `ralloc` does not zero: `saveLighting`,
    `jitIlluminateEnd` (false), `jitSolarEnd`, the ambient entries of `callAmbient`, `prepareAmbient` and `runAmbientLights` (false), and
    the photon hook's entries (false).
  - A cone entry is returned with class `Cone`, its `L`/`Cl`/`Ol` filled for inspection, `measure NONE` and `delta false`, and it is
    never selected (R12).
- A `solar(axis, 0)` entry is `DeltaDirection`. An `illuminate` entry is `DeltaPosition`.

**D. Self-shadowing (FR-014, FR-021).** A new field, `CShader::lightVisibilityEvidence` (a `bool`), is set at load:
- **`.slo`**: a new field `SLOShaderInfo::declaresVisibilityBuiltin`, true when the module declares a function whose name begins with
  `op_shadow`, `op_environment`, `op_transmission` or `op_visibility`: the four builtins FR-014 names. It is computed for **every**
  module. The existing `declaresTimeBuiltin` looks for the same four names but cannot be used: the metadata reader fills it only in
  the `else` branch, for a module **without** the node `openrender.shader.timeglobals` (`llvmJitMetadata.cpp:162-185`, M), so it stays
  false for a light that reads `time` and calls `shadow()`. Its meaning is left alone (`sloTimeGlobals()` depends on it). No `.slo`
  format change is needed: the declarations are already in the module.
- **`.rslo`**: in `rslo.y`'s function resolution (`rslo.y:668-680`, M), a resolved name equal to `shadow`, `visibility`, `transmission`
  or `environment` sets `currentData.visibilityEvidence`, copied into the description next to `timeGlobals` (`rslo.y:2403`). All four
  are functions, never opcodes (M: `DEFSHORTFUNC` in `shaderFunctions.h:1972-1973, 2101-2102, 2247-2248` and `giFunctions.h:128-129`;
  none is a `DEFOPCODE`), so the functions branch sees every form, the four-point `shadow` included.

**The shipped lights in the class (M, by reading the sources):** `shadowspot`, `shadowarea`, `shadowpoint`, `shadowdistant`, `rayarea`,
`raypoint`, `raydistant`, `uberlight`, `mtorDirectionalLight` (`shadow`), `quadlight` and `spherelight` (`visibility`).

Neither loader changes what it stores for anything else, so no compiled byte and no `sloinfo` record changes. The field is not part of
the metadata API (`ShaderMetadata.h`).

**Alternatives rejected:**
- *A copy of the `iterateLights` prologue in the adapter.* It would drift: the published counts and the `lightSideN` snapshot are easy
  to miss.
- *A fresh shading state* (as `shadeVolumeSegments` makes). The light reads the receiver's varyings (P, N, s, t, I, ...), so a fresh
  state would have to copy every one of them to be bit-identical.
- *A new `SHADERFLAGS_*` bit for self-shadowing.* `flags` is a published shader property, so a separate field is safer.
- *Deciding `Cone` statically.* The angle can be varying and is known only at run time.

## R9. The bound classic light and the mesh kind (FR-011, FR-019, FR-020, US3)

**D. `boundarea`.** A second entry beside `iterateBoundAreaLight`, `serviceSampleBoundLight(light, info, u1, u2, out)`. It does what
one iteration `k` of that loop does (`shading.cpp:2378-2400`, M), with the caller's draws:
1. `sampleEmitters`;
2. the composite varying table;
3. a 0-D run of the light;

and adds **`refreshMovingDefaults` on the composite at `ss->shutterFraction`** (FR-019). It does not apply `V / (n pdfA)` and it does
not probe visibility (visibility is its own query, R10).

It returns `Cl` unscaled (the shader's own geometry term is inside it: Decision A, C-1), `pdf = pdfA = 1 / totalArea`,
`measure AREA`, `GEOMETRY_IN_CONTRIBUTION`, and the emitter point's record (the nine light-surface globals). It uses the same receiver
skip (`receiver->areaLight == light`: the light is not eligible for its own emitters) and the same controls (`off`, zero area: not
eligible).

The light shader's entries are collected and the state restored as in R8, so `iterateBoundAreaLight`'s body is not touched at all
(FR-014, FR-019).

**The #294 consequence.** For a default in a moving named space, the service's `Cl` reads the space at the point's shutter fraction,
while `iterateBoundAreaLight` reads it at shutter open. `LightBound_MovingDefault294` pins the difference:
- the two agree at shutter fraction 0;
- they differ at a fraction above 0 by the closed-form motion of the space;
- the test's header says it is expected to change when #294 is fixed.

That fix is not here (FR-019).

**Emission of `boundarea`** (decision 3). The emitted value is the shader's `Cl` with the receiver at unit distance
(`Ps = P + direction`), the photon pass's convention, so it carries the emitter cosine and the sample carries
`GEOMETRY_IN_CONTRIBUTION`. The position is drawn by area and the direction uniformly on the hemisphere about the emitter's `N`.

**The state emission runs in** (decision 9). A light subpath starts in a rendering loop, outside any shading call, so emission does
not use the state of one. Nor can it ask whether there is one: a hider's context holds a state for the whole frame
(`updateState()`, `shading.cpp:1963`, M), so `currentShadingState` is never null there. `serviceEmitBoundLight` therefore takes a 0-D
state of its own from the free list, as `shadeVolumeSegments` does (`shading.cpp:674-790`, M), fills it as the photon pass fills its
own (`photon.cpp:170-236`, M), and puts the previous state back from a guard's destructor, on every exit. There is one path, inside a
shading call or outside, so both give the same answer.

Three things the state of a shading call would have supplied are supplied explicitly:
- **The draws' identities.** The caller passes one key per sample (the subpath root of R6). A light that calls `random()` or traces
  then draws the same numbers wherever it is asked.
- **The attributes** a shader's builtins read: `LightFrame::worldAttributes`. The photon pass likewise uses the attributes the core
  gives it, not a surface's. The shaded object is null, which the services answer as "not found" (gotcha 28).
- **The receiver's cone.** `Ns` is 0 and `costheta` is -1, so no `illuminate` or `solar` culls the sample, as under `illuminance(P)`.

A batch of any size is run in chunks of at most `maxGridSize()`.

**Evaluating emission at a point** (decision 2). `pdfEmission` and `evalEmission` take an `OrLightPoint` record, the nine light-surface
globals, for every kind. The sample returns one and a hit can fill one, so nothing is intersected inside the service.

**D. `mesh`.** Its one parameter is an emitter-set identity: the identity of a bound light whose emitter set it samples, a
`const CShaderGroupRefTarget *` passed through the seam (R11). It samples through the existing `IAreaLightSampler`, unchanged:
`areaLight()` for `totalArea`, `sampleEmitters()` for the point. So `CEmitterSet::sample` really is reused (FR-011), with no new
interface and no new allowlist line.

Its radiance is its own (`Le`, one-sided). The density is converted to solid angle at the reference point:
`pdf = (r² / |cos θl|) / totalArea`, which gives `NO_SAMPLE` at grazing angles or behind the emitter.

In the in-process tests, an `AreaLightSource` scene supplies the identity. The bound light itself is switched off by
`Attribute "arealight" "string mode" ["off"]` on the receiver, so only the seam light lights the receiver. A unit test also drives the
kind with an `IAreaLightSampler` double (US1-5 chi-square: triangles of very different areas, counted by which triangle holds the
sampled point, in the in-process render that uses the real `CEmitterSet`).

**Alternatives rejected:**
- *A new sampler interface for meshes.* `IAreaLightSampler` already has the shape FR-011 names.
- *A mesh light with its own triangle list.* That reimplements the 057 sampler, which FR-011 forbids.

## R10. Visibility (FR-021, US5, A2)

**D.** `CLightService::visibility(ref, samples, quality, out)` gives one answer per (point, sample). The decision rules are in
`contracts/visibility.md`:
- **C++ kinds, `boundarea`, and classic lights with no visibility evidence**:
  - Exact probe: `libshader::occluded(context, &ray, excludeLight)` (`traceCalls.h:46`, M), with ray flags
    `ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE` and the bias rule of `iterateBoundAreaLight`;
  - `excludeLight`: the bound light's identity for `boundarea` and `mesh`, null for the others;
  - result: transmittance 0 or 1 per channel (A2), `quality Exact`, `valid true` for either request.
  - Segment: from the reference point to the sample's point; for a delta position, to the light position; for a distant or
    environment sample, to the world bound's exit along `wi`, the rule of spec 056 for a ray with no finite end.
- **Classic lights with visibility evidence**: no probe and transmittance 1 (the shadow is already inside `Cl`); `quality Approximate`;
  `valid = false` against `Exact` and `valid = true` against `Approximate`.
- **No tracer installed** (a double, the imager): `quality Approximate`, `valid false` against `Exact`. It is never answered `Exact`.
- **Ray depth**: the probe runs at `currentRayDepth + 1`. At the trace max depth it is not traced, and the answer is `valid = false`
  for `Exact` and transmittance 1 for `Approximate`, the rule of 060's traced `shadow()` at max depth. **The service must test the
  limit itself**: `CHider::occluded()` reports "unblocked" past the maximum depth (`probeRefused`, `trace.cpp`), which would make an
  `EXACT` answer silently wrong. It reads `Option "MaxRayDepth"` through `getAttribute` (`rendererShadingServices.cpp:240,445`, no
  services step) and compares `rayDepth() >= max` before probing; with no answer from the services it probes as normal.

The probe has no volume step (`occluded` never runs one, spec 056) and costs no ray when `quality` is `Approximate` and the light is
self-shadowing.

## R11. The test seam that gives spec 042 C++ lights with no RIB route (FR-027, B1)

**D.** `CLightService` is not the seam; `LightFrame` is. A test or a consumer double builds seam lights through the registry and puts
them on the frame:

```cpp
// lights/lightSeam.h: C++ only, not installed (not in OPENRENDER_PUBLIC_HEADERS), in libRSLRuntime
namespace openrender::shading {
    struct SeamLight { const OrLightKindTable *kind; OrLightInstance *instance; uint64_t key; };
    // Creates an instance of a registered kind from a parameter list (name, type, values), camera space; nullptr and one error on failure
    SeamLight makeSeamLight(const char *kindName, int numParams, const OrLightParam *params, uint64_t key);
    void destroySeamLight(SeamLight &);
    // Process-wide test hook, null in production: when set, the core appends its lights to every frame's LightFrame
    void setSeamLightProvider(ISeamLightProvider *provider);
}
```

The provider is a process-wide pointer, like `setDefaultClosureConsumer`: a test sets it, and production never does. The core asks it
in `renderFrame()` while it builds `LightFrame` (R7). An in-process test can then render a RIB scene whose receivers see C++ lights.
A unit test with no renderer builds a `LightFrame` by hand and sets it on a context.

**Seam lights are eligible at every reference point** (decision 7). They have no attribute scope, no category and no `Illuminate` state, and come
after the classic lights in the eligible order. This bypass of FR-008's scope rules is documented in the contract and in
`LIGHT_SERVICE.md`.

Nothing reachable from RIB sets the provider: `LightService_NoRibRoute` greps `src/ri/parse` and `src/ri/render` for the setter and
checks that a `LightSource "point"` RIB still means the shader named `point`, which does not exist, so it fails as today.

**Alternatives rejected:**
- *A RIB route.* F1 settles it: none in 041.
- *A public API.* The facade of 052 must not expose how lights run (052 FR-023), and a public seam would freeze an internal shape.

## R12. Eligibility and selection (FR-008)

**D.** `eligibleLights(ref)` returns the lights of `currentShadingState->currentAttributes->lightSources` in RIB order (gotcha 24: copies
keep RIB order) whose category matches the query's category, by **the same function** `iterateLights` calls (the `saveCat` block of
`shading.cpp:2280-2295`, M, moved unchanged into `libshader::lightMatchesCategory`, tasks.md Phase 6). With no current shading
state (`currentShadingState` or its `currentAttributes` null; `shade()` restores `currentAttributes` on exit, so a hider's loop sees
null) the eligible set is the seam lights only. Two kinds of light are left out:
- a light switched off with `Illuminate`, which is already absent from `lightSources`;
- a bound light, for a receiver among its own emitters.

The seam lights follow (R11).

Each eligible light carries a **class**: `DeltaPosition`, `DeltaDirection`, `Area`, `Infinite`, `Ambient`, `Cone` or `NotWired`.

**Default selection is uniform over the eligible lights whose class can give a sample**: every class except `Ambient`, `Cone` and
`NotWired`. `pdfSelect = 1/m`, where m counts those lights, and `u.w` picks `floor(u.w * m)`, clamped. The others are listed with their
class, are never selected, and are never returned as a zero sample (FR-016, decision 4). 041 has no entry point for an ambient
light's `Cl`.

A consumer may pass its own non-negative weights, one per eligible light. Selection then follows the normalised weights through a
CDF, and `pdfSelect = w_i / Σw`. All-zero weights give `NO_SAMPLE` for every point.

**Alternative rejected:** *selecting over every eligible light.* Selecting an ambient light returns no sample and no density.

## R13. Tests, labels, closed-form probes, thread identity and the sweep (FR-028, SC-001 to SC-010)

**D.** The new label is `light_service`, with sub-labels named in `contracts/tests.md`. Monte Carlo tolerances follow spec 035's method:
- each check runs `N` independent batches and measures the standard deviation of the estimator;
- the tolerance is `k σ / sqrt(N)`, with k = 5 and N recorded in the test;
- no tolerance is chosen by eye, and none is widened later.

The in-process harness, `tests/lights/lightHarness.{h,cpp}` (the static library `light_harness`, built unconditionally from tasks.md Phase 2; its recorder is mutex-guarded and keeps the first `numRealVertices` points of each batch):
- installs a closure-consumer double as the process default (`setDefaultClosureConsumer`, spec 035);
- renders a generated RIB in-process, with a `Bxdf "diffuse"` and `closuremode "closures"`. Under `closures` the surface step does not
  run lights, so at `consume` no light has run in this shading call;
- in `consume`, calls the service for the batch and records the answers in a map keyed by (point key `full`, light key, ordinal, k).

That gives SC-003, SC-004 and SC-006 at render level with no RIB route.

**SC-004's reference is an independent run.** The harness renders the same scene twice, each time in a fresh session:
- once calling the adapter;
- once calling the public `iterateLights(P, N, costheta, ...)` and reading `ss->lights` with the test's own reader of the documented
  layout.

Each side is then the first light run of its shading call, with the same draw state, so `random()` in `spherelight` and `quadlight` and
the point-keyed rays of the `ray*` lights see the same streams. The two maps must be equal bit for bit.

**Thread identity** is a test of the in-process harness at `-t:1` against `-t:4`, on reyes, zbuffer and raytrace, comparing the sorted
maps, never results in call order.

**No new `DeterminismSweep_` entry.** The sweep drives `orender` (`tests/visual/CMakeLists.txt:1632-1667`, M), and `orender` cannot
reach a consumer of the service, because 041 has no RIB route and no consumer (FR-025, FR-027). A sweep entry would render exactly what
the existing scenes render.

The sweep's part is the inertness oracle: the **existing** sweep (1028 entries, `-j2`) must pass with the same entry list and results as
the starting tree. The three in-process thread-identity tests take the `determinism` label, so the default set goes from 169 tests to
172 (decision 6; a proposed CLAUDE.md edit). Both counts were read from a build tree configured on 2026-12-10 at master's level (M).

**Scratch files.** Master's everyday test `TestTmp_NoRawTmp` (GitHub #56) fails on any test source under `tests/` that names
`mkdtemp`, `mkstemp` or a `"/tmp` path. Every test of this spec uses `ScopedTempDir` (`tests/support/scopedTempDir.h`) or its own
working directory in the build tree. The header is on the branch since the merge of master `fa62c81b` (the branch tip is `84270f42`).

## R14. The inertness oracle (FR-026, SC-009, US7)

**D.** Spec 058's oracle (`specs/058-camera-ray-type/tools/oracle.py`, itself a copy of 054's) is copied to
`specs/041-light-service/tools/oracle.py` with `SPEC` pointed here. Its records go in `specs/041-light-service/oracle/`. The baseline is
recorded on the starting tree **before the first source or test edit**: the branch tip `84270f42` (master `fa62c81b`
merged), with the commit recorded in `base-macos.commit.txt`.

After the change, with no consumer:
- every image, data file and hash of the oracle's 1144 scenes is identical;
- every pre-existing test passes with no reference re-captured and no threshold changed;
- the determinism sweep's entry list and results are identical;
- `-L architecture` passes with no new allowlist line;
- the bytes of the 138 shaders are unchanged (`Shaders_BytesUnchanged`, `Compiler_Bytes137`: no compiler file is edited).

All of this is checked on macOS and on Linux.

## R15. Linux validation (SC-009, constitution VI)

**D.** In the last phase, the implementing agent validates over ssh on the Ubuntu 24.04 VM (GCC 13, `-Werror`), in a per-spec tree,
`~/Projects/Development/CLI/openrender-041`, never the main tree:
1. Sync the git-tracked files with `rsync -rlpc --files-from=<(git ls-files)`, with checksums and without `-t`, which avoids the mtime
   trap.
2. Remove by hand any file the branch deleted.
3. Compare a SHA-256 over the tracked files on both machines.
4. Build and test with the remote `~/.claude/bin/cpujob -j2`.
5. In a reused tree, check the CMake cache for the options this spec's tests need.
6. Record the Linux oracle baseline, `base-linux.json`, on the starting tree before the first edit is synced.

Known GCC 13 traps to avoid in new code:
- `std::sort` on tiny fixed arrays (`-Warray-bounds`): the CDF of `mesh` and of custom selection weights uses a hand-written loop;
- `int` against unsigned flags (`-Wsign-compare`): the `measure` and `flags` fields are `uint8_t`/`uint32_t` and compared as unsigned.

## R16. RISpec 3.2

- **`LightSource`, `AreaLightSource` and `Illuminate`** (RISpec 3.2 §4.1.3, §5.5) keep their meaning; no statement is added.
- **`illuminate` and `solar`** (§12.2, §15.6) are what the adapter wraps, unchanged:
  - the `L` and `Cl` it returns are the ones `illuminance` reads (§12.3);
  - the cone and back-face cull of `illuminate(P, axis, angle)` is the light's own and is respected through `lightTags`.
- **Ambient lights** (§15.6, `ambient()`) are a separate class, consistent with RISpec, which sums them only through `ambient()`.
- **The standard light shaders** (Appendix A) fix the conventions of the C++ delta kinds (R3).
- RISpec defines no light pdf, no emission query and no visibility quality. Those are openRender's own contract, documented as such in
  `LIGHT_SERVICE.md`.
