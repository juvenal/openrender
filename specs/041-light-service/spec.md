# Feature Specification: Light Service

**Feature Branch**: `041-light-service`
**Created**: 2026-12-09
**Status**: Clarified 2026-12-09; plan approved 2026-12-10 (every plan question answered, no marker left); tasks written 2026-12-10 (tasks.md, 15 phases, 167 tasks); starting tree `84270f42`
**Input**: GitHub issue #80 (new capability, layer L6c, "Spec 041: light service (direct and emission sampling, three light kinds, classic LightSource adapter)"); the maintainer's plan; `DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` §4 (lights), §5.6 (exact versus approximate visibility), §6.2 and §6.3 (the estimators the consumer applies), §7.2 (solid angle to area), D7, D8, D10, D18, D19, D21, D22, D28 and D30 (D1 to D30 as context). Base: `master` at `c37040e2`, with specs 030 (hider and integrator registry), 035 (closure tree and BSDF), 039 (sampling foundation), 040, 057 (area-light geometry), 058 and 060 merged. The consumer is spec 042 (#81, the direct integrator); this spec MUST NOT depend on it.

## Clarifications

### Session 2026-12-09 (maintainer answers; each recommendation accepted)

- Q: How does a bound classic area light's sample carry its measure (Conflict C-1)? -> A: As an **area** measure plus a `measure` tag, with the sample flagged as **already carrying the geometry term** (the shader's emitter cosine and 1/r^2, spec 057 Decision A). The service converts nothing and the consumer applies no second geometry term. A solid angle density for MIS against BSDF sampling is **not** supplied here; it is left to spec 042.
- Q: How does a scene reach a C++ light kind (F1)? -> A: **No RIB route in 041** (no `LightSource` name rule, no prefix, no new statement). The plan provides a test seam (a way for a test or a double to hand a light set to a context) that spec 042's tests use to exercise the C++ kinds; a RIB route is a later spec. Classic images cannot move.
- Q: How does a classic adapter light that computes its own shadow report against `Exact` (FR-021)? -> A: **Decided per shader at bind time** by whether the shader calls `shadow`, `visibility`, `transmission` or `environment`. A light with none of them: the service tests visibility itself through `ITracer::occluded` and reports `Exact`. A light with one: its `Cl` already holds its shadow, the service does not test again, and it reports `Approximate` with `valid = false` against an `Exact` request (`valid = true` against an `Approximate` one). The consumer decides to skip or accept such a light.
- Q: Which lights are eligible, and who selects (F3)? -> A: The eligible set is the one `illuminance` uses (the active lights of the receiving object's attribute scope in RIB order, honouring `Illuminate` state and categories). Selection is **uniform by default** and the consumer may **override** it with its own weights; the selection density is its own field. Emission queries use **every light of the frame**. (Session 2026-12-10, answers 4 and 5, says which eligible lights are selected and which lights are the frame's.)
- Q: How does a context reach the service (F6)? -> A: A Shading-owned object that a hider installs on the context it owns, the pattern of `IAreaLightSampler`/`setAreaLightSampler()`. **No `CRendererServices` member and no `kRendererServicesVersion` step: it stays 2.9.0.** Spec 052 is stated the same way (it does not step it either). A light-subpath start gets a key family of this spec's own (FR-006).
- Q: #294 (Q2)? -> A: **Stays in the bug queue**; fixing it would move existing images (FR-026). 041's new entry points call `refreshMovingDefaults()` themselves; `iterateBoundAreaLight` is not edited and `iterateLights` keeps what it computes (it is split into shared helpers, session 2026-12-10, answer 8).
- Q: D19 math placement (Q3)? -> A: The light-only sampling math (quad and sphere solid angle sampling, cone and disk, sphere conversions) is written in a new Shading file for lights; only frame and basis helpers already exported by the BSDF math are reused. D19's library is not restructured.
- Q: Emission for the classic adapter and the bound light (F4)? -> A: The classic adapter answers emission with a documented **"unsupported" result** (never a zero). The bound classic light supports emission through the spec 057 emitter sampler (point by area, spec 057 photon-site keying). The photon hider is unchanged.
- Q: Capability names `light-sampling` and `light-emission-sampling` (F5)? -> A: **Left to spec 042**, the first requirer; 041 adds no provide-list.
- Q: Environment light scope (F7)? -> A: **Constant radiance only**; no image-based map in 041. The escaped-ray and light-subpath-position conventions are documented (world-bound disk, bound passed in).
- Q: Ambient lights, a cone `solar`, several constructs (F8)? -> A: **Ambient** and **cone `solar`** are named classes with no density and no sample; a light with several `illuminate`/`solar` constructs returns **one sample per construct**, in program order, and the count is part of the contract.

### Session 2026-12-10 (maintainer answers at plan approval; each recommendation accepted)

- Q: Which version does the light interface start at? -> A: **1.0.0** (FR-022), as the Bxdf table did.
- Q: How does a caller name a point on a light for an emission evaluation? -> A: With an **`OrLightPoint` record**, the nine light-surface globals (`P`, `N`, `Ng`, `dPdu`, `dPdv`, `u`, `v`, `s`, `t`), which an emission sample returns and a hit can fill; not with a bare position (FR-002).
- Q: What does a bound classic light emit? -> A: The shader's **`Cl` at unit distance**, the photon pass's convention, so it carries the emitter cosine; the "geometry term included" flag of C-1 is **extended to emission samples** (FR-002, FR-019, FR-020).
- Q: Which eligible lights can be selected? -> A: Uniform selection **excludes ambient lights, cone `solar` lights and the RSL 2.0 slot**: they are listed with their class and never selected (FR-008).
- Q: What is "every light of the frame"? -> A: The lights **bound since the previous frame ended** (`endFrame`) **plus the lights already active at the frame's `WorldBegin`**, each light once, not the session's whole list (FR-008). A light declared before the first `FrameBegin` is therefore a light of every frame it is active in.
- Q: May a bound classic light's emission be asked for outside a shading call? -> A: **Yes.** The query sets up a 0-D shading state of its own, as the photon pass does, and restores the previous state on every exit (FR-019).
- Q: Does the determinism sweep gain entries? -> A: **No.** Three in-process thread-identity tests carry the `determinism` label, so the default set goes from 169 to 172 tests; the sweep keeps its 1028 entries (FR-028).
- Q: Where are the test seam's lights eligible? -> A: **Everywhere**, whatever the scope, category or `Illuminate` state (FR-027).
- Q: May `iterateLights` be edited? -> A: **Yes, as a refactor**: its statements move into helpers that the adapter shares, under the byte oracle. What it computes does not change, and `iterateBoundAreaLight` is not edited (FR-014).

