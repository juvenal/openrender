# Feature Specification: shadow() Consistent with the RISpec, Pixar's Ray-Tracing Note and Pixie

**Feature Branch**: `060-shadow-consistency`

**Created**: 2026-12-01

**Status**: Draft

**Input**: GitHub issue #286, "Spec 060: shadow() consistent with RISpec 3.2/3.3, Pixar's ray-tracing note and Pixie, in .rslo and .slo", with the maintainer's seven decisions of 2026-12-01 (encoded under Clarifications) and the issues it folds in: #276, #271, #274, #148, #104, #256 and #265. #279 is read and recorded as an overlap, not fixed here. Base: master `13f58c75` (#288 and #291 included) merged into the branch, which is the starting tree. Follows spec 059 (L, Cl and Ol in light blocks, merged) and spec 054 (camera hits shaded as cells, merged); runs in parallel with specs 058 and 034 (overlaps under Assumptions).

## Clarifications

### Session 2026-12-01 (maintainer decisions, taken before the specify stage)

These are requirements, not open questions.

1. **`shadow()` works from any shader type.** The map form is legal everywhere. The traced form (`"raytrace"`): in a light (`illuminate`/`solar`) the ray ends at `Ps - L`; in any other shader (a surface, a volume shader) inside `illuminance` it ends at `Ps + L`, the light's position; outside any light state it answers 0 and warns once, as today (#236). How a solar light gives a surface an end point beyond the scene is left to the plan.
2. **`"bias"` is ignored on a traced call**; the trace bias (`Attribute "trace" "bias"`) applies. A map lookup keeps `"bias"` as RISpec Table 15.2 defines it.
3. **The `solar` `L` length is fixed** (today `axis * diag^2`). This changes the volume segments of a solar light's shadow rays (spec 056): the determinism sweep and `-L volume` are required validation.
4. **The four-point form is added**, for maps and for traced calls.
5. **The `"shadow"` map name (tracing by name) and the `"sampleBase"` spelling are deprecated**, each with one warning.
6. **The frame-static `PARAMETER_TIME` over-approximation is fixed**: a shader calling `shadow()`, `environment()`, `transmission()` or `visibility()` no longer makes a frame non-static for shading (gotcha 50) when nothing in it moves. The method is chosen at plan.
7. **The probes whose traced shadow answers 0 are fixed** so they test something: `jit_pl_envshadow_probe`'s `raytrace_*` cases and `cl_gate_probe`'s `r_shadow`.

### Session 2026-12-02 (clarify stage)

Answered by the maintainer:

- **The `L`, `Cl` and `Ol` half of #271 (a diagnostic for a use of those globals outside a block) is out of scope.** #271 stays open after this spec merges; this spec covers only #271's traced-`shadow()` warning (FR-020, FR-021), names the issue and does not close it, and the maintainer does not write `Closes #271` for it.

Answered by the maintainer (clarify questions, all three recommendations accepted):

