# Feature Specification: Direct Integrator

**Feature Branch**: `042-direct-integrator`
**Created**: 2026-12-14
**Status**: Clarified 2026-12-15 (clarify stage); plan decisions M1 to M8 taken 2026-12-15 (see "Session 2026-12-15, plan decisions"); no NEEDS CLARIFICATION marker and no open decision is left; starting tree `3a332e31` (master)
**Input**: GitHub issue #81 (new capability, layer L6d, the PBR milestone, "Spec 042: direct integrator on reyes, zbuffer and raytrace"); the maintainer's task of 2026-12-14; `DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` section 1.2 (compatibility matrix), section 5 (integrator API: lifecycle, work units, capability negotiation, services, shading points, exact versus approximate visibility, transport facade), section 6 (the direct integrator: pipeline, estimators, pseudocode, lighting strategies, validation tests), section 8.1 (shading rate) and decisions D1 to D6, D13, D15 to D21, D28 and D30 (D1 to D30 as context); issue #324 (spec 062: MIS weighting is 042's, and 042 defines the pdf contract 062's environment light is tested against). Base: `master` at `3a332e31`, with specs 030 (hider and integrator registry), 035 (closure tree, BSDF, `Bxdf`), 039, 041 (light service), 054 (`ShadingRate` in every hider), 056, 057, 058 and 060 merged. Downstream: 050 (path tracer), 062 (environment light), 036/049 (closure-capable shaders).

## Clarifications

### Session 2026-12-15

The maintainer answered nine questions, each with the recommended option.

- Q: Does D20 (lighting per visibility sample) hold on reyes and zbuffer? -> A: Yes, on all three camera hiders. The plan MUST prove a reyes and zbuffer design before tasks, with raytrace delivered first; if no design is found, the plan stops and asks the maintainer to amend D20 (FR-030).
- Q: Which intensity convention? -> A: The RSL convention. Every light contribution is multiplied by pi, so `Bxdf "diffuse" "Kd" [k]` lights exactly as `Surface "matte" "Kd" [k]`. Emission is added unscaled (FR-012).
- Q: Does `direct` sample the BSDF and use MIS? -> A: Yes. One BSDF-sampled direction per light sample for a non-delta light, weighted by the power heuristic, traced only to find the emitter it hits. A tracer query that finds the emitter a ray hits is allowed (a MINOR services step if needed) (FR-034, FR-035).
- Q: What is the D6 option? -> A: `Option "shade" "string surfacefallback"` and the same `Attribute`; values `emission` (default), `hybrid`, `error`; the attribute wins. `error` reports one `CODE_INCAPABLE` per shader per frame, sets `RiLastError` (`orender` exits -1) and renders the default surface (FR-017, FR-019).
- Q: Does a built-in Bxdf emit? -> A: Add the built-in Bxdf `emissive`: a `uniform_edf` tree with a `color emittance` (FR-052).
- Q: Who casts shadows? -> A: Only objects with `Attribute "visibility" "int transmission" [1]` (the rule of spec 057); documented (FR-011).
- Q: How many samples per light? -> A: Every eligible light is sampled. A delta light takes 1 sample; a non-delta light takes `n` from `Integrator "direct" "int lightsamples"` (default 1). Spec 057's `arealight` count is not reused; its `off` is honoured (FR-013).
- Q: Ambient lights under `direct`? -> A: Skipped, with one notice per frame (FR-016).
- Q: Volume shaders? -> A: The split rule: `Atmosphere` unchanged; `Interior` and `Exterior` apply only to rays a `Surface` shader spawns; a `Bxdf` object with a volume shader gets one notice per frame, until VDF closures (FR-021).

Questions settled by the code or a recorded decision, not asked:

- A `Bxdf` under `classic` (Q8): IR-026 stays the permanent rule of that cell. Evidence: D2 and FR-038 (`classic` byte-identical) and the existing behaviour (substitute surface, one warning per Bxdf name per frame).
- `photon` with `direct` (Q7): refused by the existing pair check (`CODE_LIMIT`, no output). Evidence: D26, D28 and the 030 pair check.
- The zbuffer row (Q6): a cell like the others, lighting at time 0, no AOV channels beyond today's. Evidence: spec 054 RQ5.
- The corner closure-tree rule (Q13): as FR-031. Evidence: D20 ("detail confirmed at 054 clarify").
- The plastic tolerance (see the Clarifications): recorded at the first measurement, approved by the maintainer when recorded, never widened. Evidence: the standing rule against widening thresholds (FR-039).
- The consumer-contract amendment and the sample-point shading scope (Q14, FR-050, FR-051): required. Evidence: C-1 and C-2 (`closureConsumer.h` forbids the calls and gives no output; classic and bound lights answer `UNAVAILABLE` outside a shading call). The maintainer approves the amended headers at the plan's pause.
- The capability names and the sample-site block (Q15): taken as written, re-checked at plan against `0xFF40`-`0xFF4F`.

### Session 2026-12-15, plan decisions

The plan put eight decisions to the maintainer; each was answered with the plan's recommended option (record: `plan.md`, "Decisions record").