## User Scenarios & Testing *(mandatory)*

### Measured starting point (2026-12-09, master `c37040e2`, by reading the source and the documents; nothing was built or rendered for this stage)

- No light service exists. A grep of `src/`, `tests/`, `specs/` and `docs/` for `ILightService` and `lightService` finds nothing. Lights reach a shading point through two entry points only, both inside `CShadingContext`: `iterateLights` (`src/libshader/shading/shading.cpp`), which runs every active classic light's `prepare()`, `refreshMovingDefaults()` and `illuminate()` and leaves `(L, Cl, Ol)` in the state, and its bound-light branch `iterateBoundAreaLight` (spec 057). A light shader answers a question only for a receiving point `Ps` and the receiver's own normal: it has no pdf, no sample of its own and no emission query.
- Spec 057 built what a non-delta light needs from Geometry: the per-frame emitter registry (`CEmitterRegistry`, `CEmitterSet::sample(u1, u2)`, `pdfA = 1 / totalArea`, a pure function of two numbers) and the Shading-owned inverse interface `IAreaLightSampler` (`src/libshader/shading/areaLightSampler.h`: `areaLight()` and `sampleEmitters()`), implemented by the hiders. Shading cannot include Geometry (constitution Principle VIII), so every geometry-derived light kind of this spec can reach emitters only through an interface of that shape.
- `ITracer::occluded(context, ray, excludeLight)` (services 2.6.0) answers a binary occlusion probe with the emitter set of one light excluded by identity. It is what an exact visibility query is built on.
- The photon pass reaches classic lights through the illumination hook (`IIlluminationHook`, gotcha 23), which hands over operands (position, axis, angle), not `(L, Cl)`, and reaches a bound light through `CHider::sampleEmitters` (call site `kAreaLightPhotonSite`).
- `src/ri/transport/capability.h` reserves the names `light-sampling` and `light-emission-sampling` and says a spec adds one when it needs it (a MINOR step of the integrator interface). No hider provides them and no integrator requires them today.
- `src/common/sampling.h` has the keyed sub-streams (`SubstreamKey`, `substream(...)`, `get2D`, `get3D`, `get4D`) and a list of renderer-side call sites; `0xFF20` to `0xFF2F` is reserved for spec 057 and spec 040 was told not to use it. Spec 039 (FR-010) assigns light selection and light samples to the transport side and says they come from sub-streams; it defines keys from camera, cell and child identities, and no key for a light subpath that starts at a light.
- `src/common/spectrum.h` is the `Spectrum` value type of D18. `checkPluginVersion` has an overload for in-process tables (spec 030) and `common/kindRegistry.h` holds the name rules both existing registries share.
- `kRendererServicesVersion` is `{2, 9, 0}` (`rendererServices.h`).
- The shipped light shaders that contain `illuminate` or `solar`: `arealight`, `distantlight`, `finite`, `mtorDirectionalLight`, `pointlight`, `rayarea`, `raydistant`, `quadlight`, `raypoint`, `shadowspot`, `shadowarea`, `shadowpoint`, `shadowdistant`, `spotlight`, `spherelight`, `windowlight`, `uberlight`; `ambientlight` and `defaultlight` are the non-`illuminate` lights.

### What the maintainer's plan requires (the target)

A **light service** in the Shading domain (D30, decision 2) that a transport-side consumer asks two kinds of question: *direct* (give me a light sample as seen from this reference point, and the density it was drawn with) and *emission* (give me a light-subpath start, and evaluate the emission and its densities at a position and direction I name). Three kinds of light sit behind one versioned light interface: C++ lights (point, spot, distant, rect/quad, sphere, mesh, environment), RSL 2.0 plausible lights (only the slot, wired by spec 047) and classic `LightSource` shaders through an adapter that turns `illuminate`/`solar` into a delta sample `(L, Cl)` (D10). A geometry-bound classic `AreaLightSource` (spec 057) is a **non-delta** kind with area-measure densities; only point-like classic lights use the delta adapter. Every visibility query says whether its answer is exact or approximate (§5.6). With no consumer of the service (`Integrator "classic"`, the default), nothing changes.

### User Story 1 - A consumer gets a direct light sample with a documented measure, for every C++ light kind (Priority: P1)

A contributor writing an integrator (spec 042) asks the service, for a reference point and a three-number sample, for a light sample. The answer carries the incident direction, the radiance or intensity, the distance, the density of the direction and the density of having chosen that light, and says whether the light is a delta light. Every number states its measure. For the non-delta kinds (rect/quad, sphere, mesh, environment) the density is a solid angle density; for the delta kinds (point, spot, distant) it is not defined and the sample says so. A second call, `pdfDirect`, returns for a given reference point and sample the same density `sampleDirect` returned.

**Why this priority**: this is the capability the issue names first; spec 042 cannot estimate direct lighting, or weight it against BSDF sampling, without it.

**Independent Test**: unit tests with no render: for each C++ kind, draws at a fixed reference point, the density integrating to 1 over the directions the light can be reached from, `sampleDirect`'s density equal to `pdfDirect`'s, and a Monte Carlo irradiance equal to the closed form.

**Acceptance Scenarios**:

1. **Given** a rect/quad light and a reference point in front of it, **When** 10^6 samples are drawn, **Then** the mean of `Li * cos / pdf` equals the closed-form irradiance within the measured noise, and the density integrates to 1 over the solid angle the quad subtends.
2. **Given** a sphere light and a reference point outside and one inside it, **When** samples are drawn, **Then** each is on the part of the sphere the point can see (or the whole sphere from inside, as the documented convention says) and the density matches that domain.
3. **Given** a point, a spot and a distant light, **When** a sample is drawn, **Then** it is marked delta, carries no solid-angle density, and its `Li` equals the closed-form value for the light's documented radiometric convention (inverse square for point and spot, none for distant, the cone factor for spot).
4. **Given** an environment light and a reference point, **When** a sample is drawn, **Then** the distance is reported as unbounded by the documented convention and the density is a solid angle density that integrates to 1 over the sphere.
5. **Given** a mesh light of triangles of very different areas, **When** samples are drawn, **Then** triangles are chosen in proportion to area (a chi-square within the project's noise bound) and the density at each sample is the area density converted to solid angle at the reference point.
6. **Given** a draw that falls where the light cannot illuminate the reference point (behind a one-sided emitter, outside a spot cone), **When** the sample is returned, **Then** it carries zero contribution and a density that never makes the consumer divide by zero or return a non-finite value.
7. **Given** two lights are eligible for the reference point, **When** a sample is drawn, **Then** the sample carries the probability of having chosen its light as its own field, separate from the direction density, and the documentation states that the consumer divides by the product.

---

### User Story 2 - A classic `LightSource` shader works through the service and gives the same `L` and `Cl` as `illuminance` (Priority: P1)

An author with existing scenes keeps every `LightSource` shader. Through the adapter, a point-like classic light (`pointlight`, `spotlight`, `distantlight` and the others whose `illuminate` or `solar` yields one direction per receiver) is a delta sample whose `(L, Cl)` at a reference point are exactly the `L` and `Cl` the same light leaves for `illuminance` at that point today, in `.rslo` and in `.slo`.

**Why this priority**: it is the issue's acceptance statement and the proof that the adapter is a wrapper and not a second implementation (035's FR-019 names the light-iteration entry points as what the adapter wraps).

**Independent Test**: for each shipped light shader, in both formats, at a grid of reference points, compare the `(L, Cl, Ol)` the adapter returns with the values the state holds after `iterateLights` ran the same light at the same point. They are equal bit for bit.

**Acceptance Scenarios**:

1. **Given** each shipped light shader that contains `illuminate` or `solar`, **When** the adapter samples it at a reference point, **Then** `L`, `Cl` and `Ol` equal the values `illuminance` sees at that point.
2. **Given** a light with a cone or an exponent that puts the receiver outside the light's reach, **When** the adapter samples it, **Then** the sample carries no contribution, as `illuminance` sees none.
3. **Given** a light with `__category`, `__nondiffuse` or `__nonspecular`, **When** the adapter returns its sample, **Then** the category and the two scale values travel with the sample unchanged, so a consumer can honour them as the lighting builtins do.
4. **Given** a light whose parameter defaults are in a moving named space, **When** the adapter samples it, **Then** the defaults are refreshed at the sample's shutter fraction exactly as `iterateLights` refreshes them (GitHub #285).
5. **Given** `Option "shade" "closuremode" "closures"`, **When** an integrator asks the adapter for a sample, **Then** the light runs: the lighting gate is the surface step's and the adapter is not inside it.

---

### User Story 3 - A geometry-bound classic `AreaLightSource` is a non-delta light with area-measure densities (Priority: P1)

A light created by `AreaLightSource` (spec 057) is a light kind of the service that is **not** delta: the sample is a point on its emitters drawn by area through the spec 057 sampler, the density is the area density `1 / totalArea`, and the contribution is what the light shader computes at that point (`Cl`), which already carries the shader's emitter cosine and distance falloff (057, Decision A). The mesh C++ light reuses the same emitter sampler.

**Why this priority**: it is what makes a spec 057 scene usable by an integrator, and the brief names it explicitly.

**Independent Test**: the quad and disk scenes of spec 057 queried through the service: the closed-form irradiance within noise, the density integrating to 1 over the emitter's area, thread-count identity.

**Acceptance Scenarios**:

1. **Given** a bound quad light running `arealight`, **When** samples are drawn at a plane point, **Then** the estimate from the service equals the closed-form irradiance and `iterateBoundAreaLight`'s, within the measured noise.
2. **Given** the sample, **When** it is read, **Then** the documentation and the sample's measure field state that the density is area density and that the shader's own geometry term is already inside the contribution (Conflict C-1, settled: area measure, geometry term included, no solid angle density).
3. **Given** a bound light with no sampleable emitter, **When** a sample is requested, **Then** it contributes nothing and the one-time report spec 057 makes (A7) is not repeated per call.
4. **Given** a bound light and a classic point light in one scene, **When** the service lists the eligible lights, **Then** the point light is delta (adapter) and the bound light is not.

---

### User Story 4 - A consumer evaluates emission and its densities at a position and direction, and samples a light subpath start (Priority: P2)

A bidirectional or photon-style consumer asks `sampleEmission` for a start (a ray, the emitted radiance, the density of the position by area, the density of the direction by solid angle, the selection density) and, for any light, light point (the `OrLightPoint` record) and direction, `pdfEmission` and `evalEmission`. Evaluating at a *given* point and direction (not only sampling) is what BDPT connections and MIS need, so it is reserved in this first version.

**Why this priority**: the issue names it, and it costs far less to shape the interface now than to change it under a consumer later. No consumer exists in this spec, so it is P2: the interface and its unit tests are required, an integrator is not.

**Independent Test**: unit tests: for each kind that supports emission, `evalEmission` and `pdfEmission` at the sampled point and direction equal what `sampleEmission` returned; the total power estimated from emission samples equals the closed-form power of the light.

**Acceptance Scenarios**:

1. **Given** a rect, a sphere, a point, a spot, a distant and an environment light, **When** emission is sampled, **Then** each estimate of the total emitted power equals the analytic power within noise, with the delta components (a point's position, a distant light's direction) flagged by the documented convention.
2. **Given** a sample, **When** `pdfEmission(light, point, dir)` and `evalEmission(light, point, dir)` are called with its light point and direction, **Then** they return what the sample carried, with no ray intersection inside the service.
3. **Given** a light kind that cannot answer emission queries, **When** one is made, **Then** the service says so by a documented result, never by a zero that reads as "no light".
4. **Given** a bound classic light and no shading call in progress (a light-subpath start in a rendering loop), **When** emission is sampled or evaluated, **Then** the answer is the one the same query gives inside a shading call, bit for bit, and the context's shading state is what it was.
5. **Given** a light declared before the first `FrameBegin`, **When** the second frame's emission set is read, **Then** the light is in it, once.

---

### User Story 5 - Every visibility query says whether it is exact or approximate (Priority: P1)

A consumer builds a visibility query for a segment and a time and states the quality it needs. The answer says the transmittance, whether the answer is valid for the quality requested, and which quality it is. A request for `Exact` is never silently answered with `Approximate` (§5.6): an unbiased integrator must never receive a shadow-map answer when it asked for exact transport.

**Why this priority**: a wrong silent answer biases every later integrator; it is a contract, not a feature.