- **Decision 6 reference re-renders are accepted conditionally.** The plan measures the affected list first (grid-shade observer, oracle, sweep); each reference that moves is named and approved one by one before it is re-captured; no threshold is widened and no test is disabled; an empty list changes nothing (FR-025, SC-006).
- **The `Shadow276_*` probes are rewritten, not deleted.** All 40 probes and the 5 probe shaders are kept (the 40 are the fix/276 set: raytrace and reyes, two formats, no `camerahits` dimension, so they do not include the `hits` variants; this spec adds the raytrace `hits` variants as further tests on the same cases), the `surface_*` cases are inverted under decision 1, and the `solarlen_*` and `trans_*` cases carry over (SC-001).
- **Ray origin.** A traced `shadow()` runs from its argument point `P` to the light's position (`Ps - L` in a light, `Ps + L` in a surface), per rayintro: one rule for lights and surfaces. The acceptance test covers an argument offset along `N`. The plan inventories every light that passes a point other than `Ps`; its image changes under the same approve-one-by-one rule as the first item (FR-006, FR-010-style inventory in the validation record).
- **Documentation targets (confirmed with the docs session, 2026-12-02).** `docs/site/content/manual/reference/interior-and-exterior-shaders.md` exists, but only on the unmerged branch `docs/hugo-viewport`; in this tree the stale text is in the Volume Shading row of `references/renderman-rispec.md` and the Interior & Exterior section of `solid-csg-operations.md` (on that branch both already point to the new page). 060 changes, on that page, line 30 (the rays listed say a ray-traced `shadow()` is one "a surface shader spawns"; a light's `shadow()` is not mentioned) and line 40 (segments end "at the light or destination of `transmission()` or `shadow()`"). Other pages that describe a traced `shadow()` and must agree (under `docs/site/content/manual`): `tutorials/raytraced-shadows.md`, `tutorials/soft-raytraced-shadows.md` ("traces one ray from each shaded point straight at the light"), `reference/raytraced-shadows-and-reflections.md`, `reference/raytracing-in-sl.md`, `reference/sl-functions.md` (the `shadow()` prototype, left for this spec by the maintainer's rule) and `reference/attributes.md`. The named shadow modes (`"shadow"`, or the shader's own `"reflection"`/`"shadow"` name) are documented nowhere on the site; this spec's documentation update documents them. No site scene shows ray direction explicitly; the page images a change in a light's `shadow()` ray could move are `raytraced-shadow-opaque.png`, `raytraced-shadow-opacity.png`, `soft-shadow-1-sample.png` and `soft-shadow-64-samples.png`; they pass `Ps`, so FR-006's rule may leave them unchanged. The plan measures them under the one-by-one approval rule, and the docs session, not this spec, re-renders a page image. `docs/site` is not edited at the clarify stage; where each page lives at plan time depends on whether `docs/hugo-viewport` has merged, and if it has not, the plan coordinates the wording with the docs session instead of editing that branch. No task of this spec depends on another branch's merge.

Recorded as facts (found by reading master `2a2f9d15` and this tree at the clarify stage; the branch has since taken master through `13f58c75`; none needed a decision):

- **#290 moved the test-only shaders.** `jit_pl_envshadow_probe` is a test shader under `tests/shaders/probes/` since #290, not part of the shipped library, and tests find it through `SHADERS=${OPENRENDER_TEST_SHADERPATH}`. The spec names shaders, not directories. The 137-shader checks (`ShaderCompilerImmutability`, `Shaders_BytesUnchanged`, `sloinfo137`) still read both directories, so the probe's bytes are still pinned (FR-030).
- **`jit_pl_envshadow_probe`'s pinned bytes move.** Fixing its `raytrace_*` cases (decision 7) changes its `.rslo` and `.slo`: `tests/shaders/references/jit_pl_envshadow_probe.rslo` and its `.rslo`/`.slo` lines in `src/libshader/tests/reference/{macos,linux}/shaders.sha256` are re-captured on each platform, and `tests/shaders/references/sloinfo137/{rslo,slo}.txt` if its parameter list changes. Every other compiled byte of the 59 shipped shaders and the 78 probes is unchanged (SC-004); a test shader elsewhere that names `time`, `dtime` or `dPdtime` gains the optional `.slo` node and records format 2.2.0 (research R5).
- **The `Shadow276_*` probes assume the opposite design and are rewritten, not deleted.** Their `surface_*` cases expect a surface's traced `shadow()` to answer 0 always; under decision 1 they invert (1 toward the light, 0 away from it). The `solarlen_*` and `trans_*` cases carry over; the five probe shaders are kept and adapted (SC-001).
- **The volume side of a surface-side ray is the existing rule on the corrected direction.** Spec 056's rule is unchanged (`Exterior` when `dot(dir, N) > 0`, else `Interior`, gotcha 36). Today's surface-side ray points to the mirror point, so it picks the wrong side's volume shader for the same geometry; after decision 1 the ray points toward the light and the shader of the side the ray really leaves into attenuates it. A light's `shadow()` keeps `lightSideN`. Scenes with an `Interior`/`Exterior` shader and a surface calling a traced `shadow()` change image; none is known (no shipped shader calls `shadow()` from a surface); the determinism sweep and `-L volume` measure it.
- **The documentation target `interior-and-exterior-shaders.md` is not in the tree** (it exists only on the unmerged branch `docs/hugo-viewport`). FR-031's update goes to the pages that carry the stale statement here: the Volume Shading row of `docs/site/content/references/renderman-rispec.md` (line 30, "ray-traced `shadow()`" spawned by a surface shader) and the "Interior & Exterior shading" section of `docs/site/content/manual/reference/solid-csg-operations.md`. See the confirmed documentation targets above.
- **#148 looks already fixed; the nested-call test stays as the evidence.** `CShadingContext::shade()` saves `inShadow` on entry and restores it on exit (`shading.cpp`, `savedInShadow`) and no `assert(inShadow == FALSE)` remains. No test is known to render a shader on a shadow hit with hit mode `"shader"` that calls `transmission()` or a traced `shadow()`; FR-029's test is kept either way. If it passes on the starting tree, the plan records #148 as verified fixed with the commit that fixed it and the spec does not claim to fix it.
- **Decision 6 may move references in still, open-shutter scenes.** The scenes affected are those with an open shutter, motion sampling on, nothing moving, a bound shader that calls one of the four builtins and no explicit `time` read. A scan of every RIB in the tree (including generated `.in` files) found no such scene: the still open-shutter scenes (`arealight-emittermotion-static0-{raytrace,reyes,zbuffer}`, `blobby-motion-still-{raytrace,reyes,zbuffer}`, `cell-strata-static-{reyes,reyes-cells}`, `cell-time-openstatic-raytrace`) bind `matte`, `constant`, `al_surface_matte`, `arealight`, `cell_probe_surface`, none of which calls them. Scenes built in C++ or by a generator are not covered by the scan, so the plan lists the affected tests by measurement (the grid-shade observer, the oracle and the sweep), and each reference that moves is named and approved one by one before it is re-captured (FR-025, SC-006). If the list is empty, nothing is re-captured.
- **#279 is an overlap, recorded, not absorbed.** See Assumptions.
- **Overlap with spec 058 (#267), running in parallel.** Both touch `situation.cpp`, `shadingProducer.cpp` and `kRendererServicesVersion`; whichever merges second rebases and takes the next MINOR step (Assumptions, FR-034).
- **Master moved after the specify stage** (to `2a2f9d15` at the clarify stage: #290 and #283, JIT string-literal operands; then #288, the probe-depth gate; then #291, the scale-free `Ng` fallback). The branch holds master `13f58c75` merged, and that tree is this spec's base (the starting tree). Shader paths below name shaders.

### Also settled by issue #286

- Every parameter of Table 15.2 is accepted by both forms; an unsupported one is ignored, never refused (RISpec 3.2 and 3.3), so `"sblur"` and `"tblur"` stop failing.
- The traced form's parameter set is `transmission()`'s (`"samples"`, `"minsamples"`, `"samplecone"`, `"samplebase"`, `"label"`, `"subset"`, `"hitmode"`, `"hitsides"`) plus Pixie's `"maxdist"`; Table 15.2 maps onto it as Pixar's own light does (`"blur"` to `"samplecone"`, `"width"` to `"samplebase"`).
- The traced result is occlusion: `1 - transmission` (the float form is the mean of the channels), so semi-transparent occluders count. It is documented as such.
- Pixie's forms stay: the colour form, `"fill"`, `"maxdist"`, `"samplecone"`, `"label"`.
- `solar(axis, angle)` honours its angle (#274).

## User Scenarios & Testing *(mandatory)*

### Measured starting point (2026-12-01, master `80f69ded`, re-read at the plan stage on master through `12e96f07` and at the analyze stage on `13f58c75`; from reading the source and from issue #286's measurements; nothing was built for this stage)

- **Light, traced:** the ray goes from `Ps` to `Ps - L` (interpreter `SHADOWEXPR`, JIT `jitEnvironment`). Correct in a light, where `L` points from the light to the surface.
- **Surface, inside `illuminance`:** the same expression runs. A surface's `L` is the light's saved `L`, negated at the end of `illuminate`, so `Ps - L` is the mirror point of the light: occluders toward the light are missed and objects behind the surface cast shadows (#276; 16 of the 40 `Shadow276_*` probes failed on the master of 2026-11-22).
- **Solar, seen from a surface:** the end of `solar` saves `normalize(-L)`, so a surface sees a unit `L` and a surface ray would end one unit away. **Solar, seen from the light:** `solar` sets `L = axis * dot(R, R)` with `R` the world bound's diagonal, so the ray's length is `|axis| * diag^2`: in a scene under about 1 unit across, or with a short `axis`, the ray stops before the occluder. A no-argument `solar()` sets `L = Ps`.
- **`solar(axis, angle)`** reads `angle` only to hand it to the illumination hook; both backends never test the light direction against the light's own cone (#274).
- **`"bias"`** on a traced call is bound and sent to the rays; **`"sblur"`/`"tblur"`** are refused at bind; **the four-point form** does not compile (`Function "shadow" is not found`); **`"sampleBase"`** is the only spelling the traced parameter binder accepts.
- **Outside a light state** a traced call answers 0, builds no ray, reads no `L` and warns once (#236, gotcha 48).
- **Frame static decision:** `shadow`, `environment`, `transmission` and `visibility` carry the time bit, and the core's decision (`rendererFrame.cpp`, `noteObject`) counts it as "a bound shader reads time". A frame with an open shutter and motion sampling on, where nothing moves, becomes non-static as soon as one bound shader calls one of them; reyes and the raytrace cells then shade it at 17 time strata (up to 17 times the shading cost).
- **#148 looks already fixed in code (to be verified, not assumed):** `traceTransmission` now saves `inShadow` on entry and restores it on exit (spec 056's commit), and no `assert(inShadow == FALSE)` remains in the source. The issue is still open on GitHub, and no test is known to exercise a shader on a shadow hit with hit mode `"shader"` that calls `transmission()` or a traced `shadow()` in a Debug build.
- **#104:** the name-keyed resource cache returns whichever object was loaded first for a file name, and the caller casts it to the class it expects (a texture where a shadow map is wanted, or the reverse).
- **#256, #265:** `MakeShadow` on the depth file a `"shadow"`/`"zfile"` display writes reports scanline-read errors for the tiled TIFF (the map is still written); a depth file under a name that does not end in `.tif`/`.tiff` is refused, because the readers choose the format by suffix with no fallback.
- **Probes that test nothing traced:** `jit_pl_envshadow_probe` (`raytrace_*` cases) and `tests/closures/shaders/cl_gate_probe.sl` (`r_shadow`) call the traced form outside `illuminance`, where it answers 0. Both are test shaders. `jit_pl_envshadow_probe`'s compiled bytes are pinned all the same, because the 137-shader checks (`ShaderCompilerImmutability`, the per-platform `shaders.sha256`) read the shipped and the probe directories; `cl_gate_probe`'s are not pinned.
- **No shipped shader calls `shadow()` from a surface.** `raypoint.sl`, `shadowpoint.sl`, `volume_shadow_light.sl` and the other shipped users are lights.

### What the standard and the sources require (the target)

Where each rule comes from is named, because the spec follows the RISpec where it defines something and goes beyond it only where the sources below say so.

- **RISpec 3.2 section 15.7.3 and Table 15.2 (the map form).** `shadow(name, P)` and the four-point `shadow(name, P1, P2, P3, P4)` return the fraction of the shaded points that lie farther from the light than the depth the map recorded (1 fully shadowed, 0 fully lit). The parameters are `"blur"`, `"sblur"`, `"tblur"`, `"width"`, `"swidth"`, `"twidth"`, `"samples"`, `"bias"`, `"filter"`. Section 15.7: a parameter an implementation does not support "should be ignored". No shader-type rule exists; "Normally a shadow map is associated with a light source" is the only statement.
- **RISpec 3.2 section 7.1.3.** A shadow map is made from any depth image the renderer writes (the basis of #256 and #265).
- **RISpec 3.2 section 13.3 and Tables 12.1 and 12.2.** `solar(axis, angle)` casts light "from only directions inside a cone"; no length is defined for `L` inside `solar` (the length fixed here is an implementation choice, which is why decision 3 may change it). `L` points from the light to the surface in a light and "towards the light source, but may not be normalized" inside `illuminance`.
- **Beyond RISpec 3.2: the PRMan 13.5 edition of section 15 ("3.3" for short).** The colour-returning forms of `shadow()` (no semantics given; Pixie's meaning fills it) and `"bias"` as a uniform float.
- **Beyond RISpec: Pixar's "A Tour of Ray-Traced Shading in PRMan" (rayintro).** The map name `"raytrace"` calls the same underlying mechanism as `transmission()`; the ray's from point "is always the lightsource location"; `"bias"` "is ignored for ray tracing" and `Attribute "trace" "bias"` applies. It has no example of a surface calling it.
- **Beyond RISpec: Pixie.** The colour form's transparency-shadow-map meaning; `"fill"`, `"maxdist"`, `"samplecone"`, `"label"`; the second traced name `"shadow"` (deprecated here); `Attribute "visibility" "int transmission"` as what blocks a traced shadow.

### User Story 1 - A surface traces its own shadows toward the light (Priority: P1)

A shader author writes a surface that, inside `illuminance`, multiplies each light's contribution by `1 - shadow("raytrace", P)` (a surface-side shadow for a light that casts none of its own). An object between the surface and the light shades the surface; an object on the far side of the surface does not. The same holds for a distant (solar) light, however far the occluder stands and whatever the scale of the scene, in `.rslo` and `.slo`, on every camera hider.

**Why this priority**: it is the defect of #276 and decision 1, and the one behaviour a shader author sees as a wrong picture. It is independently testable with one receiver, one occluder and one probe pixel.

**Independent Test**: the `Shadow276_*` receiver-and-occluder scene (an 8 x 8 frame, a camera-invisible opaque occluder disk, one probe pixel) with the surface cases re-derived under decision 1; a surface that sums the shadow over its lights; read the pixel in both formats and on reyes and raytrace.

**Acceptance Scenarios**:

1. **Given** a point light and a surface calling a traced `shadow()` inside `illuminance`, **When** an occluder stands between the point and the light, **Then** the call answers 1; **when** the occluder stands on the far side of the surface, **Then** it answers 0.
2. **Given** a solar light and the same surface, **When** an occluder stands 0.5, 1.5 or 10 units toward the light, **Then** it answers 1 at every distance inside the scene; **when** it stands 0.5 or 1.5 away from the light, **Then** it answers 0.
3. **Given** a light that traces its own shadow inside `illuminate`, **When** it renders, **Then** it is unchanged (`Ps - L`).
4. **Given** a volume shader (spec 059's `illuminance` extension) that calls a traced `shadow()` inside `illuminance`, **When** it runs, **Then** its ray ends at the light's position as a surface's does.
5. **Given** the same scenes, **When** rendered from `.rslo` and from `.slo`, **Then** the probe pixels are identical.
6. **Given** a surface that calls a traced `shadow()` outside any light state (outside `illuminance`, after the loop, or with no lights), **When** it runs, **Then** it answers 0 and warns once, as #236 made it.

---

### User Story 2 - A solar light's shadow reaches the occluder at any scale, and its cone is a cone (Priority: P1)

A shader author writes a distant light that traces its own shadow. The shadow ray always reaches past the world bound, whatever the scene's size or the length of the light's `axis`. A `solar(axis, angle)` light with a non-zero angle lights a surface from the directions inside its cone only; angle 0 is a single direction.

**Why this priority**: it is decision 3 and #274, and the shipped `shadowdistant` depends on it; it is independent of the surface rule (a light's own call).

**Independent Test**: the `Shadow276_solarlen_*` cases (a scene 0.35 across with the occluder 0.2 toward the light; a scene 1.5 across with an axis 0.1 long and the occluder 0.6 away; the repro scene; the far-side control), and a parity scene lighting a plane with `solar(D, 0)` and `solar(D, PI)`.

**Acceptance Scenarios**:

1. **Given** a solar light that traces its own shadow, **When** the scene is under one unit across, or the axis is shorter than one unit, **Then** an occluder toward the light still shadows, and one on the far side does not.
2. **Given** `solar(D, 0)` and `solar(D, PI)` with a receiver whose normal is perpendicular to `D`, **When** each renders, **Then** they no longer light it identically (the wide cone reaches directions the narrow one does not), as RISpec section 13.3 requires.
3. **Given** a no-argument `solar()`, **When** its light traces a shadow, **Then** the ray has a defined end point beyond the world bound (it no longer degenerates to `L = Ps`).
4. **Given** a scene that reads `length(L)` inside a `solar` block, **When** it renders, **Then** the change of `L` is the documented one and every scene that changes is named in the validation record.
5. **Given** a solar light and a camera in the rays' volume, **When** a shadow ray crosses an `Interior` or `Exterior` volume (spec 056), **Then** its attenuation is computed over the new, longer segment, and the determinism sweep and `-L volume` pass.

---

### User Story 3 - Every standard parameter and form is accepted (Priority: P1)

A shader author copies a `shadow()` call from the RISpec, Pixar's notes or Pixie: `"sblur"`, `"tblur"`, `"swidth"`, `"twidth"`, `"filter"`, the four-point form, `"samples"`, `"samplecone"`, `"samplebase"`. The shader compiles and runs in both formats; a parameter the renderer does not support is ignored, never refused. On a traced call `"bias"` has no effect; `Attribute "trace" "bias"` does.

**Why this priority**: it makes the call usable as the standard documents it, and encodes decisions 2 and 4. It is independent of the surface rule.

**Independent Test**: a parameter matrix (each Table 15.2 parameter, each form, map and traced, float and colour) compiled and run in both formats; a traced call with `"bias"` 0 and 5 gives the same pixel while the trace bias attribute changes it.

**Acceptance Scenarios**:

1. **Given** `shadow(map, P, "sblur", 0.01, "tblur", 0.02)`, **When** the shader binds, **Then** it runs and the unsupported (or defined) parameters raise no `Unknown parameter` refusal.
2. **Given** the four-point form for a map, **When** it runs, **Then** it returns the Table 15.2 region filter over the four points; **given** it for a traced call, **Then** its ray runs from the centroid of the four points with the four points' extent as the footprint, and returns an occlusion in [0, 1].
3. **Given** `shadow("raytrace", P, "bias", 100)`, **When** it runs, **Then** the result equals the result with no `"bias"`; **given** a map name, **Then** `"bias"` biases the depth comparison as Table 15.2 defines.
4. **Given** the colour and the float form of a traced call, **When** an occluder is semi-transparent, **Then** the float form is the mean of the colour form's channels and both count the semi-transparency.
5. **Given** a traced call with `"samplebase"`, `"samplecone"`, `"samples"`, `"maxdist"`, `"label"` (and, as `transmission()` takes them, `"minsamples"`, `"subset"`, `"hitmode"`, `"hitsides"`), **When** it runs, **Then** each is honoured as `transmission()` honours it, or is documented as accepted-and-ignored with the reason.

---

### User Story 4 - Deprecated spellings and misplaced calls say so, once (Priority: P2)

A shader author who writes `shadow("shadow", P)` or `"sampleBase"` still gets the old behaviour, plus one warning naming the replacement (`"raytrace"`, `"samplebase"`). One who calls a traced `shadow()` from a surface outside `illuminance` is told at compile time that the call can only answer 0.

**Why this priority**: it is decision 5 and #271's shadow half; it adds diagnostics and no image change.

**Independent Test**: a shader per deprecated spelling (render: the image equals the new spelling's, stderr shows one warning per shader), and an `oshader` run over a surface that calls a traced `shadow()` outside `illuminance`.

**Acceptance Scenarios**:

1. **Given** `shadow("shadow", ...)`, **When** the shader runs, **Then** it traces exactly as `"raytrace"` does and warns once per shader, naming `"raytrace"`.
2. **Given** `"sampleBase"` on a call that accepts it today (`shadow()`, `transmission()`, `trace()` and the traced form of `environment()`, which share one parameter binder; `occlusion()`, `indirectdiffuse()` and `gather()` spell `samplebase` only and are unchanged, research F5), **When** it runs, **Then** it behaves as `"samplebase"` and warns once per shader.
3. **Given** a non-light shader that calls a traced `shadow()` (`"raytrace"` or `"shadow"`) outside `illuminance`, **When** `oshader` compiles it, **Then** it prints one warning with the file and line and the compile succeeds; **given** the same call inside `illuminance`, or in a light, **Then** no warning.
4. **Given** every shipped shader and every test shader, **When** compiled, **Then** no new warning appears, except for the two #236 shaders that make the misplaced call on purpose (`shadow_nolight_surface`, `shadow_afterloop_surface`, named exceptions, research R9; each prints one warning per call site, so two each), and no compiled byte moves because of the warning.
5. **Given** a map name that is not a string literal, **When** the compiler cannot tell the form, **Then** it warns nothing (the run-time answer-0 warning stands).

---

### User Story 5 - A shader that calls `shadow()` does not slow a still frame (Priority: P2)

A user renders a still scene with the shutter open and motion sampling on, whose light or surface calls `shadow()`, `environment()`, `transmission()` or `visibility()`. Nothing in it moves, so the frame is shaded once, as it would be with the shutter closed; it is no longer shaded at 17 time strata.

**Why this priority**: it is decision 6; it is a cost defect first (up to 17 times the shading cost), and image-affecting second (below).

**Independent Test**: the cell-shading statistics and the grid-shade observer on a still scene with an open shutter, once with a plain surface and once with a `shadow()`-calling light: the same number of grids shaded.

**Acceptance Scenarios**:

1. **Given** an open shutter, motion sampling on, nothing moving, and a bound shader that calls any of the four builtins, **When** the frame is decided, **Then** it is static for shading and one stratum is shaded.
2. **Given** a shader that reads `time`, `dtime` or `dPdtime` explicitly, **When** the frame is decided, **Then** it is non-static, as today.
3. **Given** a frame in which anything moves (an object, a transform, the camera), **When** a shader calls `shadow()`, **Then** the frame is non-static, as today, and its image is unchanged.
4. **Given** a traced ray in a still frame, **When** it is shot, **Then** it sees the same scene at any time (a still frame has no time-dependent geometry).
5. **Given** a stochastic shader in a still, open-shutter frame, **When** the frame was shaded through strata before and is shaded once now, **Then** the change of image is the single-stratum result and each reference that moves is named in the validation record (success criterion SC-006).

---

### User Story 6 - A shadow map name reaches a shadow map, and `MakeShadow` reads what the renderer writes (Priority: P2)

A user renders a depth image with a `"shadow"` or `"zfile"` display, makes a shadow map from it with `MakeShadow` (a tiled TIFF, a name of any suffix), and the light's `shadow()` finds it. A file name used both by `texture()` and by `shadow()`/`environment()` never gives back the wrong kind of object.

**Why this priority**: it completes the map form's contract (RISpec 7.1.3, Table 15.2) that the traced work shares a call with; each defect is independent of the traced form.

**Independent Test**: `MakeShadow` on the repro scenes of #256 and #265 (no error, a valid map, any suffix); one RIB that uses one file name for `texture()` and `shadow()`.

**Acceptance Scenarios**:

1. **Given** the depth file a `"shadow"` display writes, **When** `MakeShadow` reads it, **Then** it prints no scanline-read error and the map it writes is equal to the one it wrote before.
2. **Given** a depth file named `spot-depth.z` (any suffix) that holds a valid TIFF, **When** `MakeShadow` and `otexmake` read it, **Then** they recognise it by content and write the map.
3. **Given** a name that holds no recognisable image, **When** read, **Then** the existing "Unsupported or unrecognized source image format" refusal stands, once.
4. **Given** one file name used by `texture()` and by `shadow()`, **When** both run in one frame, **Then** each gets an object of its own kind, or a clear error, never a wrong-class object, in either order and in both formats.
5. **Given** `textureinfo` type `"shadow"` on a map, **Then** it answers as it does today.

---

### User Story 7 - The tests that stand for traced shadows test them (Priority: P3)

A maintainer reading `ShadingParity_JitPL_envshadow_*` and the closure gate test can trust that a traced `shadow()` really traces there. A shader on a shadow hit that calls `transmission()` or a traced `shadow()` is handled without an abort or a wrong shadow flag.

**Why this priority**: it is decision 7 and #148; it adds no behaviour of its own and is independent.

**Independent Test**: the two probes with their traced calls inside `illuminance` and their controls engaged; a Debug-build scene with hit mode `"shader"` whose hit shader calls each builtin.

**Acceptance Scenarios**:

1. **Given** `jit_pl_envshadow_probe`'s `raytrace_*` cases, **When** they run, **Then** the traced call is inside `illuminance`, a light and an occluder stand where it traces, and the blue (shadow) channel engages, in `.rslo` and `.slo`.
2. **Given** `cl_gate_probe`'s `r_shadow` "not gated" check, **When** it runs, **Then** the traced `shadow()` traces, so the check can tell a gated call from a not-gated one.
3. **Given** a shadow hit whose hit mode is `"shader"` and whose shader calls `transmission()`, **When** it is rendered in a Debug build, **Then** it neither aborts nor changes the outer call's shadow flag; **given** a shader that calls a traced `shadow()` instead, **Then** the same.
4. **Given** that a verification on the starting tree shows #148 is already fixed, **When** the plan records it, **Then** the spec keeps the test and records the issue as verified fixed with the commit that fixed it.

---

### User Story 8 - The documents say what `shadow()` does (Priority: P3)

A shader author reads the site's `shadow()` reference and the raytraced-shadows page and learns: the forms, both parameter sets, the traced result, which shaders may call the traced form and where, the deprecations, and the ray end point in a light and in a surface.

**Why this priority**: the behaviour is only usable if it is written down; the old pages say the traced form is defined only in a light.

**Independent Test**: the existing documentation checks (`*_DocPaths`-style) pass, and a grep for the stale statements finds none.

**Acceptance Scenarios**:

1. **Given** `docs/site/content/manual/reference/sl-functions.md`, `attributes.md` and `raytraced-shadows-and-reflections.md`, **When** read, **Then** each states the forms, the parameter sets, the `"bias"` rule, the result, and the deprecations; none says the traced form is defined only in a light.
2. **Given** the interior-and-exterior page (or, while it is unmerged, the Volume Shading row of `references/renderman-rispec.md` and the Interior & Exterior section of `solid-csg-operations.md`), **When** read, **Then** it names the shaders that may spawn a traced `shadow()` under decision 1 and says where a traced `shadow()` segment ends, for a light and for a surface.
3. **Given** `CLAUDE.md` gotchas 25, 36, 48 and 50, `DEVNOTES.md` and spec 059's text, **When** the spec is implemented, **Then** each is rebased to the new rules.

---

### Edge Cases

- **Occluder on the shaded point's own surface.** A call with `P` on the shaded surface and `Ps + L` pointing away from the receiver's front: the trace bias applies (decision 2); self-intersection is handled as for `transmission()`.
- **Point argument is not the shaded point.** Today the end point is `argument - L`, which equals the light's position only when the argument is the shaded point. The rule (maintainer, 2026-12-02, rayintro) is: the ray runs from the argument point `P` to the light's position, `Ps - L` in a light and `Ps + L` in a surface, one rule for both. The acceptance test uses an argument offset along `N`; the plan inventories the lights that pass a point other than `Ps` (their images change, approved one by one).
- **Volume side of a surface-side traced ray.** The ray's direction flips from `Ps - L` to `Ps + L`, so the volume rule of spec 056 (`Exterior` when `dot(dir, N) > 0`, else `Interior`, gotcha 36) picks the opposite shader for the same geometry; the rule for this case is stated and tested: the side is read for the corrected direction, and a light's `shadow()` keeps `lightSideN`.
- **Ray derivatives and footprint.** The ray differentials are built from the corrected end point in both backends, so a surface-side ray's footprint equals the light-side ray's for the same geometry.
- **Light bound by `AreaLightSource` (spec 057).** The surface sees one pass per sampled emitter point; its traced end point is that sampled point, and the call is weighted as the light's own `Cl` is.
- **Photon pass.** Photon emission runs the light itself and never calls a surface's `shadow()`; the photon hook's light state is not a surface's `illuminance` state. A traced call there answers per the light-state rule and adds no new photon behaviour.
- **Light with `__nondiffuse`/`__nonspecular`, `category` loops, cone forms of `illuminance`.** The surface's traced call follows whichever light's pass the loop is on; a light the loop skips adds no ray.
- **A solar light with `angle` PI, or `axis` of zero length.** The cone test and the end point are defined for both (an axis of zero length is a no-argument-like light and gets the defined end point); a receiver whose `Ns` is exactly zero (a volume step, spec 059) gets the light's `axis` as the direction.
- **Colour form on a traced call.** `1 - transmission` per channel; an occluder with `"string transmission" ["transparent"]` leaves the ray unshadowed.
- **Deprecated name and its replacement in one shader.** One warning per deprecated spelling per shader, not per call or per vertex.
- **Hider coverage.** Raytrace with `camerahits` `cells` (default) and `hits`, reyes, and zbuffer; for lights run per shaded vertex, hidden and back-facing cell vertices also trace (see #279 under Assumptions). Photon and show are not parity subjects.
- **`.slo` compiled before this spec.** A `.slo` that calls an entry point whose signature changed must be recompiled; the plan records which entries change.
- **A frame that becomes static** and a stochastic surface in it: the single-stratum image replaces the strata image (SC-006).
- **A map file that is a PNG, EXR or RGBE under a TIFF name, or the reverse.** Recognition by content picks the real format; a mismatch is an ordinary read error.

## Requirements *(mandatory)*

### Functional Requirements

**The traced form's end point (decision 1, #276, rayintro).**

- **FR-001**: A traced `shadow()` (`"raytrace"`) called inside a light's `illuminate` or `solar` block MUST trace from the shaded point to the light's position, `Ps - L`, as today.
- **FR-002**: A traced `shadow()` called by any other shader type (surface, volume) inside `illuminance` MUST trace from the shaded point to the light's position, in both backends, for every light of the loop, on every camera hider. The light's position is the end point whatever the length or normalisation of the `L` the surface reads.
- **FR-003**: A traced `shadow()` called outside any light state (a non-light shader outside `illuminance`, after the loop, with no lights) MUST answer 0 for both forms, build no ray, read no `L` and warn once, as #236 requires.
- **FR-004**: A solar light MUST give a surface an end point beyond the world bound. How (a longer `L` the surface sees, or a per-light solar record on the light's saved state, spec 059/#272) is the plan's choice; the choice MUST NOT change the `L` any surface reads for a non-shadow purpose beyond what the plan documents, and MUST NOT change `lightsource()`, `__nondiffuse` or `__nonspecular`.
- **FR-005**: The ray derivatives, the footprint and the volume side of a traced `shadow()` MUST be taken from the corrected end point, in both backends. A surface-side ray and a light-side ray for the same geometry MUST have the same footprint.
- **FR-006**: A traced `shadow()` MUST run from its argument point `P` to the light's position (`Ps - L` in a light, `Ps + L` in a surface), one rule for lights and surfaces, also when `P` is not the shaded point. It MUST be tested with an argument offset along `N`, and the plan MUST inventory every shipped, test and sweep light that passes a point other than `Ps`, naming its image change; each moved reference is re-captured only after one-by-one approval (FR-011, FR-025).
- **FR-007**: A bound area light (spec 057) MUST give a surface's traced `shadow()` the sampled emitter point as its end point on each of the light's passes.

**The solar light (decision 3, #274, RISpec 13.3).**

- **FR-008**: The length of `L` set by `solar(axis, angle)` and by a no-argument `solar()` MUST be defined so that a shadow ray from the light's block always reaches past the world bound, for any scene size and any `axis` length, in both backends (candidate: `normalize(axis)` times the world bound's diagonal; the plan fixes it).
- **FR-009**: `solar(axis, angle)` MUST light a point only from directions inside the cone of half-angle `angle` around `axis`; `angle` 0 is the single direction `axis`; both backends MUST agree.
- **FR-010**: The change of `L`'s length MUST be inventoried: every shipped light, test light and sweep scene whose `solar` block reads `length(L)`, and every shipped light that uses `solar(axis, angle)` with a non-zero angle, MUST be named in the validation record before the change, with its image effect after it (#274 asks for this inventory).
- **FR-011**: A scene whose image changes because of FR-008 to FR-010 MUST have its reference re-captured one scene at a time with the maintainer's approval; no threshold is widened and no test disabled.

**The traced form's parameters and result (decisions 2 and 4, Table 15.2, rayintro).**

- **FR-012**: Both forms of `shadow()` MUST accept every parameter of RISpec Table 15.2 (`"blur"`, `"sblur"`, `"tblur"`, `"width"`, `"swidth"`, `"twidth"`, `"samples"`, `"bias"`, `"filter"`) and an unsupported one MUST be ignored without a refusal (RISpec 3.2, 3.3).
- **FR-013**: A traced call MUST accept `transmission()`'s parameter set (`"samples"`, `"minsamples"`, `"samplecone"`, `"samplebase"`, `"label"`, `"subset"`, `"hitmode"`, `"hitsides"`) and Pixie's `"maxdist"`, `"fill"`, `"samplecone"` and `"label"`; each MUST be honoured as `transmission()` honours it, or documented as accepted and ignored, with the reason.
- **FR-014**: On a traced call `"bias"` MUST have no effect and `Attribute "trace" "bias"` MUST apply (rayintro). On a map call `"bias"` MUST act as Table 15.2 defines.
- **FR-015**: On a traced call Table 15.2's parameters MUST map as the shipped lights map them (`"blur"` to `"samplecone"`, `"width"` to `"samplebase"`); `"sblur"`, `"tblur"`, `"swidth"`, `"twidth"` and `"filter"` MUST each be defined or ignored, and the documentation MUST say which.
- **FR-016**: The traced result MUST be occlusion: `1 - transmission` per channel for the colour form and the mean of the channels for the float form, so a semi-transparent occluder counts; this MUST be documented.
- **FR-017**: The four-point form `shadow(name, P1, P2, P3, P4)` MUST be accepted for a map (the Table 15.2 region filter over the four points) and for a traced call (a ray from the centroid of the four points, the four points' extent as the footprint), float and colour, in both backends and in the compiler.
- **FR-018**: The colour forms, `"fill"`, `"maxdist"`, `"samplecone"` and `"label"` MUST keep their present meaning.

**Deprecations and diagnostics (decision 5, #271).**

- **FR-019**: The map name `"shadow"` MUST keep tracing and MUST warn once per shader, naming `"raytrace"`. `"sampleBase"` MUST keep working and MUST warn once per shader, naming `"samplebase"`, wherever the old spelling is accepted today (the calls that share the traced-parameter binder, research F5).
- **FR-020**: `oshader` MUST warn, once per call site with file and line, for a traced `shadow()` (both names) in a non-light shader outside `illuminance`; it MUST NOT warn inside `illuminance` or in a light; it MUST stay a warning (no shader stops compiling); and no compiled byte MUST change (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability` unaffected by the warning).
- **FR-021**: The compiler's check MUST follow calls, as the issue requires: a call inside a function that is only called from inside `illuminance` MUST NOT warn.
- **FR-022**: The `L`, `Cl` and `Ol` half of #271 NOT be part of this spec (maintainer, 2026-12-02): the diagnostic for a use of `L`, `Cl` or `Ol` outside a block stays out, #271 stays open after this spec merges, this spec names #271 for its traced-`shadow()` warning only and does not close it, and the maintainer does not write `Closes #271` for it.

**The frame-static decision (decision 6).**

- **FR-023**: A call to `shadow()`, `environment()`, `transmission()` or `visibility()` MUST NOT by itself make a frame non-static for shading; an explicit read of `time`, `dtime` or `dPdtime`, and any motion in the frame, MUST still do so.
- **FR-024**: The decision MUST remain one value decided once by the renderer core before the render threads start (gotcha 50); the fix MUST NOT add an include or link edge between domains (constitution Principle VIII) and MUST work from facts the core already gathers.
- **FR-025**: Each image reference that moves because a frame becomes static MUST be named in the validation record with the stratum change as its cause.

**The map form (RISpec 7.1.3, Table 15.2; #104, #256, #265).**

- **FR-026**: A file name MUST resolve to an object of the kind the call asks for: one name used by `texture()` and by `shadow()`/`environment()` MUST NOT return an object of the wrong class, in either order; a kind mismatch that cannot be satisfied MUST be a clear error. The fix MUST stay inside Texturing's and the core's existing edges (Principle VIII).
- **FR-027**: `MakeShadow` MUST read the tiled TIFF that the `"shadow"` and `"zfile"` displays write without an error message, and the map it writes MUST be unchanged.
- **FR-028**: `MakeShadow` and `otexmake` MUST recognise a TIFF depth image by its content whatever its name; a file that is no recognisable image MUST keep the present refusal.

**Nesting and the probes (decision 7, #148).**

- **FR-029**: A shader run on a shadow hit with hit mode `"shader"` that calls `transmission()`, and one that calls a traced `shadow()`, MUST run without an abort in a Debug build, and the outer call's remaining hits MUST be shaded as shadow hits; each builtin has a test.
- **FR-030**: `jit_pl_envshadow_probe`'s `raytrace_*` cases and `cl_gate_probe`'s `r_shadow` check MUST call the traced form where it traces, and their controls MUST engage the shadow channel. Because `jit_pl_envshadow_probe` is read by the 137-shader checks (a test shader since #290), its `.rslo`/`.slo` bytes move: its references (`tests/shaders/references/jit_pl_envshadow_probe.rslo`, and the macOS and Linux `shaders.sha256` lines) MUST be re-captured on each platform, one at a time, and recorded.

**The documents.**

- **FR-031**: The site's documentation of `shadow()` MUST be rewritten to the rules above, by page and topic: the `shadow()` prototype and parameter sets (`reference/sl-functions.md`, `reference/attributes.md`); the traced form, its end point, result and the `"bias"` rule (`reference/raytraced-shadows-and-reflections.md`, `reference/raytracing-in-sl.md`, `tutorials/raytraced-shadows.md`, `tutorials/soft-raytraced-shadows.md`); the deprecations; the named shadow modes (`"shadow"`, `"reflection"`), documented for the first time; and which shaders may spawn a traced `shadow()` and where its segment ends (the interior-and-exterior page, line 30 and line 40 of the docs branch's text, or its stale equivalents in `references/renderman-rispec.md` and `solid-csg-operations.md` while that page is unmerged). Where a page lives at plan time depends on whether `docs/hugo-viewport` has merged; if not, the plan coordinates the wording with the docs session and edits no other branch, and no task depends on that merge. `CLAUDE.md`'s gotchas 25, 36, 48 and 50, `DEVNOTES.md` and spec 059's text MUST be rebased to the rules above; none says the traced form is defined only in a light.

**Parity, determinism and constraints.**

- **FR-032**: Every behaviour above MUST be identical in `.rslo` and `.slo`, and identical at any thread count; a render with none of the changed constructs MUST be byte-identical to the starting tree, except through FR-023.
- **FR-033**: The change MUST add no include or link edge forbidden by constitution Principle VIII's allowed-dependency table, MUST add nothing to `tests/architecture/allowlist.txt`, and MUST NOT widen a threshold or disable a test.
- **FR-034**: If an `op_*` entry point, the `.rslo` or `.slo` format, or `kRendererServicesVersion` changes, the change MUST follow the semver policy (MINOR for an addition; a breaking MINOR in 2.x says so in its history entry) and be recorded.

### Key Entities

- **Traced shadow ray**: a ray from the shaded point to the light's position, with a footprint, a time, a trace bias and `transmission()`'s sampling controls; its result is the occlusion.
- **Light state**: what makes `L` meaningful (spec 059's per-light saved state, `CShadedLight`, and `shadowLightState()` of #236): inside a light's `illuminate`/`solar`, or inside a surface's or volume's `illuminance`.
- **Light's position**: the end point of the traced ray; `Ps - L` in a light, `Ps + L` in a surface; for a solar light, a point beyond the world bound; for a bound area light, the sampled emitter point.
- **Shadow map**: a baked depth map (`textureinfo` type `"shadow"`) made by `MakeShadow` from a depth image of any name; a file-name resource of the shadow kind.
- **Frame shading time**: the once-per-frame static/non-static decision of spec 054.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The surface-side probe set (a point light and a solar light; an occluder toward and away; 0.5, 1.5 and 10 units; `.rslo` and `.slo`; raytrace with `camerahits` `cells` (default) and `hits`, reyes and zbuffer) returns the hand-computed pixel in every case: 1 toward the light, 0 away from it, with no case left at today's answer. The probes of `fix-276-surface-shadow-direction` are the input; their `surface_*` expectations (always 0) are re-derived, the `solarlen_*` and `trans_*` cases carry over.
- **SC-002**: A solar light's own traced shadow is correct in a scene 0.35 across, in a scene 1.5 across with a 0.1-long axis, and in the repro scene, in both formats, on every camera hider; `solar(D, 0)` and `solar(D, PI)` differ on a receiver perpendicular to `D` by the amount the cone predicts.
- **SC-003**: Zero compile or bind refusals across the parameter matrix (nine Table 15.2 parameters, `transmission()`'s eight, the four-point form, map and traced, float and colour); each parameter has a stated effect or a stated "ignored".
- **SC-004**: Each deprecated spelling produces exactly one warning per shader and an image equal to its replacement's; `oshader` over all 137 shipped and probe shaders and every other test shader produces no new warning (the two named exceptions of research R9 print one per call site, two each), and every compiled byte of the 59 shipped shaders and the 78 probes outside the one probe of FR-030 equals the starting tree's; test shaders elsewhere that name `time`, `dtime` or `dPdtime` move to `.slo` 2.2.0 by gaining the `openrender.shader.timeglobals` node (research R5) and are listed in the validation record.
- **SC-005**: On a still, open-shutter scene whose light calls `shadow()`, the number of grids shaded equals that of the same scene with a plain surface (1 stratum, not 17); an explicit `time` read and a moving object still give 17.
- **SC-006**: Each reference that moves because of FR-008 to FR-011 or FR-023 is listed with its cause and approved one by one before it is re-captured; no unlisted image changes; every image of a scene that uses none of the changed constructs is byte-identical to the starting tree. The determinism sweep (the full 915-entry set plus new entries) and `-L volume` pass.
- **SC-007**: `MakeShadow` on the #256 and #265 reproductions prints no error and writes the map; one file name used by `texture()` and `shadow()` in both orders, in both formats, never crashes or returns a wrong-class lookup.
- **SC-008**: The two probes of decision 7 fail when the traced `shadow()` is made to answer 0 again (a mutation run), proving they test something; the nested-call test for `transmission()` and for traced `shadow()` passes in a Debug build.
- **SC-009**: `ctest -L architecture` and the `-LE 'determinism-sweep|gi_determinism_long'` everyday run pass on macOS and on Linux (Ubuntu 24.04, GCC 13, `-Werror`), with the starting tree's known failures unchanged by name.
- **SC-010**: A shader author finds in the site documents, without reading source, the form, the parameters, the end point, the result and the deprecations of `shadow()`; the stale statements named in FR-031 are gone.

## Assumptions

- **Standards precedence.** RISpec 3.2 wins where it defines something (the map form, Table 15.2, section 13.3 for the cone, section 7.1.3 for `MakeShadow`). The traced form's contract, the end point and the ignored `"bias"` come from rayintro; the colour form's TSM meaning, `"fill"`, `"maxdist"`, `"label"` from Pixie; the 3.3 edition supplies the colour signatures and `"bias"`'s uniform type. rayintro says nothing about where the light's position comes from outside a light; decision 1 supplies it.
- **Folded issues map:** #276 to FR-001 to FR-007; #274 to FR-008 to FR-011; #271 to FR-020 to FR-022 (the shadow half only; the `L`/`Cl`/`Ol` half is out of scope under FR-022, and #271 stays open); #148 to FR-029; #104 to FR-026; #256 and #265 to FR-027 and FR-028; decisions 1 to 7 to FR-001/002/003, FR-014, FR-008, FR-017, FR-019, FR-023 and FR-030.
- **#279 (cell vertices no camera ray sees trace inward) stays a separate issue owned by spec 054's follow-up.** It overlaps this spec: a light runs once per shaded vertex, so a light's traced `shadow()` also traces from hidden and back-facing cell vertices, and decision 1 lets a surface do the same per vertex. From code reading (not measured), a shadow ray does not recurse unless hit mode is `"shader"`, so the cost is one more ray set per hidden vertex per light, not #279's growth to the ray-depth limit. This spec does not fix it; workarounds are `camerahits` `hits` and `Attribute "visibility" "int transmission" [0]` on non-casters. The measurement of the shadow-ray share is part of the validation.
- **Spec 059 is merged** and this spec reads its per-light saved state (`CShadedLight`, `savedOl`, `L` layout `savedState[0]` is `-L`) and `shadowLightState()`; gotcha 48 is rebased on 059's text, and spec 060 does not alter the parameter layout of `lightsource()`.
- **Spec 056's volume segments** apply to every traced shadow ray; the longer solar `L` and the flipped surface ray change which volume shader and which segment lengths apply, hence the determinism sweep and `-L volume` (decision 3).
- **Spec 054's cells:** raytrace camera hits are cell-shaded by default (`camerahits` `cells`), so a surface's traced shadow is traced per cell vertex, not per hit; the 40 `Shadow276_*` probes (which do not include `hits` variants) ran before 054 and are re-run on the current master with the default `cells`, and each raytrace case also runs pinned with `Option "shadingrate" "string camerahits" ["hits"]`; the acceptance tests cover both. The `surface_*` and `solarcone` pixel cases also run on zbuffer, which shades at time 0 (spec 054, RQ5).
- **Spec 058 (camera ray type) overlaps** through the ray type that `classifyShading()` gives a shadow or transmission hit; a traced `shadow()` from a surface adds a shadow-type ray whose hit mode and type are 058's to define, and this spec relies only on today's rule (gotcha 35: a shadow hit reads `transmissionhitmode` at every dimension). Whichever spec merges second rebases the other's situation table.
- **Spec 034 (pattern and Bxdf networks) overlaps** only if a pattern node or Bxdf may call `shadow()`; this spec makes no assumption about it, and FR-001 to FR-003 read the executing shader's type, which 034 may extend.
- **Reasonable defaults taken:** the four-point traced ray is the maintainer's example (the centroid as origin, the four points' extent as the footprint); the deprecations last one release (the project's convention for aliases); #256 and #265 recognise TIFF by content (what the depth displays write), not every format; a re-captured reference needs the maintainer's one-by-one approval (project practice); the surface's traced call is valid in a volume shader's `illuminance` (spec 059's extension beyond RISpec 3.2) and is marked as an extension in the documents.
- **Verification before claims:** #148's "already fixed" and #279's "one set of shadow rays per hidden vertex" are from code reading, to be measured in the plan; the spec states the requirement independent of the outcome.
- **Out of scope** (rayintro and the 3.3 section 15, for later specs): ray labels and `rayinfo()`, trace subsets and `"hitsides"` on `trace()`/`gather()`, `"othreshold"`, `gather()`'s 3.3 outputs and `"distribution"`, the ray-depth attributes, `samplemotion`, pseudo area lights through `transmission()`, the multiresolution geometry cache, and `occlusion()`/`indirectdiffuse()`'s 3.3 parameters.
- **No task depends on the merge.** Issues close through `Closes #NN` lines the maintainer writes in the merge commit; this spec names the issues it covers and does not close them. Registry entries (if any move) go to Resolved with this spec's number and the date.