- M1 (FR-030, D20 kept as written): the deferred bucket-end design is approved. The first task of the reyes phase is a measured prototype; the implementer stops and reports if reyes direct takes more than 2x raytrace direct's time or more than 2x classic reyes's peak RSS.
- M2 (FR-035): the emitter a BSDF-sampled ray hits is found on the light's own sampling tables (`CEmitterSet::intersect`, reached through `IAreaLightSampler::intersectEmitters` with a default body), with the existing `occluded` probe for visibility; `kRendererServicesVersion` steps 2.9.0 to 2.10.0 (additive).
- M3 (FR-034, FR-051): light ABI 1.0.0 to 1.1.0, an optional `evalDirect` slot, and `CLightService::evalLight`.
- M4 (FR-050): `IClosureConsumer` is amended (`Os` and optional `Ci`/`Oi` outputs in `ClosureBatch`, the light service and the sample-point scope permitted from `consume`, a frame consumer slot).
- M5 (FR-002): the transport services (`OrTransportServices`) and the film (`OrTransportFilm`) are C tables now; spec 064 extends them.
- M6 (US5 AS3, SC-006): the diffuse-only plastic comparison is held at the noise tolerance; the full-plastic tolerance is recorded at its first measurement (the raytrace phase), that task stops for the maintainer's approval, and the value is never widened afterwards.
- M7 (FR-015): a grid that is full holdout at every vertex takes the matte path; a partial holdout scales the radiance only, with one notice per frame.
- M8: two moves are pre-approved and recorded in `validation.md` by the implementer: the re-capture of `declared_set.txt` (126 to 127 variables, the `surfacefallback` line) and the edit of `tests/lights/check_doc_paths_mutation.cmake:160` (1.0.0 to 1.1.0). Any other re-capture or test edit still stops.
- Three more moves are pre-approved (maintainer, 2026-12-15, tasks-stage Q1 a) as by-construction consequences of M2 and M3, with the same recording rule: `tests/lights/light_layout_c17.c` (light ABI 1.0.0 to 1.1.0 and the new `OrLightKindTable` size: T054a), `tests/lights/test_light_abi_layout.cpp` (the same step: T054b) and `tests/lights/test_light_no_services_step.cpp` (services 2.9.0 to 2.10.0: T056a). The existing items that move are therefore nine files: `declared_set.txt`, `check_doc_paths_mutation.cmake`, these three, and the four of the next bullet. Any other re-capture or test edit still stops (the standing stop of T042 and T016).
- Four more edits are pre-approved (maintainer, 2026-12-15, analyze Q1 A), because the 1.1.0 and 2.1.0 steps break existing tests by construction, with the same recording rule: `tests/unit/registry/integrator_doubles.cpp` and, in the lights tests, `light_registry_testkind.cpp` and `test_service_selection.cpp` (each positional table gains the new trailing `nullptr` member, `render` or `evalDirect`: T043a, T054c; only if the build under `-Wall -Wextra -Werror` reports the missing initialiser); `tests/lights/test_light_registry.cpp` (`newerMinor` registers 1.1.0 as "a newer MINOR", which is the host's own version after the step: it becomes 1.2.0: T054d); and the `version` and `history_row` mutations of `tests/lights/check_doc_paths_mutation.cmake` (lines 122 to 127, retargeted to 1.2.0: T058a, beside M8's edit of line 160).
- Recorded at analyze (2026-12-15): US6's vehicle is a set of test Bxdf tables registered with `registerBxdf`, as Phase 7 of `tasks.md` has it, not the `cldbl` closure backend: under `direct` a `Surface` object takes the fallback colour path (FR-018, FR-020), so `cldbl`'s trees never reach `direct`. US6's independent test and SC-009 are worded to match.
- Recorded with them: the atmosphere-order fix (FR-021). `shade()` runs the atmosphere before the closure trees are delivered, so a `Bxdf` batch's atmosphere would fog `Ci = 0`; under `direct` it runs on the lit colour (after a consumer's outputs on the per-hit path; on a staging buffer inside the sample-point scope, before the final colour, opacity and `Ci` channels are written, on the deferred paths), and classic order is unchanged.
- Correction to the starting point: #158 is merged on master (`64907f9b`); #144, #202 and #166 are in progress in the bug-fix session, and master is merged into the branch before implement.

## User Scenarios & Testing *(mandatory)*

### Measured starting point (2026-12-14, master `3a332e31`, by reading the source and the documents; nothing was built or rendered for this stage)