**Independent Test**: a ray-traced C++ light answers `Exact`; an adapter light whose shader calls a shadow builtin answers `Approximate` with `valid = false` against `Exact`; an `Exact` request that the light cannot meet is reported as not valid, in a test with a light double.

**Acceptance Scenarios**:

1. **Given** an opaque occluder between a reference point and a C++ light sample, **When** an `Exact` query is made, **Then** the transmittance is zero, the quality is `Exact` and the emitter set of the sampled light is excluded from the probe by identity (as spec 057 excludes it).
2. **Given** an adapter light that computes its own shadow, **When** an `Exact` query is made, **Then** a light whose shader calls `shadow`, `visibility`, `transmission` or `environment` answers `Approximate` with `valid = false`, a light whose shader calls none is tested by the service and answers `Exact`, and nothing is reported `Exact` unless it is.
3. **Given** `Approximate` is requested of a light that can answer exactly, **When** the query is made, **Then** the exact answer is allowed and is reported as exact.

---

### User Story 6 - Draws are keyed and every answer is identical at any thread count (Priority: P1)

Every random number the service uses comes from spec 039's sub-streams, keyed by the identity of the shading point (or, for a light subpath, of the subpath), the light and the sample index. The same inputs give bit-identical outputs on one thread and on four.

**Why this priority**: determinism is a precondition of the project's regression tests and of every later integrator's parity tests.

**Independent Test**: the same sequence of service calls issued from one thread and from four gives byte-identical results; a different seed gives a different but equally distributed sequence.

**Acceptance Scenarios**:

1. **Given** a fixed reference point identity, light set and sample indices, **When** the calls are made at `-t:1` and `-t:4` equivalents, **Then** every returned sample is bit-identical.
2. **Given** the call-site constants the service takes, **When** `sampling.h` is read, **Then** they are listed there, do not overlap `0xFF11`, `0xFF12`, `0xFF20` to `0xFF2F` or any shader call site, and the list says which spec owns each.

---

### User Story 7 - Nothing changes without a consumer (Priority: P1)

With no consumer of the service (`Integrator "classic"`, the default, and every scene that exists today), every image, file, key and hash on every hider and both shader formats is byte-identical to the tree before this spec, and every light shader renders as before. The service exists, is tested by unit tests and by doubles, and is not reachable from a RIB file in a way that changes an existing scene.

**Why this priority**: it is the safety net that lets the other stories land (D2).

**Independent Test**: the full suite outside the determinism sweep, the default determinism set and the architecture check are green with no reference re-captured and no threshold changed; the byte oracle over the existing scenes is identical.

**Acceptance Scenarios**:

1. **Given** the whole existing suite, **When** it runs, **Then** every pre-existing reference matches exactly as before.
2. **Given** `ctest -L architecture`, **When** it runs, **Then** it passes with no new allowlist line.
3. **Given** a scene with classic lights and a bound area light under `classic`, **When** it renders, **Then** `iterateLights` and `iterateBoundAreaLight` compute what they computed before (their bodies are not changed in what they compute).

---

### User Story 8 - Light kinds register through one versioned light interface; the RSL 2.0 slot exists (Priority: P2)

A contributor adds a light kind by defining one table in the kind's own source file and registering it; the core is not edited. The table is a versioned C function table with a documented version history from day one, the host rejects a MAJOR it does not support with a diagnostic, and a kind can be added later from outside the core (spec 051) without a MAJOR step. A slot for RSL 2.0 plausible lights is named and refuses cleanly while spec 047 has not wired it.

**Why this priority**: D7 and D8 ask for built-in registries first through the same versioned interfaces; without it 051 would have to reshape every kind.

**Independent Test**: a test light kind defined in a test file registers through the same table the built-ins use, is sampled through the service and is rejected when its MAJOR is wrong; the RSL 2.0 slot returns the documented refusal.

**Acceptance Scenarios**:

1. **Given** a test table at the supported MAJOR and a newer MINOR, **When** it registers, **Then** it loads with one warning (the `checkPluginVersion` rule).
2. **Given** a table with an unsupported MAJOR, **When** it registers, **Then** it is rejected with a clear diagnostic and nothing of it is registered.
3. **Given** a name or alias collision, **When** a second table registers, **Then** the whole second table is refused, as the hider and integrator registries refuse.
4. **Given** a request for an RSL 2.0 plausible light before spec 047, **When** it is made, **Then** it refuses with an explicit diagnostic and does not render as a different light kind.

---

### User Story 9 - The documents tell the truth (Priority: P3)

The light-service guide, `DEVNOTES.md`, `RENDER_ARCHITECTURE_REFERENCES.md` §4.3 and §13, `DOMAIN_BOUNDARIES.md` (no new entry expected), CLAUDE.md's gotchas and Recent Changes line, and the site pages that describe lights state what was built, the measures of every field, and the conflicts C-1 and C-2 as they were settled.

**Independent Test**: grep and review; no maintained document says the service takes its samples from anywhere other than spec 039's sub-streams, or that the adapter has pdfs.

---

### Edge Cases

- **Ambient lights** (a light with no `illuminate` or `solar`, so without the `SHADERFLAGS_NONAMBIENT` flag; `ambientlight`, `defaultlight`): not a delta sample. The adapter MUST classify them explicitly (a named result), never return a zero sample that reads as an unlit receiver.
- **`solar(axis, angle)` with `angle > 0`, and bare `solar()`**: a cone of directions (spec 060 gives `L` a defined length and cone there), not a delta direction. The adapter MUST classify them explicitly.
- **A light that runs more than one `illuminate` or `solar` construct**, or the same construct under a loop: each yields its own `(L, Cl)`; how many samples one classic light then returns is part of the adapter's documented contract.
- **A light that never sets `Cl`**: `Cl` is 0 and `Ol` is 1 as `iterateLights` leaves them (spec 059); the adapter returns the same, not an error.
- **A light that calls `shadow()` itself** (or `visibility`, `transmission`, `environment`; a traced or a map call from inside the shader): classified at bind time; the service does not test visibility again and reports `Approximate`, `valid = false` against `Exact` (FR-021).
- **A light whose result depends on the receiver's normal**: the classic light shader reads `Ns` (the surface normal) in its cone test; the reference point carries a normal and the adapter passes it exactly as `iterateLights` does.
- **A reference point on an emitter of a bound light**: the bound light is skipped for its own emitters as receivers, as spec 057 skips them (FR-017 of that spec).
- **A light switched off by `Illuminate`**, or a light excluded by category: it is not eligible and is never returned.
- **A zero-area or fully trimmed emitter**, a collapsed rect, a zero-radius sphere: contributes nothing and divides by nothing.
- **A reference point inside a sphere light or behind a one-sided emitter**: documented convention, finite density, zero contribution where the light cannot reach.
- **An environment light's emission**: the position of a light-subpath start has no natural area; the convention (a disk covering the world bound, whose bound is passed in, not read from the renderer) is documented, and so is an escaped ray's `evalEmission`.
- **Motion**: the sample takes the reference point's time; a moving classic light is refreshed at that time (#285); a moving emitter is taken at the time of the sample (spec 057 A8). A light with transform motion that the service cannot evaluate at an arbitrary time reports so.
- **Network rendering** (`-P:N`): the service is not extended; where `RiLightSourceV` returns early for a server count above zero, nothing is created (spec 057 A9).
- **No JIT** (`OPENRENDER_ENABLE_JIT=OFF`): the interpreter carries everything.

## Requirements *(mandatory)*

### Functional Requirements

**The light service**

- **FR-001**: A light service MUST exist in the Shading domain (D30, decision 2). A direct query takes a reference point (position, shading normal and geometric normal where the light needs them, outgoing direction where needed, the time, and the identity of the shading point for keying), three numbers of a sample, and returns a direct light sample (FR-003). `pdfDirect` takes the same reference point and a sample and returns the density that `sampleDirect` would have drawn it with.
- **FR-002**: An emission query set MUST exist: `sampleEmission` (four numbers, returns a ray, the emitted radiance, the density of the position by area, the density of the direction by solid angle and the density of the light selection), `pdfEmission(light, point, direction)` and `evalEmission(light, point, direction)`. Point-and-direction evaluation MUST NOT need a ray intersection inside the service: the caller names the point on the light with an `OrLightPoint` record (the nine light-surface globals), which the emission sample carries. The emission sample of a bound classic area light is the shader's `Cl` at unit distance and carries the "geometry term included" flag (FR-020).
- **FR-003**: A direct light sample MUST carry: the incident direction, the contribution (radiance for an area or environment light, the documented intensity form for a delta light), the distance (the documented value for an environment light), the density of the direction and a **`measure` tag** saying which it is (`SolidAngle` for the C++ non-delta kinds; `Area` for a bound classic area light, whose sample also carries a flag that the geometry term is already inside the contribution, FR-020), the density of having selected the light as a **separate** field, a handle naming the light, a `delta` flag, and the visibility segment the consumer is to test. For a delta light the solid angle density is not defined: the sample MUST say so by its documented convention, not by a number the consumer could divide by.
- **FR-004**: The measures of every field of FR-003 and FR-002 MUST be documented in the interface and the guide: area versus solid angle, whether the selection probability is folded into any density (it is not), the conventions for delta and for environment lights, and the sign and unit conventions of every direction. The reference `RENDER_ARCHITECTURE_REFERENCES.md` §4.3 is the starting shape.
- **FR-005**: Colour values on the new interface MUST use `Spectrum` (D18, `src/common/spectrum.h`), never `.r/.g/.b` outside conversions; at a C boundary an array and a channel count.
- **FR-006**: Light selection and every random number the service uses MUST come from spec 039's sub-streams (FR-010 of that spec: the transport side owns light selection and light samples), keyed by the identity of the shading point (or of the light subpath), the light and the sample index, never from a global generator. Spec 039 defines keys that descend from camera, cell and child identities and none for a light subpath that starts at a light; this spec MUST define that keying and document it, and MUST NOT claim to reuse a key that does not exist. Decided: a light-subpath start is keyed by a frame-seeded subpath index, the light's instance key and a call-site constant of this spec's own; the shading-point draws of the direct query use keys derived from the shading point's identity as spec 039 defines them.
- **FR-007**: The call sites the service takes MUST be added to the list in `src/common/sampling.h` with their owning spec, MUST NOT overlap `0xFF11`, `0xFF12`, `0xFF20` to `0xFF2F` or a shader's own call sites, and MUST NOT overlap any range another open spec has reserved (checked at plan against the sibling worktrees).
- **FR-008**: The lights eligible for a reference point are the set `illuminance` uses: the active lights of the receiving object's attribute scope in RIB order, honouring `Illuminate` state and categories. Selection is uniform by default over the eligible lights that can give a sample: ambient lights, cone `solar` lights and the RSL 2.0 slot are listed with their class and never selected. The consumer MAY override it by passing its own per-light weights, and the selection density is returned in its own field (FR-003). An emission query uses every light of the frame: the lights bound since the previous frame ended and the lights already active at the frame's `WorldBegin`, each light once. A light switched off with `Illuminate`, a light outside the requested category and a bound light for its own emitters are never eligible. All of it is documented and testable.

**The light kinds**

- **FR-009**: Built-in C++ light kinds MUST include, as the plan states: point, spot, distant, rect/quad, sphere, mesh and environment. Each documents its radiometric convention (what the intensity or radiance parameter means, one-sided or two-sided where it applies) and its parameters. Nothing in this FR changes the meaning of any existing `LightSource` name (FR-021).
- **FR-010**: The delta kinds (point, spot, distant) MUST give a delta sample and closed-form `Li`. The non-delta kinds (rect/quad, sphere, mesh, environment) MUST give a solid angle density that integrates to 1 over the directions the light is reachable from, and a sample whose density equals `pdfDirect`'s for it.
- **FR-011**: The mesh kind MUST reuse spec 057's emitter sampler (area weighted selection, a pure function of two numbers, trims honoured) through a Shading-owned interface implemented by Hiders (the shape of `IAreaLightSampler`). Shading MUST NOT include a Geometry header, and no new allowlist line is added (Principle VIII, FR-024).
- **FR-012**: The analytic kinds (rect/quad, sphere, the distant light's disk, the environment's map) MUST do their sampling math in Shading and MUST NOT call Geometry's area tables. The light-only sampling math (solid angle sampling of a quad or a sphere, cone and disk sampling, sphere-light conversions) lives in a new Shading file for lights; only the frame and basis helpers the BSDF math (`bsdfMath.h`) already exports are reused, and D19's library is not restructured.
- **FR-013**: The RSL 2.0 plausible light kind MUST have a named slot in the registry and the interface: registration is possible, a request for it before spec 047 refuses with an explicit diagnostic and renders nothing else in its place. Nothing of RSL 2.0 is implemented here.