- **Only `classic` exists, and no integrator is ever called while rendering.** `src/ri/transport/builtinIntegrators.cpp` registers `classic`. The integrator table (`integratorAbi.h`, version 2.0.0) has `configure`/`prepare`/`finish`; `OrTransportHost` and `OrIntegratorFrame` hold `structSize` only; `renderFrame()` does not call the integrator ("not called in 2.0.0"). The header's history row says spec 042 is expected to append `render` and the host services as a MINOR step. Today's transport (the shader's own `illuminance`, `trace`, `gather`) stays inside Shading.
- **Capabilities.** `capability.h` has five names (`rasterization`, `display-output`, `display-channels`, `deep-shadow-output`, `illumination-hook`) and reserves `ray-intersection`, `ray-occlusion`, `light-sampling`, `light-emission-sampling`, `surface-closures` and others. What hiders provide today: reyes `rasterization`, `display-output`, `display-channels`, `deep-shadow-output`; zbuffer `rasterization`, `display-output` (no AOV channels); raytrace `display-output`, `display-channels` (no `rasterization`); photon `illumination-hook` only. No hider provides a reserved name and no integrator requires one.
- **The light service exists and has no consumer.** `CLightService` (spec 041, light ABI 1.0.0) is installed on every hider's context. It answers batched direct and emission queries (a reference batch in, structure-of-arrays out) for ten kinds, with measures and selection densities that are separate fields, and visibility queries that answer `APPROXIMATE` with `valid` false rather than silently unblocked. There is **no RIB route** to a C++ kind (041 FR-027): a scene reaches the `classic` adapter (any `LightSource` shader) and the `boundarea` kind (`AreaLightSource`); C++ kinds are reached only through the test seam. **C-1:** a bound light's `Cl` already carries the emitter cosine and 1/r^2 and its density is `1 / totalArea` (measure `AREA`); no solid-angle density is given, and MIS is left to this spec. Outside a shading call the classic and bound kinds answer `UNAVAILABLE`.
- **The closure consumer exists, and no integrator is it.** `IClosureConsumer::consume(context, batch)` (spec 035) receives one tree per real shaded point, once per batch, on the shading thread, before the arena is released. The batch record is read-only, has no output for a computed radiance, and the header forbids the consumer from calling the context's shading entry points (`iterateLights` is named). Four built-in Bxdfs exist (`diffuse`, `plastic`, `conductor`, `dielectric`); **none emits an EDF** and no shipped shader is closure capable (spec 036), so no RIB scene produces an `uniform_edf` component today. Interim rules IR-017, IR-018 and IR-026 are the behaviour of a non-capable `Surface` under `both`/`closures`, of `closures` with no consumer, and of a `Bxdf` with no consumer (the substitute surface).
- **Units differ by pi.** The built-in `diffuse` lobe is `f = 1/pi` (`bsdfComponents.cpp`). RSL `diffuse()` accumulates `Cl * max(0, N.L)` with no `1/pi` (`DIFFUSEEXPR`), and `plastic.sl` adds `Ka * ambient()`, which a `Bxdf` has no lobe for. RSL `specular()` is `(N.H)^(10/roughness)` (`specularTerm.h`); the built-in plastic's gloss is a GGX microfacet with `alpha = roughness`. Equal inputs therefore do not give equal images by construction.
- **D20 and spec 054.** Under `classic`, lighting lives in `Ci`, produced per grid vertex (REYES, zbuffer) or per cell (raytrace camera hits) and interpolated. Spec 054 provides the hit-to-cell mapping (cell identity, corner indices, weights; its FR-063) and records as binding for this spec that lighting under a Bxdf integrator is per visibility sample and that the corner closure-tree rule is this spec's (054 FR-063, FR-070; 035 A6). No rasterizer hook lights a point at a visibility sample today: `stochasticQuad.h` and `zbufferQuad.h` interpolate vertex colours.
- **Shadows.** A probe ray is blocked only by objects with `Attribute "visibility" "int transmission" [1]` (spec 057 FR-023, a maintainer decision); the default attribute flags do not set it.
- **Sample sites.** `src/common/sampling.h` lists `0xFF20`-`0xFF2F` (057) and `0xFF30`-`0xFF3F` (041); the brief of #324 asks for `0xFF40`-`0xFF4F`. Nothing is reserved for this spec.
- **Open bugs in this territory.** #158, #166, #144 and #202 (the maintainer's 042 blockers; all open at this stage; corrected 2026-12-15: #158 is merged on master, `64907f9b`), #294 (a bound light's moving-space defaults, pinned by `LightBound_MovingDefault294`), #279 (cell grids shade vertices no ray sees).

### What the maintainer's plan requires (the target)

`Integrator "direct"` is the first integrator that renders a frame itself: closures evaluated against the light service's samples, plus EDF emission, **no secondary bounces**, on every camera hider (reyes, zbuffer, raytrace) (D1, D3). Hider = visibility, integrator = transport: a hider hands the integrator shading points, the integrator never rasterizes (reference 1.1). A `Surface`-only object under a non-classic integrator renders by D6 (emission by default; hybrid and error selectable; under `direct` emission and hybrid render alike). Every hider x integrator x {`Surface`, `Bxdf`} cell renders or fails with an explicit diagnostic (D28). `classic` stays the byte-identical default (D2).

### User Story 1 - A `Bxdf`-bound object is lit by the scene's lights under `Integrator "direct"`, on every camera hider (Priority: P1)

A scene author writes `Integrator "direct"`, binds `Bxdf "diffuse"` or `Bxdf "plastic"` to an object and lights it with the lights they already have (`LightSource` shaders, `AreaLightSource`). The object is lit by every eligible light with its shadows, with soft shadows from area lights, identical at any thread count, on `reyes`, `zbuffer` and `raytrace`.

**Why this priority**: it is the issue's first scope line and the reason the integrator exists.

**Independent Test**: raytrace alone (per-hit lighting is the simplest hider) with a diffuse sphere on a plane under one point light and under one bound quad light; the pixel values equal the closed form within the measured noise. The reyes and zbuffer rows then reuse the same scenes.

**Acceptance Scenarios**:

1. **Given** a `Bxdf "diffuse"` plane and a classic point light, **When** it renders, **Then** a pixel's value equals the closed form (the convention of FR-012) within the measured noise, with no shadow-ray noise (a delta light is one sample).
2. **Given** a bound quad light and a diffuse plane, **When** it renders, **Then** the irradiance equals the closed form of spec 057's probes within the measured noise, and an occluder carrying `Attribute "visibility" "int transmission" [1]` casts a soft shadow.
3. **Given** several lights in the attribute scope of the object, **When** it renders, **Then** the contribution is the sum over the eligible lights, with the eligibility, `__category` and `Illuminate` state that `illuminance` applies.
4. **Given** the same scene under `-t:1` and `-t:4`, **When** both render, **Then** the images are byte-identical.
5. **Given** a light that traces its own shadow (a `shadowspot`), **When** it lights a `Bxdf` object, **Then** its `Cl` is used as the shader computed it and the light is not tested a second time.

---

### User Story 2 - The compatibility matrix: every cell renders or fails with an explicit diagnostic (Priority: P1)

A maintainer runs one table-driven suite over every hider x integrator x material cell and over the extension rows, and each cell is either an image with the stated properties or a stated diagnostic; none is silently black, dropped or substituted.

**Why this priority**: D28 and the issue's third scope line; it is what proves "no drop-offs" for the whole milestone.

**Independent Test**: the suite itself; a cell that is neither a render nor a diagnostic fails it.

**Acceptance Scenarios**:

1. **Given** `reyes`, `zbuffer` and `raytrace` with `classic` and with `direct`, and a `Surface` and a `Bxdf` material, **When** the 12 cells run, **Then** each renders with the behaviour of the cell rules of FR-020.
2. **Given** `photon`, **When** `direct` is selected, **Then** the frame is refused with the existing explicit pair diagnostic and writes no output (see the Clarifications); `photon` + `classic` is today's behaviour.
3. **Given** the extension rows (`AreaLightSource`, `Interior`/`Exterior`/`Atmosphere`, `closuremode` `color`/`both`/`closures`, a `Bxdf` under `classic`), **When** they run, **Then** each follows its stated rule.

---

### User Story 3 - A `Surface`-only object keeps rendering under `direct`, by D6 (Priority: P1)

An author with existing classic shaders switches a scene to `Integrator "direct"` and the objects that have only a `Surface` shader still render. By default the shader runs as it does today and its `Ci` is taken as the object's radiance (emission); `hybrid` renders the same under `direct`; `error` reports an explicit diagnostic instead.

**Why this priority**: D6 and D28; without it a mixed scene (the realistic case) would lose its classic objects.

**Independent Test**: a scene of `Surface`-only objects renders byte-identically under `classic` and under `direct` with the default fallback.

**Acceptance Scenarios**:

1. **Given** a scene with only `Surface` shaders and classic lights, **When** it renders under `direct` with the default fallback, **Then** the image is byte-identical to `classic`'s, on each camera hider.
2. **Given** `hybrid`, **When** the same scene renders, **Then** the image equals the `emission` one (D6: no bounces, so b and d render alike).
3. **Given** `error`, **When** a `Surface`-only object is shaded, **Then** one explicit diagnostic names the shader and the object's fallback setting, once per shader per frame, as FR-019 states.
4. **Given** a scene with a `Bxdf` plane and a `Surface` sphere, **When** it renders under `direct`, **Then** the plane is lit by the integrator, the sphere keeps its classic look, and neither disturbs the other.

---

### User Story 4 - Under `classic` nothing changes, and the interim rules become the cell rules (Priority: P1)

A maintainer runs the whole existing suite, the byte oracle and the determinism sets with the new code in the tree and no `Integrator "direct"` in any scene: every image, file, key and hash is what it was. The behaviour of a `Bxdf` under `classic`, of `closures` with no consumer and of a non-capable `Surface` under `both`/`closures` (IR-026, IR-018, IR-017) stops being "interim" and is the stated rule of the `classic` cells.

**Why this priority**: D2 and the issue's acceptance line; the safety net for every other story.

**Independent Test**: the byte oracle over the existing scenes, the default determinism set, `ctest -L architecture` and the full everyday run.

**Acceptance Scenarios**:

1. **Given** the existing scenes, **When** they render with this spec's code, **Then** each is byte-identical to the starting tree; no reference is re-captured and no threshold changes.
2. **Given** a `Bxdf` bound under `classic`, **When** it renders, **Then** the object renders with the substitute surface and one warning per Bxdf name per frame, exactly as today (the permanent rule, see the Clarifications).
3. **Given** the interim-rule documents, **When** read, **Then** they call the three behaviours the rules of the `classic` integrator and say what `direct` does instead.

---

### User Story 5 - Reyes, zbuffer and raytrace agree on a diffuse material, and the plastic Bxdf agrees with `plastic.sl` (Priority: P1)

A maintainer renders one diffuse scene through the three camera hiders under `direct` and the images agree within the project's parity metric. They render the same scene with `Surface "plastic"` under `classic` and `Bxdf "plastic"` under `direct` and the images agree within a recorded tolerance.

**Why this priority**: the issue's acceptance lines; "shading results must not depend on the hider" (Principle VIII rule 3).

**Independent Test**: `Parity_direct-diffuse-*` over the three camera hiders (the 8 x 8 block-average metric of `test_hider_parity`); `Direct_PlasticVsClassic` over a scene with no ambient light.

**Acceptance Scenarios**:

1. **Given** the diffuse scene under `direct` on reyes, zbuffer and raytrace, **When** the pairs are compared, **Then** each is within its parity threshold, which is set from the measured run-to-run noise (spec 039's methodology) and never widened. Parity is asserted over the camera hiders only; photon is not a subject.
2. **Given** a `Bxdf "diffuse"` plane and `Surface "matte"` under the same light, **When** compared, **Then** they agree within the measured noise: the intensity convention of FR-012 makes them equal.
3. **Given** `Bxdf "plastic"` and `Surface "plastic"` (with `Ka` 0), **When** compared, **Then** the diffuse-only part (`Ks` 0) agrees within the noise and the full material within a tolerance recorded at its first measurement (the raytrace phase) from the measured difference of the two highlight models, approved by the maintainer when recorded (that task stops for it) and never widened afterwards (M6, 2026-12-15).

---

### User Story 6 - Emission, presence and holdout in a tree are honoured (Priority: P2)

A tree with an `uniform_edf` component adds its emittance to the point's radiance; the weight of `transparent` is the object's presence; `holdout` cuts the object out; `Oi = Os`, and the radiance is premultiplied by `Os` as RISpec 3.2 Appendix A writes `matte`, `metal` and `plastic`.

**Why this priority**: the issue names EDF emission, and D16 names presence; below the P1 stories because the shipped Bxdfs emit nothing, so it is exercised by the test vehicle until `emissive` (FR-052) exists.

**Independent Test**: test Bxdf tables registered with `registerBxdf` (the route the 035 and 034 Bxdf tests use) build the tree a test asks for and are bound with `Bxdf "<name>"`; the radiance of each tree shape equals its hand-computed value. (The `cldbl` backend of 035 is not the vehicle: it delivers trees only from closure-capable `Surface` shaders, and under `direct` a `Surface` object takes the fallback colour path.)

**Acceptance Scenarios**:

1. **Given** a tree of `uniform_edf(e)` only, **When** the point is shaded, **Then** its radiance is `e` (times `Os`) with no light term, and it does not depend on the lights.
2. **Given** a tree of `diffuse` plus `uniform_edf`, **When** shaded under a light, **Then** the radiance is the sum of the lit diffuse term and the emittance.
3. **Given** a tree whose presence is 0.5, **When** shaded, **Then** the composited result equals the object seen through a half-present surface (D16), and a `holdout` tree contributes no radiance and the hider's matte behaviour applies.

---

### User Story 7 - The MIS pdf contract (Priority: P2)

An author of the path tracer (050) or the environment light (062) reads one documented contract: for every light kind, which density is the light-sampling density in solid angle (including the bound light's `1 / totalArea` converted at the receiving point), how a BSDF-sampled direction is weighted against it, and the weight function. `direct` uses it, and it is tested with doubles so 062 can test its pdfs against it.

**Why this priority**: 041 and #324 leave it to this spec; it is P2 because the lighting of US1 stands alone with light sampling only.

**Independent Test**: unit tests on the conversion and on the weights; a glossy-surface-and-small-light scene whose light-sampling-only and MIS estimates agree within the noise.

**Acceptance Scenarios**:

1. **Given** a bound light's sample (point, normal, `1 / totalArea`) and a reference point, **When** converted, **Then** the solid-angle density equals `pdf_A * r^2 / |cos theta_l|`, and equals the direct solid-angle density a rect kind gives for the same quad.
2. **Given** any light-sampling density `p_l` and BSDF density `p_b` for one direction, **When** the weights are computed, **Then** `w_l + w_b = 1`, a delta light takes weight 1, and a delta lobe takes weight 1 for BSDF sampling and is never evaluated by light sampling.
3. **Given** a document that 062 reads, **When** compared with the code, **Then** its measure table equals the code's (a `Direct_DocPaths` check, in the style of `Closure_DocPaths`).

---

### User Story 8 - Draws are keyed, and a render is the same at any thread count and under `-P:N` (Priority: P1)

Every random number the integrator uses comes from spec 039's keyed sub-streams (light selection and samples through spec 041's sites, its own through a block of its own), keyed by the identity of the visibility sample, the light and the sample index; no counter, no thread index.

**Why this priority**: determinism is a precondition of every regression test and of the parity tests.

**Independent Test**: the direct scenes at `-t:1` and `-t:4`, and under `-P:2`; new determinism-sweep entries.

**Acceptance Scenarios**:

1. **Given** a direct scene on each camera hider, **When** it renders at `-t:1`, `-t:4` and `-P:2`, **Then** the images are byte-identical.
2. **Given** `sampling.h`, **When** read, **Then** the integrator's sites are listed with the owning spec and overlap none of `0xFF11`, `0xFF12`, `0xFF20`-`0xFF3F` or the block 062 asks for.

---

### User Story 9 - The documents tell the truth (Priority: P3)

The guide, the reference document, the interim-rule table and the roadmap describe what was built, with the cell rules, the conventions and the versions.

**Independent Test**: a documentation check reads the version, the history table, the cell-rule table and the measure table from the developer documents and compares them with the headers and the code.

**Acceptance Scenarios**:

1. **Given** the guide, **When** a contributor reads it, **Then** it states the intensity convention, the cell rules, the fallback option, the parameters, the capability names and the MIS contract.

---

### Edge Cases

Each has a defined behaviour; a diagnostic is one `CODE_INCAPABLE` or `CODE_RANGE` report per frame, as the interim rules did (`ClosureFrame`'s once-per-frame set).

- **No light reaches the object.** A `Bxdf` object with no eligible light renders its emission only (black without one); no diagnostic. This is physics, not a drop-off.
- **Ambient lights.** A light with no `nonambient` flag (class `AMBIENT`) has no direction and no lobe to evaluate; it is skipped under `direct`, and one notice per frame names the effect. `plastic.sl`'s `Ka * ambient()` has no counterpart in `Bxdf "plastic"`.
- **A cone `solar`** (class `CONE`, never selected by the service) and the `rsl2` slot are not used; one notice per light per frame.
- **Delta lobes** (`dielectric` at roughness 0, `reflection`, `refraction`): light sampling cannot hit a delta lobe and `direct` spawns no secondary ray, so the lobe adds nothing but its emission; one notice per Bxdf per frame says so. (Since `direct` samples the BSDF too (FR-035), a delta lobe's sampled direction is traced only to find an emitter, so a mirror shows a light's emission and no other surface.)
- **Grazing and below the horizon**: zero contribution, never NaN or negative; the shading frame is the tree's own.
- **Secondary hits.** A `Bxdf` object that a `Surface` shader's `trace()`, `gather()`, `transmission()` or `environment("raytrace")` hits is lit at the hit, in line, by the same estimator (it has no deferral to a visibility sample); `direct` adds no ray beyond its shadow probes, and `trace()` from a classic shader behaves as under `classic`.
- **Instances and scoping.** An object instance takes the `Bxdf` current at `ObjectInstance` (035); the last of `Surface` and `Bxdf` in a scope governs (D5); the light eligibility is the object's attribute scope.
- **Transparency.** `Os` below 1 gives a premultiplied radiance and `Oi = Os`; the hider composites as today. A shadow probe is binary: any hit of a transmission-visible occluder blocks (041 A2); coloured or partial shadows from a semi-transparent occluder are not provided.
- **Motion and depth of field.** The material's tree is built at the shading strata of spec 054 and the light, the emitter and the shadow probe are evaluated at the visibility sample's own time (zbuffer: time 0, 054 RQ5). The lens affects visibility only.
- **AOVs.** `"Ci"`, `"P"`, `"N"` and the geometric channels of a `Display` work on a `Bxdf` object; a channel that names a shader `output` variable has no shader to read it and is zero, with one notice per channel per frame.
- **Displacement** runs before visibility as today; the tree's normal is the displaced one.
- **Maximum ray depth.** A probe at `Option "trace" "maxdepth"` follows the service's rule (`APPROXIMATE`, never a silent unblocked answer for an exact request).
- **`closuremode`** on a `Bxdf` object is ignored (035's table); on a `Surface` object under `direct` the fallback rule decides, not IR-017.
- **Light with `__nondiffuse` or `__nonspecular`.** Honoured for the diffuse-like and the glossy lobes of the tree, as `diffuse()` and `specular()` honour them.

## Requirements *(mandatory)*

### Functional Requirements

**Selection, interface, capabilities**

- **FR-001**: `Integrator "direct"` MUST be a registered built-in integrator (name `direct`, no alias), reachable through the existing `Integrator` statement, `RiIntegrator`, `ribOut`, the Python and Lua helpers with no grammar change (spec 030). An unknown parameter is the existing error. Its parameters are `"int lightsamples"` (default 1, at least 1; FR-013) and the ones the guide lists.
- **FR-002**: The integrator interface MUST step to **2.1.0** (a MINOR step; breaking within 2.x until spec 055 is allowed and MUST say so in the history table of `integratorAbi.h`): it appends the host services and the slot or slots by which the hider hands the integrator its shading work (the history row of 2.0.0 anticipates `render` and the host services), checked by `structSize`. `classic`'s table keeps its behaviour: it has no new slot to run, and its `configure`/`prepare`/`finish` counts are unchanged.
- **FR-003**: The capability vocabulary MUST gain the reserved names `light-sampling`, `ray-occlusion` and `surface-closures` at 1.0.0 (a MINOR step of the same version). `direct` MUST require them. Reyes, zbuffer and raytrace MUST provide them; photon MUST NOT (it renders no camera image), so `Hider "photon"` with `Integrator "direct"` is refused by the existing pair check with its existing `CODE_LIMIT` message (D26, D28). A hider provides `ray-occlusion` only when it answers occlusion for the frame's shadow-casting objects (an assumption the plan checks for reyes and zbuffer).
- **FR-004**: The integrator MUST live in the Transport domain and use Shading's light service, closure registry and BSDF table only through their interfaces; it MUST NOT include a Hiders, Scene Interface or renderer-core file (Principle VIII; D30). No line is added to `tests/architecture/allowlist.txt`; `ctest -L architecture` passes.
- **FR-005**: Colour in new interfaces MUST use `Spectrum` (D18); a closure-tree weight stays three channels (D17).

**Lighting estimator**

- **FR-010**: For each shaded visibility point of a `Bxdf`-governed object, `direct` MUST compute the outgoing radiance as the emission of the tree plus the sum, over the eligible lights, of `f * Li * V * |cos theta| * w` (reference 6.2): a delta light divides by the selection probability only; a non-delta light by the light-sampling density times the selection probability; a bound light uses its `Cl` as delivered (C-1: no second `cos theta_l / r^2`). `f` and its densities come from `OrBsdfTable` (D19); the lights come from the light service; neither is reimplemented.
- **FR-011**: `V` MUST be the service's visibility query with `Approximate` quality requested (reference 6.3), so a light that traces its own shadow is used as computed and every other light is tested by a shadow probe. An occluder casts a shadow only if it carries `Attribute "visibility" "int transmission" [1]`, the rule of spec 057 FR-023, a maintainer decision of 2026-12-15 that the guide documents: objects that cast no area-light shadow today cast none under `direct`.
- **FR-012**: The radiometric convention MUST be stated once, in the guide, and pinned by a test: the RSL convention. The integrator multiplies every light contribution by pi, for every light kind, so a light of a given `intensity` lights `Bxdf "diffuse" "Kd" [k]` exactly as it lights `Surface "matte" "Kd" [k]` under `classic` (RSL's diffuse has no 1/pi). Emission is added unscaled, as a radiance in the units of `Ci`.
- **FR-013**: The lights sampled, the number of samples per light and the controls are fixed as follows and tested. Every eligible light is sampled (selection probability 1): a delta light takes one sample; a non-delta light takes `n` samples per visibility sample, `n` being `Integrator "direct" "int lightsamples"` (default 1; a value below 1 is the existing parameter error). Spec 057's `arealight` sample count is not reused; its `off` is honoured by the service. The eligible set is the one `illuminance` uses, through the service's `eligibleLights`; `off` controls of a bound light (057) are honoured by the service.
- **FR-014**: `__nondiffuse` and `__nonspecular` of a light MUST scale the diffuse-like (`diffuse`, `oren_nayar`) and the glossy (`microfacet`, `reflection`) lobes of the tree as classic `diffuse()` and `specular()` scale their terms; `__category` is applied by the service's eligibility.
- **FR-015**: A tree's presence, holdout and `uniform_edf` emission MUST be read through the tree accessors (035 FR-006); presence is the weight of the `transparent` component when the tree has one (a weight of 0 is a fully transparent object) and 1 when it has none, decided by the accessor `closureTreeHasTransparent` (stop S2, maintainer, 2026-12-16: the plain `diffuse`, `plastic`, `conductor` and `dielectric` emit no `transparent` and are opaque); the opacity written is `Oi = Os * presence`, the producer's `Oi` that the hider's opacity scan reads, and the estimator itself never applies presence; the radiance MUST be premultiplied by `Os` (Appendix A of RISpec 3.2, 035 B1). The integrator never walks a tree by hand.
- **FR-016**: A delta lobe, an ambient light (skipped under `direct`, one notice per frame), a cone `solar` light and the `rsl2` slot MUST be handled by the edge-case rules above, each with its once-per-frame notice; none is a silent zero.

**Materials, fallback and the cell rules**

- **FR-017**: The D6 fallback MUST be selectable by an `Option` and an `Attribute` of one new token, the attribute winning over the option, with values `emission` (default), `hybrid` and `error`; a bad value is `CODE_RANGE` and keeps the previous one. The token goes through the four layers of the attributes system (token, RIB parse, storage in `CAttributes`/`COptions`, pre-declaration) and through `ribOut` and the bindings' helpers. The token is `Option "shade" "string surfacefallback"` and `Attribute "shade" "string surfacefallback"`. Under `classic` the value has no effect.
- **FR-018**: Under `direct`, a `Surface`-governed object MUST be shaded as it is today (the shader runs with the lighting gate open, its `Ci` is the object's radiance and its `Oi` its opacity) for `emission`, and `hybrid` MUST render the same (D6). A scene of `Surface`-only objects therefore renders byte-identically under `classic` and under `direct` with the default (US3, SC-003). IR-017 does not fire under `direct`.
- **FR-019**: With `error`, a `Surface`-only object under `direct` MUST produce one `CODE_INCAPABLE` error per shader name per frame naming the shader and the setting, set `RiLastError` (so `orender` exits -1, as for any error) and render with the default surface (RISpec 3.2 section 4.2.4, as spec 035 FR-026 defines it, never a user-bound `Surface`); the frame is not refused (Surface statements run after the frame is resolved).
- **FR-020**: The behaviour of every (integrator, governing material, `closuremode`) cell MUST be one table in the guide, tested by the matrix suite (FR-040):

  | Integrator | Governing | `closuremode` | Behaviour |
  |---|---|---|---|
  | `classic` | none | any | the no-shader path, as today |
  | `classic` | `Surface` | `color` | as today |
  | `classic` | `Surface` | `both`, `closures` | as today (IR-017 and IR-018 become the rules of this cell, text unchanged) |
  | `classic` | `Bxdf` | ignored | the substitute surface and one warning per Bxdf name per frame (IR-026 becomes this cell's permanent rule) |
  | `direct` | none | any | the no-shader path, as today |
  | `direct` | `Surface` | any | FR-018 (`emission`, `hybrid`) or FR-019 (`error`) |
  | `direct` | `Bxdf` | ignored | lit by the integrator (FR-010 to FR-016) |

- **FR-021**: `Interior`, `Exterior` and `Atmosphere` MUST behave under `direct` as follows (until VDF closures, specs 049/050): `Atmosphere` runs on the integrated colour and opacity of each camera hit as today (on the deferred paths, on the lit result before it is written; a fog that changes `Oi` does not revisit the depth and opacity decisions already taken, so it never culls or reveals fragments behind it: a stated limit); `Interior` and `Exterior` apply to the rays a `Surface` shader spawns, as spec 056 defines; the shadow probes of the light service run no volume step (041); a `Bxdf` object with a volume shader bound reports a notice, once per frame per path (the deferred capture and the frame consumer each raise it once, never once per `Bxdf` object), that its volume shader is not used for its own transport.
- **FR-022**: `AreaLightSource` MUST light `Bxdf` objects under `direct` on every camera hider; its emitter geometry is ordinary geometry shaded by its own `Surface` or `Bxdf` (057, 041). A scene with no `LightSource` statement carries the default ambient light, which `direct` skips with the ambient notice of FR-016 (a warning, exit 0).

**Hiders, rates and trees (D20)**

- **FR-030**: Under `direct`, geometry MUST be evaluated per hit, the material (the closure tree, the shading normal, patterns) per cell at `ShadingRate`, and the lighting per visibility sample, on reyes, zbuffer and raytrace alike (D20, confirmed 2026-10-15 and again at clarify 2026-12-15; 054 FR-070). On raytrace it fits the hit-to-cell mapping (054 FR-063), and raytrace is delivered first. On reyes and zbuffer no rasterizer hook lights a point at a sample today, so the plan MUST prove a design (carry trees to the sample, light there) before tasks are written. If the plan finds no design, it stops and asks the maintainer to amend D20; it MUST NOT silently light at the cells' vertices.
- **FR-031**: The corner closure-tree rule MUST be defined and tested (054 FR-063 and FR-070, 035 A6): the four corner trees of a cell are first tested for the same shape (equal node structure and component ids, in the stable node order of 035); trees of the same shape are blended by the hit's interpolation weights, parameter by parameter (normals renormalised, weights and roughness blended, `eta` and distribution names taken from the corner of greatest weight); otherwise one corner's tree is chosen with probability proportional to its weight, by a key of the visibility sample (D20), so the result is a pure function of the sample.
- **FR-032**: Every one of FR-030's rules MUST be implemented once, generically, for every hider that provides the capabilities; no hider-specific special case (Principle VIII rule 3). Shading results MUST NOT depend on which hider drives them beyond what visibility sampling itself changes.
- **FR-033**: `ShadingRate`, `PixelSamples` and `Option "shadingrate" "camerahits"` keep their meaning: `ShadingRate` is the shading (material) rate, `PixelSamples` is visibility; `camerahits` `hits` under `direct` shades the material per hit.

**MIS**

- **FR-034**: The pdf contract MUST be defined in the guide and by code: the solid-angle light-sampling density for every non-delta kind; the conversion of a bound light's area density at the receiving point (`pdf_A * r^2 / |cos theta_l|`, with the emitter normal from the sample's light point); the BSDF density from `OrBsdfTable::pdf`; the power-heuristic weight `w = p^2 / (p_l^2 + p_b^2)` and its delta rules (US7). It MUST be testable with doubles and without the integrator, so spec 062 can test an environment light's pdfs against it.
- **FR-035**: For a non-delta light, `direct` MUST also take one BSDF-sampled direction per light sample and combine the two strategies by the FR-034 power-heuristic weight. The BSDF-sampled ray is traced only to find the emitter it hits (its emission, no shading of the hit beyond that) and is not a bounce. The plan adds an "identify the emitter a ray hits" query on the tracing interface; this is allowed as a MINOR step of the services (`kRendererServicesVersion` stays 2.9.0 unless it does, A7; settled at plan, M2: the emitter query is `IAreaLightSampler::intersectEmitters` and the version steps to 2.10.0). A delta light takes weight 1 for light sampling; a delta lobe takes weight 1 for BSDF sampling and is never evaluated by light sampling.

**Contracts that move**

- **FR-050**: The 035 consumer contract MUST be amended so an integrator can be a consumer (Discrepancy C-1): the consumer may call the light service from `consume`, and the interface MUST give the lit colour and opacity of each real point a defined destination that the hider reads (or replace the hook by one that does). The two 035 contract documents, their headers and their tests (`Closure_*`, `ClosureDet_*`) change in step, with no behaviour change when no consumer is installed.
- **FR-051**: The integrator MUST be able to evaluate classic and bound lights at a set of sample points outside the grid's own shading call (Discrepancy C-2), through an entry point that opens a 0-D shading state for the purpose and restores the previous one on every exit, as the light service's emission path does. A MINOR step of the light interface or of Shading's entry points, if needed, MUST say so in its history table.
- **FR-052**: A built-in Bxdf `emissive` MUST be registered (a registration, not an interface change): a `uniform_edf` tree with a `color emittance` parameter, so emission is reachable from RIB and tested end to end under `direct`. Under `classic` it follows the Bxdf-under-`classic` cell rule (substitute surface). The exact registered name is confirmed at plan against the Bxdf registry.

**Determinism**

- **FR-036**: Every random number MUST come from spec 039's keyed sub-streams, keyed by the visibility sample's identity, the light and the sample index (no counter, no thread index): the light draws through spec 041's sites `0xFF30`-`0xFF3F`, the integrator's own (BSDF lobe and direction, sample-index mixing, the corner choice of FR-031) through a new block, recommended `0xFF50`-`0xFF5F`, listed in `sampling.h` with this spec as owner and re-checked at plan against `0xFF40`-`0xFF4F` (the brief of #324).
- **FR-037**: A direct render MUST be byte-identical at any `-t:N` and under `-P:N` (servers parse the scene and apply the same rules, as for 035 Q4); new entries join the determinism sweep, and `ctest -L '^determinism$'` gains the thread-identity tests, in the manner of 041.

**Inertness, tests, documents**

- **FR-038**: With `Integrator "classic"` (or no statement) every image, data file, key and hash on every hider and both shader formats MUST be byte-identical to the starting tree (D2); no reference is re-captured and no threshold is widened for any pre-existing test; the byte oracle is the proof, as in specs 041 and 052. `classic`'s lifecycle counters and the 030 registry tests are unchanged.
- **FR-039**: Every new test MUST be seen red before the change and green after (Principle III). A test that proves behaviour built in an earlier phase may instead be green on arrival, with a recorded mutation that makes it fail as its failure-capability evidence (maintainer, 2026-12-15, analyze Q2 A); the TEST-APPROVAL pauses are unchanged. No threshold is widened and no test is disabled to reach green. Tolerances of the numeric checks come from the measured standard deviation or from a recorded measurement, never from a guess.
- **FR-040**: The matrix suite MUST run, from one table, every hider (reyes, zbuffer, raytrace, photon) x integrator (classic, direct) x material (`Surface`, `Bxdf`) cell (16) and the extension rows of FR-020, FR-021 and FR-022, and MUST fail on a cell that is neither an image with its stated properties nor a stated diagnostic.
- **FR-041**: Documents to update: a guide `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md` (the conventions, cell rules, parameters, MIS contract); `DEVNOTES_DETAILS/CLOSURES.md` (the interim rules as cell rules; the consumer contract); `DEVNOTES_DETAILS/LIGHT_SERVICE.md` ("What a consumer does"); `DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` (sections 5, 6 and the 13 row); `DEVNOTES_DETAILS/RIB_GUIDE.md` (the integrator, the fallback token) and `BINDINGS_GUIDE.md`; `DEVNOTES.md`; `docs/site/data/roadmap.yaml` (the transport cards and the matrix); a CLAUDE.md addition drafted in the spec directory for the maintainer; `DOMAIN_BOUNDARIES.md` only if a registry line is touched. A check (`Direct_DocPaths`) reads the version, the history table, the cell-rule table and the measure table from the developer documents.
- **FR-042**: RISpec 3.2 is obeyed where it defines behaviour: Appendix A's `matte` and `plastic` for the standard-shader comparison and the `Os` premultiplication, section 12.1 for `Oi`, section 4.2.4 for the default surface, section 15.8 for message passing while a `Bxdf` governs (035). `Integrator`, `Bxdf`, the fallback token, the `direct` parameters and the visibility rule for shadows are openRender extensions and are documented as such.

### Key Entities

- **Direct integrator**: the Transport-domain table `direct`; per frame it holds its settings, the per-thread light and closure services it reaches through the host, and no per-point state.
- **Visibility sample**: the unit D20 lights: a camera sample of a hider, with a key (spec 039), a time, a hit (geometry), a cell and its corner trees.
- **Cell tree field**: the four corner trees of a cell and the interpolation weights of a hit; the same-shape test and the blend or choice of FR-031.
- **Fallback mode**: `emission`, `hybrid`, `error` (D6); `hybrid` equals `emission` under `direct`.
- **Cell rule**: one row of the FR-020 table; the unit of the matrix suite.
- **MIS contract**: the densities, their measures and conversions, and the weight function of FR-034.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A Lambertian plane under a classic point light renders to the closed-form value of the FR-012 convention within float rounding (one sample, no noise); under a bound quad light the Monte Carlo irradiance equals the closed form of spec 057's probes within a tolerance derived from the measured standard deviation, on each of the three camera hiders.
- **SC-002**: The matrix suite (FR-040) has 16 base cells plus the extension rows; 100% are an image with the stated properties or a stated diagnostic; a cell that renders black or substitutes without a diagnostic fails the suite.
- **SC-003**: A scene of `Surface`-only objects is byte-identical under `classic` and under `direct` (default fallback and `hybrid`) on reyes, zbuffer and raytrace.
- **SC-004**: Under `classic`, the byte oracle over the existing scenes, the full everyday run, the default determinism set and `ctest -L architecture` equal the starting tree's: zero differing renders, zero re-captured references, zero widened thresholds, zero new allowlist lines.
- **SC-005**: Reyes, zbuffer and raytrace agree on the diffuse scene within the parity metric (8 x 8 block average) at thresholds recorded from the measured noise; and `Bxdf "diffuse"` against `Surface "matte"` agrees within the noise.
- **SC-006**: The plastic comparison: diffuse-only part within the noise; full plastic within the tolerance recorded at its first measurement from the measured difference of the two highlight models, approved by the maintainer then and named in the spec's validation; the value is not changed afterwards (M6).
- **SC-007**: Direct renders are byte-identical at `-t:1` against `-t:4` and under `-P:2` on every camera hider, in the default determinism set (new thread-identity tests) and in the sweep (new entries).
- **SC-008**: The MIS contract: the converted bound-light density equals the rect kind's solid-angle density for the same quad; `w_l + w_b = 1` over a grid of density pairs; and  the MIS estimate and the light-only estimate agree within the noise on a glossy-under-small-light scene while the MIS variance is lower.
- **SC-009**: EDF emission, presence and holdout (US6) equal their hand-computed values on the test-Bxdf vehicle (test Bxdf tables registered with `registerBxdf`; see the Clarifications).
- **SC-010**: The cost of `direct` against `classic` on a reference scene on each hider is measured and recorded (reference 6.5: closure-evaluation overhead); it is a recorded figure, not a pass/fail, unless the plan sets a budget.
- **SC-011**: The guide states the conventions and the cell rules and `Direct_DocPaths` passes.

## Assumptions

- **A1**: Specs 030, 035, 039, 041, 054, 056, 057, 058 and 060 are in master at `3a332e31`. Of the four 042 blockers, #158 is merged on master (`64907f9b`, corrected 2026-12-15) and #166, #144 and #202 are in progress in the bug-fix session; master is merged into the branch before implement. None is needed by a requirement here, but the matrix and parity scenes avoid implicit surfaces, depth of field (#166's noise) and `gather()` with a category, and the plan re-checks their state.
- **A2**: Visibility is binary occlusion with the probe semantics of `ITracer::occluded` (041 A2, 057 A3); transmittance is 0 or 1.
- **A3**: Colour is three-channel `Spectrum` (D18).
- **A4**: The scenes a user reaches are those with `LightSource` shaders and `AreaLightSource`; the C++ kinds are exercised by the test seam (041 FR-027); a RIB route for them is a later spec.
- **A5**: No shipped shader is closure-capable until spec 036, so `direct` lights `Bxdf` objects and the test vehicle's trees only; D15 (a bind-time error for an RSL shader bound as `Bxdf` that calls `illuminance`) has no case yet.
- **A6**: A light service query is made from the thread that owns the hider's context (041 A5).
- **A7**: `kRendererServicesVersion` stays 2.9.0 unless the plan needs a tracing member (FR-035). Settled at plan (M2, 2026-12-15): it steps to 2.10.0, a MINOR additive step (`IAreaLightSampler::intersectEmitters`).
- **A8**: The integrator and capability interface versions step to 2.1.0 (FR-002); the closure ABI (1.0.0) and the Bxdf interface (1.1.0) change only if the `emissive` Bxdf (FR-052) needs one (a Bxdf-table MINOR is not needed for a new registration). Settled at plan: closure ABI and Bxdf interface unchanged; the light ABI steps 1.0.0 to 1.1.0 (`evalDirect`, M3, 2026-12-15).

## Out of scope

- Secondary bounces, indirect light, path tracing, bidirectional transport (spec 050 and later); a BSDF-sampled ray beyond finding an emitter (FR-035).
- Global illumination with `Bxdf` materials: photon scattering and irradiance-cache `indirectdiffuse` for `Bxdf` objects (spec 053, D26); the photon cell is a diagnostic.
- RSL 2.0 layers 4 and 5 and OSL `Bxdf`s (specs 036, 044-047, 049); D15's bind-time error; volume closures (VDF) for `Interior`/`Exterior`/`Atmosphere` (049/050).
- A RIB route to the C++ light kinds, an image-based environment light and importance sampling of a map (spec 062); power-weighted light selection.
- Run-time loading of integrators and the public integrator ABI (spec 051).
- Deferred REYES visibility-buffer performance work (reference 8.2) beyond what FR-030 needs.
- `ribOut` or binding changes other than the fallback token.

## Overlaps and merge-order risks

- **Spec 062 (#324)** takes `0xFF40`-`0xFF4F` and consumes FR-034; it follows 042 on the roadmap and is tested with doubles until 042 lands. A change to the pdf contract after 042 merges is a MINOR step at best.
- **Specs 036 and 049** will implement closure-emitting shaders against the consumer; FR-050 (the consumer-contract change below) must land first or with them.
- **The 042 blockers** #166, #144, #202 (in progress; #158 is merged, `64907f9b`) and the open #279 and #294 are in the territory of this spec's scenes; their fixes may move images that the matrix and parity scenes record, so the plan re-measures them after any of them merges.
- **Files likely to collide**: `stochasticQuad.h`, `zbufferQuad.h` and `stochasticPrimitives.h` (generated), `shadingProducer.cpp`, `gridShading.cpp`, `cellShading.*` (054), `closureStep.cpp`, `shading.cpp`'s surface step and light helpers (041), `rendererTransport.*`, `integratorAbi.h`, `capability.h` and the hiders' `provides` arrays; no other open worktree edits them at this stage (the open ones are `fix/158` and `fix-338-340`).

## Discrepancies and conflicts (found at the specify stage)

- **C-1 (the consumer contract does not fit an integrator).** `closureConsumer.h` forbids the consumer from calling the context's shading entry points and its batch record is read-only with no output; the light service's classic and `boundarea` kinds run light shaders in the caller's shading state through `iterateLights`' helpers, and `direct` must write a radiance (and `Oi = Os`) somewhere the hider reads. **FR-050:** the plan MUST amend the 035 contract: the consumer may call the light service from `consume`, and the interface gains a defined output (the lit colour and opacity of each real point) or its replacement; the two 035 documents and their tests (`Closure_*`, `ClosureDet_*`) change in step. This is a contract change, not a change of a D-decision.
- **C-2 (the service is defined only inside a shading call).** A classic or bound light answers `UNAVAILABLE` outside a shading call, but D20 lights at a visibility sample, outside the grid's shading call, on reyes and zbuffer, and on raytrace's cells when lighting is deferred from them. The plan MUST give the integrator a way to evaluate classic and bound lights at a set of sample points (a 0-D state opened for the purpose, as 041's emission path does), which may require a MINOR step of the light interface or of Shading's entry points; **FR-051** records it.
- **C-3 (D20 and the hiders).** D20's "lighting per visibility sample" is satisfied on raytrace by the existing hit-to-cell mapping; on reyes and zbuffer it needs carrying trees to samples (reference 8.2) or deferring lighting. One reading, lighting at the grid vertices on those two hiders, would amend D20; this spec states D20 as binding and asks (settled at clarify: D20 stands, FR-030).
- **C-4 (document numbering).** `CLOSURES.md` and the spec 035 text describe IR-017, IR-018 and IR-026 as "replaced by 042". This spec reads that as: the rules stop being interim and become the cell rules of `classic`; under `direct` they do not fire.
- **C-5 (parity of the unit convention).** Settled at clarify (FR-012): without a stated convention the issue's plastic comparison cannot agree by construction (a factor of pi in the diffuse term).
- No D-decision is changed by this spec. Decisions satisfied by it: D1, D2 (FR-038), D3, D5, D6 (FR-017 to FR-019), D16 (FR-015), D17 to D19 (FR-005, FR-010), D20 (FR-030, with the risk of C-3), D21 (FR-003), D26 (FR-003), D28 (FR-040), D30 (FR-004).

## Open questions for clarify

All fifteen questions were answered or settled at the clarify stage of 2026-12-15; see the Clarifications section. The plan re-checked the capability names and the sample-site block (Q15: taken as written; `0xFF50`-`0xFF53` used, `0xFF40`-`0xFF4F` reserved for 062) and proved the reyes and zbuffer design (Q1: D20 kept, M1). The plan decisions M1 to M8 are recorded in the Clarifications.

## References

- Issue #81 and its plan comment of 2026-11-05 (volume and area-light cells; "clarify item: under `direct`, volume cells either apply the classic segment step or emit an explicit diagnostic"); issue #324 (spec 062).
- `DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` sections 1.2, 5, 6, 8.1 and D1-D6, D13, D15-D21, D28, D30; `DEVNOTES_DETAILS/CLOSURES.md`; `DEVNOTES_DETAILS/LIGHT_SERVICE.md`; `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`.
- `specs/030-hider-and-integrator-registry/` (contracts `integrator-interface.md`, `frame-transport.md`); `specs/035-closure-tree-bsdf/` (FR-017, FR-018, FR-021, FR-026, A6); `specs/041-light-service/` (FR-020, FR-027, C-1, A2, A6); `specs/054-shading-rate-all-hiders/` (FR-063, FR-070); `specs/057-area-light-geometry/` (FR-023).
- `src/ri/transport/` (`integratorAbi.h`, `capability.h`, `classicIntegrator.cpp`); `src/libshader/closures/closureConsumer.h`, `bsdfComponents.cpp`; `src/libshader/lights/`; `src/libshader/shading/specularTerm.h`; `src/common/sampling.h`.
- RISpec 3.2 Appendix A (`matte`, `plastic`), section 4.2.4 (default surface), section 12.1 (`Oi`), section 15.8 (message passing).