**The classic adapter**

- **FR-014**: A classic `LightSource` shader MUST be a light kind of the service through an adapter that turns `illuminate`/`solar` into a delta sample whose `(L, Cl)` and `Ol` are the values the existing execution path leaves at the reference point. The adapter MUST reuse that path (`prepare`, `refreshMovingDefaults`, `illuminate`, and the saved light state of `CShadedLight`: `savedState`, `savedOl`, `distant`) and MUST NOT reimplement a light's execution. `iterateLights` and `iterateBoundAreaLight` MUST NOT change in what they compute: `iterateLights` is split into helpers with the same statements in the same order, which the adapter shares, and `iterateBoundAreaLight` is not edited. Where the adapter needs an entry point they do not have, it is added beside them, and each new entry point calls `refreshMovingDefaults()` itself. At bind time the adapter MUST also classify the light shader as shadowing or not: it is shadowing when the shader declares a `shadow`, `visibility`, `transmission` or `environment` operation (the same operand evidence spec 060 reads for `timeGlobals`); FR-021 uses the result.
- **FR-015**: The adapter MUST NOT claim pdfs it cannot supply: a classic point-like light is delta and carries no solid angle density, so a consumer cannot use it in a MIS weight that needs one (§4.2).
- **FR-016**: The adapter MUST handle, by documented result, the cases in Edge Cases: ambient lights and a cone `solar` (each a named class with no density and no sample, never a zero sample), several `illuminate`/`solar` constructs in one light (one sample per construct, in program order; the count is part of the contract), a light that never sets `Cl`, and a light that traces for itself (FR-021). Emission queries on a classic adapter light answer a documented "unsupported" result. A light's `__category`, `__nondiffuse` and `__nonspecular` and its per-light `Ol` (spec 059) MUST be carried unchanged.
- **FR-017**: A classic light run through the adapter MUST NOT be suppressed by the lighting gate of `closuremode` `closures` (spec 035, FR-019): that gate brackets the surface step only, and an integrator's call is outside it.
- **FR-018**: Classic lights through the adapter MUST give the same `(L, Cl, Ol)` as `illuminance` at the same point, for every shipped light shader, in `.rslo` and `.slo` (SC-004), at the interpreter's and the JIT's own precision. A parity gap between the two formats that already exists (GitHub #115, `lightsource()`) bounds the claim and is not fixed here.
- **FR-019**: GitHub #294 (the three ambient-light runners and `iterateBoundAreaLight` read a parameter default written in a moving named space at shutter open because they do not call `refreshMovingDefaults`) is **not fixed here** (it would move existing images, FR-026) and stays in the bug queue; no `Closes #294`. The service's new entry points (the adapter, the bound-light kind, the ambient classification) call `refreshMovingDefaults()` themselves and leave the old runners untouched. Consequence, documented and pinned by a test: for a bound light with a default in a moving named space the service and `iterateBoundAreaLight` can differ until #294 is fixed, and SC-003's agreement is claimed for static defaults. The classic adapter answers emission queries with a documented "unsupported" result; the bound classic light answers them through the spec 057 emitter sampler (spec 057 photon-site keying), with the shader's `Cl` at unit distance as the emitted value, inside or outside a shading call: the query runs the shader in a 0-D state of its own and restores the previous one on every exit. The photon pass is unchanged (A7).

**Bound area lights**

- **FR-020**: A light created by `AreaLightSource` MUST be a non-delta kind of the service: the sample is a point on its emitters drawn through spec 057's sampler (`IAreaLightSampler::sampleEmitters` or a successor of the same shape), the density is the area density `1 / totalArea`, and the contribution is the light shader's own result at that point. The contribution carries the shader's emitter cosine and distance falloff (spec 057, Decision A, FR-012), the consumer MUST NOT apply a second geometry term, and the sample MUST state this by its measure field. Settled (C-1): the sample's `measure` is `Area`, its density is `1 / totalArea` and it carries a flag that the geometry term is inside the contribution; the service converts nothing, supplies no solid angle density for it (a solid angle density for MIS is left to spec 042), and `pdfDirect` for such a sample returns the same area density. Its emission samples carry the same flag. The visibility probe excludes the light's own emitter set by identity and the bound light is skipped for its own emitters.

**Visibility**

- **FR-021**: Visibility queries MUST state whether the answer is exact or approximate (§5.6): a query carries the quality the consumer needs (`Exact` or `Approximate`), the answer carries the transmittance, a validity flag and the quality it is. An `Exact` request MUST NOT be answered `Approximate` without the validity flag saying the request was not met. An exact answer MUST be built on the ray tracer's probe (`ITracer::occluded`, the semantics of `visibility()`, no volume step: spec 056). Per light, decided at bind time (FR-014): an adapter light whose shader calls none of `shadow`, `visibility`, `transmission` or `environment` is tested by the service through `ITracer::occluded` and reports `Exact`; one that calls any of them has its shadow inside `Cl`, is not tested again (no double shadowing) and reports `Approximate` with `valid = false` against an `Exact` request (`valid = true` against an `Approximate` one). The consumer decides whether to skip such a light or accept it. This is a documented limitation: `shadowspot`, `shadowarea`, `shadowpoint`, `shadowdistant`, `rayarea`, `raypoint`, `raydistant`, `uberlight`, `mtorDirectionalLight`, `quadlight` and `spherelight` are in the self-shadowing class, traced ones included (the shipped lights whose source calls one of the four).

**Interface, versions and boundaries**

- **FR-022**: The light interface MUST be a versioned C function table with `structSize`, an `OR_ABI_VERSION` version constant that starts at **1.0.0** and a documented version-history table from its first day (D7, D22, spec 037), a registry with the name and alias rules of `common/kindRegistry.h` (an exact, case-sensitive name; a collision refuses the whole table), `create` and `destroy`, and registration by a table defined in a kind's own source file. Built-in kinds register through the same tables (D8); run-time loading is spec 051 and is not built here. A MAJOR mismatch is rejected with a diagnostic through `checkPluginVersion`'s in-process overload.
- **FR-023**: The service reaches a context as a Shading-owned object that a hider installs on the context it owns, the pattern of `IAreaLightSampler`/`setAreaLightSampler()`; a context with none installed behaves as today. This spec adds **no** `CRendererServices` member and **no** `ITracer` member and does **not** step `kRendererServicesVersion`, which stays 2.9.0 (spec 052 is stated the same way, so neither spec adds a history row). Should the plan find a services change unavoidable, it is a MINOR step with a history entry (CLAUDE.md gotcha 28) and goes back to the maintainer. The light interface carries its own version independently of the services version (D22).
- **FR-024**: The service MUST live in Shading and MUST NOT add an include or link edge that Principle VIII's table forbids, nor a new line to `tests/architecture/allowlist.txt` (`ctest -L architecture`): Shading includes no Geometry, Hiders, Transport or renderer-core header; whatever must flow upward (emitters, the tracer, the world bound, a texture) is inverted through an interface Shading owns. The plan names the domains touched (constitution rule 6).
- **FR-025**: Spec 042 is the consumer and MUST NOT be needed: every requirement here is satisfiable and testable with a test double standing in for the consumer. Nothing here changes `Integrator "classic"`.

**No change otherwise**

- **FR-026**: With no consumer of the service every image, data file, key and hash on every hider and both shader formats MUST be byte-identical to the starting tree; no reference is re-captured and no threshold is widened for any pre-existing test (D2, D28). No existing `LightSource`, `AreaLightSource` or `Illuminate` name or statement changes meaning.
- **FR-027**: There is **no RIB route** to a C++ light kind in this spec: no `LightSource` name rule or prefix and no new statement (RISpec 3.2 `LightSource` takes a shader name only). FR-026 binds. The C++ kinds are exercised by unit tests and doubles, and the plan provides a **test seam** through which a test or double hands a light set to a context, which spec 042's tests use to exercise the C++ kinds (its lights are eligible at every reference point, whatever the scope, category or `Illuminate` state); image-level tests of 042 on a RIB scene can use classic point-like lights (adapter) and bound `AreaLightSource` lights only. A RIB route is a later spec.
- **FR-028**: Every new test MUST be verified red before the change and green after (constitution III). No threshold is widened and no test is disabled to reach green. Tolerances of the Monte Carlo checks come from the measured standard deviation (the method of spec 035's BSDF tests). Thread identity is tested in process by three tests with the `determinism` label; the determinism sweep gains no entry.
- **FR-029**: Documents to update: a guide for the service (`DEVNOTES_DETAILS/`, the measures of FR-004), `DEVNOTES.md`, `DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` §4.3 and the §13 row, `DEVNOTES_DETAILS/CLOSURES.md` (the 041/042 numbering of C-2), `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` (history lines of touched entries only), `CLAUDE.md` (a gotcha and the Recent Changes line) and the site pages that describe lights. A developer document does not point at a site page, and no test reads the site. No task of this spec depends on the merge; issues close through the maintainer's `Closes #80` line in the merge commit (not `Closes #294`: it stays open, FR-019).

### Key Entities

- **Light service**: the Shading object a consumer asks for direct and emission samples, densities and visibility answers.
- **Light kind**: a registered table (name, aliases, version, create, destroy, the sample, density and emission entry points); built-in kinds: point, spot, distant, rect/quad, sphere, mesh, environment, the classic adapter and the bound classic area light; the RSL 2.0 slot.
- **Direct light sample**: direction, contribution, distance, solid angle density, selection density, light handle, delta flag, visibility segment, measure tag.
- **Emission sample**: ray, emitted radiance, light point (the `OrLightPoint` record), position density (area), direction density (solid angle), selection density, light handle, flags ("geometry term included" for a bound classic light).
- **Visibility query and result**: segment, time and quality asked; transmittance, validity and quality answered.
- **Classic adapter**: wraps a light shader instance and the existing light-execution path; delta for point-like lights; classified shadowing or not at bind time; named non-delta classes `Ambient` and `Cone` carry no sample.
- **Reference point**: position, normals, time, outgoing direction where needed, and the sample identity for keying.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: For each non-delta kind (rect/quad, sphere, mesh, environment) the density returned by `sampleDirect` integrates to 1 over its domain and equals `pdfDirect`'s for the same sample, and the Monte Carlo irradiance equals the closed form (or the reference estimator) within a tolerance derived from the measured standard deviation, at a reference point in front of, beside and (where meaningful) inside the light.
- **SC-002**: For each delta kind (point, spot, distant) `Li` equals the closed-form value of the documented convention to float rounding.
- **SC-003**: A bound classic area light queried through the service converges to the closed-form irradiance of spec 057's quad and disk probes and agrees with `iterateBoundAreaLight` within the measured noise (static parameter defaults, FR-019), with the error falling as the sample count rises.
- **SC-004**: For every shipped light shader that contains `illuminate` or `solar`, in `.rslo` and `.slo`, at a grid of reference points, the adapter's `(L, Cl, Ol)` equal those `illuminance` sees, bit for bit, for the same reference point position, shading normal, geometric normal where the light reads it, time and shutter fraction.
- **SC-005**: Emission: for each kind that supports it, `evalEmission` and `pdfEmission` at a sample's own point and direction equal what `sampleEmission` returned, and the total emitted power estimated from samples equals the analytic power within noise.
- **SC-006**: Every service answer is bit-identical when the same calls are made from one thread and from four; call sites are listed in `sampling.h` and collide with none.
- **SC-007**: A visibility query for `Exact` is never answered `Approximate` without the validity flag saying so (a test with a light double that can only answer approximately).
- **SC-008**: Registration: a test light kind registers through the same tables as the built-ins; a wrong MAJOR is rejected with a diagnostic; a collision refuses the whole table; the RSL 2.0 slot refuses explicitly.
- **SC-009**: With no consumer, the byte oracle over the existing scenes, the full suite outside the determinism sweep, the default determinism set and `ctest -L architecture` are identical to the starting tree: zero re-captured references, zero widened thresholds, zero new allowlist lines (counts reported against the starting tree on macOS and on Linux, Ubuntu 24.04 with GCC 13 `-Werror`).
- **SC-010**: Every field of the interface has its measure stated in the guide, and a documentation check (`LightService_DocPaths`, in the style of `Closure_DocPaths`) finds the version, the history table and the measure table.

## Assumptions

Working assumptions the plan may revisit; none is a maintainer decision.

- **A1**: Specs 030, 035, 039, 040, 054, 057, 058 and 060 are in `master` at `c37040e2` (the spec directories and CLAUDE.md's Recent Changes list them). Issue #80 lists 030 and 035 as dependencies; 039 and 057 are added by the plan of 2026-11-05 and the brief.
- **A2**: Visibility is binary occlusion with the probe semantics of `ITracer::occluded` (no volume attenuation, as spec 057 A3); transmittance is therefore 0 or 1 in the colour channels unless the plan finds a cheap exact semitransparent form.
- **A3**: Colour is `Spectrum` with three channels (D18).
- **A4**: Emission is one-sided into the half space of the emitter's normal for the area kinds, as spec 057 A4 states for bound lights; a two-sided kind is a parameter or a later addition.
- **A5**: The consumer calls the service from the thread that owns its shading context, as `IAreaLightSampler` is called.
- **A6**: The service does not evaluate BSDFs and does not compute MIS weights: that is the integrator's (spec 042), and `RENDER_ARCHITECTURE_REFERENCES.md` §7.3 keeps MIS inside the integrator.
- **A7**: The photon hider's existing paths (the illumination hook, `kAreaLightPhotonSite`) are not changed by this spec.

## Out of scope

- The direct integrator and any consumer of the service, MIS weighting, BSDF evaluation (specs 042, 050); BDPT and path tracing.
- Run-time (`dlopen`) loading of light plug-ins and the constitution amendment that extends rule 4 to every plug-in type (spec 051, D30 decision 3).
- RSL 2.0 plausible lights and any light-shader syntax (spec 047, and 044 to 046); OSL.
- Light filters, display filters, physically based emission models beyond the radiometric conventions of FR-009, spectral transport.
- A RIB route for C++ lights (decided: none in 041), `ribOut`, Python and Lua bindings for new statements; an image-based environment map; power-weighted light selection; the solid angle density of a bound classic light for MIS (spec 042); the capability names `light-sampling` and `light-emission-sampling` (spec 042).
- Volume-attenuated shadows and participating media in visibility; shadow-map generation.
- Changing the classic light execution, the photon pass, `iterateLights` or `iterateBoundAreaLight` in what they compute.
- GI with Bxdf materials (spec 053), area-light displacement (057 A6).

## Overlaps and merge-order risks (checked 2026-12-09)

- **Spec 042 (#81, the direct integrator)**: the consumer. It depends on this spec; this spec does not depend on it. The interface shaped here is what 042 first uses, so a change after 042 starts is a MINOR step of the light interface at best.
- **Spec 052 (shading runtime library, live worktree `052-shading-runtime-library`, same base)**: it touches the Shading services headers. Neither spec steps `kRendererServicesVersion` (it stays 2.9.0; FR-023), so no history row is shared; whichever merges second still rebases over any header it shares.
- **Spec 047 (RSL 2.0 layer 4, plausible lights)**: wires the slot of FR-013; no work here.
- **Spec 051 (run-time plug-in types)**: loads the same tables from outside the core; the table must not need a MAJOR step for it.
- **Spec 057 (merged)**: `iterateBoundAreaLight` and the sampler are the pieces this spec wraps; its Decision A is the cause of Conflict C-1. **Spec 035 (merged)**: its lighting gate (FR-019) and the statement that "the light-iteration entry points are what 041's classic adapter wraps" (spec 035 §Overlaps).
- **Open Bug Tracker issues** that bound claims: #294 (stays in the bug queue, FR-019), #115 (the `lightsource()` format gap), #68 (the illumination hook hands over a varying operand's first active point), #273 (the light cache's `costheta` pointer comparison), #271 (`L`/`Cl`/`Ol` diagnostics), #163 (the photon map differs run to run). None is fixed here.
- **Sampling call-site list** (`src/common/sampling.h`): 057 reserved `0xFF20` to `0xFF2F`; FR-007 requires a new range that collides with no sibling.
- **Closing issues**: `Closes #80` in the maintainer's merge commit.

## Discrepancies and conflicts (found at the specify stage)

- **C-1 (settled at clarify)**: reference §4.3 gives `DirectLightSample::pdfDirection` in sr^-1 and the consumer of §6.3 divides by it, while spec 057 Decision A has the shader own the emitter cosine and 1/r^2. Converting a bound classic light to solid angle would apply the geometry term twice. Decided: the bound light's sample carries an area measure, a `measure` tag and a flag that the geometry term is already inside the contribution (FR-003, FR-020); no solid angle density is supplied here, MIS against BSDF sampling is spec 042's. At plan approval the flag was extended to the emission samples of a bound classic light (session 2026-12-10).
- **C-2 (document discrepancy)**: `DEVNOTES_DETAILS/CLOSURES.md` ("Decisions implemented, and what is left") lists **041** as "the direct integrator and its consumer" and **042** as "the integrator selection". The brief, issue #80 and #81 and `RENDER_ARCHITECTURE_REFERENCES.md` §13 make 041 the light service and 042 the direct integrator. This spec follows the issues; the FR-029 documents update lists the file for the maintainer to correct.
- **C-3 (spec text versus issue)**: issue #80 names 030 and 035 as dependencies and does not name 039, 057 or the sampler it relies on; the brief and the plan add them (A1).

## Resolved questions (clarify, 2026-12-09)

F1 to F8 and Q1 to Q3 were answered; see the Clarifications section. F1: no RIB route (FR-027). F2: area measure, geometry term included (FR-020). F3: illuminance's set, uniform default, consumer override (FR-008). F4: classic emission unsupported, bound light through the 057 sampler (FR-019). F5: capability names left to 042. F6: hider-installed object, no services step (FR-023), own key family (FR-006). F7: constant radiance only. F8: named classes, one sample per construct (FR-016). Q1: FR-021. Q2: FR-019. Q3: FR-012.

## References

`DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` §4.1 to §4.3 (light kinds, the service), §5.6 (visibility), §6.2 and §6.3 (the estimators and the consumer's loop), §7.2 (solid angle to area), §9 (plug-in ABI), D1, D2, D7, D8, D10, D18, D19, D21, D22, D28, D30; CLAUDE.md gotchas 23, 24, 28, 46, 48, 49, 52; constitution Principle VIII and rule 4; specs 030 (registries, `checkPluginVersion` overload), 035 (FR-019, the lighting gate, `Spectrum`), 039 (FR-010, sub-streams), 057 (the emitter registry, `IAreaLightSampler`, Decision A), 059 and 060 (`Ol` per light, `L` in `solar`, the traced `shadow()`); GitHub #80, #81, #294.
