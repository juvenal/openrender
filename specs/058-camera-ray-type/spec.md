# Feature Specification: The Camera Ray Type at the Source

**Feature Branch**: `058-camera-ray-type`

**Created**: 2026-12-01

**Status**: Planned (specify, clarify, plan and tasks done; analyze next)

**Input**: GitHub issue #267, "Spec 058: the camera ray type at the source (ShaderGlobals::rayType is Camera in every camera hider)". Its dependencies, spec 035 (#41) and spec 054 (#94), are merged on the starting tree. The spec was written on master `80f69ded`; the worktree is now based on master `12e96f07` (merged as `20f1edd5`), which includes #284 and #288 (`Option "trace" "maxdepth"` limits the single-ray probes: `CHider::traceRay`'s gate, `4fac0c86`). It blocks spec 042 (#81).

## Measured starting point

Read from the source of master `80f69ded`; nothing was built or run for this stage. Master has since moved to `2a2f9d15` (GitHub #119 and #290 merged); neither changes a row of the situation table. An implicit-surface ray hit is shaded 2-D with a local tangent frame since #119, but it still has no cell and still falls back to per-hit shading, so it is a row 3 hit as before. The 78 test-only shaders moved out of `shaders/` (#290); this spec names test shaders, not their directory.

- **The label depends on the hider and on the batch's shape, not on where the batch came from.** `classifyShading()` (`src/libshader/shading/situation.cpp`) decides the ray type of a shading batch from five things the producer hands it: the batch's dimension, the displacement-pass flag, the shadow flag, the ray depth, and whether the frame's hider rasterises. A camera hit gets one of three labels:
  - row 1, a `SHADING_2D_GRID` batch (a REYES or z-buffer grid, and since spec 054 a raytrace camera hit shaded on its cell): `RayType::None`;
  - row 2, a 0-D batch at depth 0 in a rasterising frame (REYES and z-buffer points and curves): `RayType::None`;
  - row 3, a ray hit at depth 0 in any other case (the raytrace hider's per-hit shading, and its points, DSO objects and implicit surfaces): `RayType::Camera`.
- **`None` therefore means two different things.** It labels a surface the camera sees (rows 1 and 2) and it labels batches that have no ray at all: the two displacement passes (rows 8 and 9), the imager (row 12) and a bare execution (row 14). The last two never go through `classifyShading()`; they carry the default.
- **Spec 054 made the problem frame-wide.** The default `Option "shadingrate" "string camerahits"` is `cells`, so a raytrace camera hit is shaded as a grid batch and is labelled `None`, while the same hider's per-hit fallbacks (an implicit surface, a DSO object, a hit outside the grids the frustum keeps) and every `camerahits "hits"` render are labelled `Camera`. Inside one frame of one hider, the camera's hits carry both labels, chosen by a shading-rate setting and by the primitive kind.
- **Two consumers carry the workaround today.** `CShadingContext::shade()` tests `rayType == None || rayType == Camera` twice (the test observer's `SHADEBRANCH_CAMERA_PRIMITIVE` branch, and the camera-hit-mode opacity overwrite). Spec 035's closure consumer contract carries an interim rule: "a camera hit is `Camera`, or `None` on a grid batch", pinned by `ClosureMode_Both_*` and `ClosureDet_HiderParity`; the maintainer approved it as a stop-gap on 2026-11-25 on the condition that the source is fixed soon.
- **Nothing renders from the label.** The only readers of `rayType` in the render path are the two `shade()` tests, which treat `None` and `Camera` alike, and the closure consumer's batch record, which copies it. The closure gate, the interim rules IR-017, IR-018 and IR-026, and the lighting gate do not read it.
- **A shader cannot read it either.** `rayinfo()` answers `label`, `depth`, `origin`, `direction` and `length`; it has no `type` query, and this spec does not add one.

## What RISpec 3.2 says, and where this spec goes past it

RISpec 3.2 defines no ray type, no `rayinfo()` and no hit mode. The text (read from the PDF, searched for `rayinfo`, `ray type` and `hitmode`: no occurrence) says three things that bear on the label:

- **Section 9, "Overview of the shading process" (p. 109 to 110): shading is conceptually ray tracing from the eye.** "Rays are cast from the eye through a point on the image plane. Each ray intersects a surface which causes new rays to be spawned." And, in the same text, the Shading Language "is designed to work with any rendering algorithm, including scanline and z-buffer renderers". A surface the camera sees is the first ray's hit whatever algorithm found it. That is the rule this spec adopts: the label says what the shading is for, not which hider computed it.
- **Section 4.2.6, "Volume shading" (p. 46): "camera rays".** An atmosphere shader "is used to modify rays traveling towards the eye (i.e., camera rays). Even renderers that do not support the optional Ray Tracing capability can still apply atmosphere shaders to any objects directly visible to the camera." The standard calls the eye's visibility pass "camera rays" in a renderer with no ray tracing at all, so a REYES grid is a camera-ray situation by RISpec's own words.
- **Section 4.2.6 again: interior and exterior shaders "are applied to rays spawned by trace() calls in a surface shader".** Spawned rays are secondary to the eye's, which is the existing `Secondary` rule and is unchanged.

Beyond RISpec 3.2: PRMan's `rayinfo("type", ...)` (the PRMan 13.5 edition of RISpec section 15, "Information Functions") returns "the type of the ray that caused this shader to be invoked", with the listed values camera, light, specular, diffuse, transmission and march; it says "Depth is 0 for camera rays (i.e. standard REYES invocation)". That matches the rule above (a REYES invocation is a camera ray at depth 0) and PRMan does not make the answer depend on the hider. The query is an extension of RISpec 3.2 and is not added here (see Out of scope). Everything this spec defines about the label is therefore **beyond RISpec 3.2**, which defines nothing to contradict it; the camera-ray reading rests on sections 9 and 4.2.6 and on PRMan's documented behaviour.

## Clarifications

### Session 2026-12-02

- Q: Is the services-version step PATCH or MINOR? -> A: MINOR. `kRendererServicesVersion` steps from 2.7.0 to 2.8.0 (one MINOR from the version the spec starts from). *Updated 2026-12-03: spec 060 does not step the version (its plan), so 058 takes 2.8.0 whatever the merge order; the conditional this answer first carried is withdrawn.* The history entry records it as **breaking within 2.x**: the documented behaviour changes (a camera batch is labelled `Camera` instead of `None`), so it is not a PATCH. MAJOR stays 2 until spec 055.

- Q: Is the producer's stated origin carried internally or exposed? -> A: Internal only. The origin is a new field of `ShadingSituation` (an input of `classifyShading()`); `ShaderGlobals` is unchanged. Its vocabulary is camera visibility, traced ray, displacement and none, and none is the default. The producer states it where it already states the displace flag (`shadeSurface()`'s arguments). If a consumer later needs the origin itself, that is a separate MINOR addition.
- Q: Are spec 029's and spec 035's contracts edited in place or superseded by a note? -> A: Edited in place: 029's `contracts/point-source-and-globals.md` and 035's `contracts/consumer-and-backend.md`, each change marked with a dated "amended by spec 058" line. Spec 026 stays untouched.
- Q: Are the test edits that FR-013 foresees approved? -> A: Yes, the five test-expectation edits (`case_situations.cpp`, `case_producer_situations.cpp`, `case_globals_double.cpp`, `test_mode_step.cpp`, `test_mode_det.cpp`), each `None` to `Camera`, with no threshold widened and nothing disabled. `case_point_source.cpp` is edited only if its two doubles describe camera situations; the plan checks that.
- Q: What is the granularity of the label? -> A: Per batch. Per-point and per-ray labels are an explicit non-goal.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A consumer of a shading batch asks "does the camera see this?" and gets one answer in every hider (Priority: P1)

A renderer developer writing a consumer of shading batches (the closure consumer of spec 035, the direct integrator of spec 042, the ray queries of spec 047, the OSL adapter of spec 049) reads `ShaderGlobals::rayType` to learn whether a batch was shaded because the camera sees it. Today the answer depends on the hider and on `ShadingRate`; the developer writes "`Camera` or `None` on a grid" and every later consumer copies it. After this spec, a batch shaded because the camera sees it reports `Camera` in reyes, zbuffer, raytrace with per-cell shading and raytrace with per-hit shading, at every `ShadingRate`, and the developer writes `rayType == Camera`.

**Why this priority**: It is the whole point of the spec, and spec 042 (the direct integrator, the roadmap's milestone) is blocked until it holds. A closure consumer that must special-case `None` is wrong the day `ShadingRate` flips a raytrace frame to cells.

**Independent Test**: Render a probe scene with a surface and a closure consumer (or the shade-batch observer) under each camera hider and each camera-hit setting, and list the ray types of the batches that shade the surface the camera sees. Every one is `Camera`; none is `None`. It delivers the consumer contract without any other change.

**Acceptance Scenarios**:

1. **Given** a diffuse sphere seen by the camera, **When** it is shaded under `Hider "reyes"`, `"zbuffer"`, `"raytrace"` with `camerahits` `cells`, and `"raytrace"` with `camerahits` `hits`, **Then** every batch shaded for the camera's view of it reports `RayType::Camera`.
2. **Given** a raytrace frame at `ShadingRate` 0.25, 1 and 4, **When** a camera hit is shaded (by its cell, or per hit where the primitive has no cell), **Then** it reports `Camera` at each rate and each path; the label does not change with the rate or with the path.
3. **Given** a REYES frame with points and curves, **When** they are shaded at depth 0, **Then** they report `Camera`, as a raytrace frame's points already do.
4. **Given** a closure consumer installed under `closuremode "both"` or `"closures"`, **When** the frame is rendered under reyes, zbuffer and raytrace, **Then** the camera-visible batches it receives carry `Camera` and the batches of a surface's traced rays carry `Secondary`; no hider's camera batch carries `None`.

---

### User Story 2 - A batch with no ray stays `None`, and nothing else about the classification changes (Priority: P1)

The displacement passes (the dicing and ray-tessellation displacement, the displacement bound and grid-size estimate, the cell shader's layout capture), the imager and a bare shader execution have no ray. They keep reporting `None`. Shadow and transmission hits, secondary hits, photon emission, the hit modes (`camerahitmode`, `specularhitmode`, `transmissionhitmode`), the transport mode and the pass are classified as they are today.

**Why this priority**: The label is only useful if `None` means "no ray" and nothing else, and the change must not move any other row. It is what keeps the spec from being a rewrite of the situation table.

**Independent Test**: Run the situation table's rows 4 to 14 (as the producer-situation scenes and the classification table exercise them) before and after: every ray type, hit mode, transport and pass of those rows is unchanged; rows 8, 9, 12 and 14 report `None`.

**Acceptance Scenarios**:

1. **Given** a surface with displacement under reyes, **When** the dicing displacement pass and the displacement estimate run, **Then** they report `None` with pass `DisplaceOnly` and `DisplaceEstimate`, as today.
2. **Given** a surface that traces a reflection, **When** the reflected hit is shaded, **Then** it reports `Secondary` with `specularhitmode`, from a REYES grid or from a raytrace hit alike.
3. **Given** a surface that calls `transmission()` or a ray-traced `shadow()`, **When** the hit is shaded, **Then** it reports `Shadow` with `transmissionhitmode`.
4. **Given** the imager and a bare execution through the library facade, **When** they run, **Then** their batches (or their absence of one) carry `None`.
5. **Given** `camerahitmode "primitive"`, **When** a camera hit is shaded in any hider, **Then** the shaders run and the opacity is overwritten with the attribute's, as today, once for all hiders and both camera-hit paths.

---

### User Story 3 - No image, file or hash changes (Priority: P1)

A maintainer upgrading expects the label to be a bookkeeping fix: every image, data file, determinism hash and statistics counter is byte-for-byte what the starting tree produced, on macOS and on Linux, in every hider, under the interpreter and the JIT, at any thread count.

**Why this priority**: The spec's value is in a label; a changed pixel would mean the fix touched shading. Its acceptance is the byte-identity oracle and the determinism sweep.

**Independent Test**: Re-render the oracle scene set (every visual, parity and determinism-sweep scene) on the starting tree and on the changed tree and compare the SHA-256 of every output.

**Acceptance Scenarios**:

1. **Given** the full scene list, **When** each is rendered before and after, **Then** every image and data file hashes identically on both platforms.
2. **Given** the determinism sweep, **When** it runs, **Then** its entry count and every entry's pass state are unchanged.
3. **Given** `closuremode "color"` (the default) and no `Bxdf`, **When** a frame renders, **Then** nothing in the render path reads the changed value except the two `shade()` tests, which treat the old and the new value alike.

---

### User Story 4 - The classification no longer guesses the origin from shape and hider kind (Priority: P2)

The code that classifies a batch reads the batch's origin (a camera visibility pass, a traced ray, a displacement pass), which the producer states, instead of inferring it from the batch's dimension and from whether the hider rasterises. A producer written tomorrow (an integrator's own camera pass, a baking pass, an OSL adapter's batch) states its origin and gets the right label whatever shape it shades.

**Why this priority**: It is what makes the fix durable. A rule that is repaired by adding the fourth guess ("a grid in a raytrace frame at depth 0 is also Camera") breaks on the next producer; it does not need to ship for the label to be right today, so it is P2.

**Independent Test**: With a test double that describes a batch, give two batches the same origin and different shapes (a grid, a span, a point set) and the same origin and a different frame hider kind (rasterising or not): they classify identically. Give two batches the same shape and different origins (a camera grid and a displacement-only grid): they classify differently.

**Acceptance Scenarios**:

1. **Given** the classification of a camera-visible batch, **When** its shape is a grid, a span or a point set, **Then** the ray type is `Camera` for each.
2. **Given** the classification of a camera-visible batch, **When** the frame's hider rasterises or does not, **Then** the ray type is `Camera` for both.
3. **Given** a grid batch whose producer states a displacement pass, **When** it is classified, **Then** the ray type is `None` and the pass is the displacement pass.
4. **Given** the source after the change, **When** it is searched for a test of the form `rayType == None || rayType == Camera`, **Then** none remains in `shade()` or in any consumer.

---

### User Story 5 - The contracts and notes say what the code does (Priority: P2)

The documents that describe the interim rule and the old rows are corrected in the same change: gotcha 35 (hiders own a shading context; the situation table), gotcha 49 and the closures notes (the interim camera ray type), spec 029's `contracts/point-source-and-globals.md` (the corrected situation table, whose row 1 and row 2 say `None`), spec 035's `contracts/consumer-and-backend.md` (the interim-rule paragraph), the `ShaderGlobals` header comment ("None covers a rasterised grid or point"), and the services version history.

**Why this priority**: Documentation does not change a pixel, but a stale "expect `None` on a grid" in a contract sends the next consumer's author back to the workaround.

**Independent Test**: Search the repository documents for the interim rule and for "`None` on a grid batch": no statement of it remains outside the history entries that record the change.

**Acceptance Scenarios**:

1. **Given** the updated documents, **When** a reader looks up the ray type of a REYES grid, **Then** every document says `Camera`.
2. **Given** the services version history, **When** it is read, **Then** an entry records the change, its kind of step and that it narrows what `None` means.

---

### Edge Cases

- **A camera hit that falls back from its cell to per-hit shading** (an implicit surface, a DSO object, a hit outside the frustum's grids): `Camera` on both paths, so a frame never mixes labels for the camera's own hits.
- **Motion blur and the 17 time strata** (reyes and the raytrace cells in a frame that is not static for shading): every stratum's batch of a camera-visible grid is `Camera`; the label does not depend on the stratum, and the stratum's keys and the batch shape stay as spec 054 defines them.
- **The cell shader's layout capture and the dicing displacement probes** are displacement passes: `None`, even though they run inside a camera pass and use a grid shape.
- **Points and curves**: `Camera` in reyes and zbuffer at depth 0, and `Camera` in raytrace (as today). A point's cell-less hit that takes the per-hit fallback is `Camera`.
- **A camera ray continuing through a transparent surface** stays at ray depth 0 and `Camera`; a ray a surface shader spawns is depth 1 or more and `Secondary` or `Shadow`.
- **A shadow or transmission ray's hit in a REYES frame** stays `Shadow`; a reflection traced from a REYES grid stays `Secondary` (the corrected rule of spec 029, gotcha 35).
- **Photon emission** (a light shader run with the illumination hook on) keeps `Photon` and the `Importance` transport; no camera label applies to it.
- **A frame with the show or photon hider**: they produce no comparable camera image and are not parity subjects; their classification is unchanged.
- **A `-P:N` network server** produces its batches by the same producers and carries the same labels as the client.
- **A producer that states no origin** (a test double, an old caller) must not silently become `Camera`: the default is the no-ray origin, so an undeclared batch stays `None`, and every camera producer in the renderer states its origin explicitly.
- **Batch granularity is not part of this spec.** A cell-shaded camera hit still reaches a consumer as the cell's vertices (a grid batch, once per cell and time stratum), not as one batch per hit; only its ray type changes.

## Requirements *(mandatory)*

### Functional Requirements

**The label**

- **FR-001**: A batch shaded because the camera sees it MUST report `RayType::Camera`, in every camera hider (reyes, zbuffer, raytrace) and on every camera-hit path: a REYES or z-buffer grid, REYES and z-buffer points and curves, a raytrace camera hit shaded on its cell, a raytrace camera hit shaded per hit, and a primitive that has no cell (implicit surface, DSO object, point, curve).
- **FR-002**: The label of a camera-visible batch MUST NOT depend on `ShadingRate`, on `Option "shadingrate" "camerahits"` (`cells` or `hits`), on the batch's shape, on the frame's motion state or time stratum, on the primitive kind, on the interpreter or the JIT, on the thread count or on `-P:N`.
- **FR-003**: `RayType::None` MUST remain the label of a batch that has no ray, and only of such a batch: the displacement-only pass, the displacement bound and grid-size estimate (including the cell shader's layout capture), the imager and a bare shader execution.
- **FR-004**: Every other classification MUST be unchanged: `Shadow` and its `transmissionhitmode` (rows 5 and 6), `Secondary` and its `specularhitmode` (row 4, from a REYES grid or a raytrace hit), `Photon` (row 10), the hit mode of a camera hit (`camerahitmode`, read after the shaders), the transport mode (`Importance` exactly when the illumination hook is on) and the pass.

**The source of the label**

- **FR-005**: Each producer of a shading batch MUST state where the batch comes from (a camera visibility pass, a traced ray, a displacement pass, or none), once per batch, in a new field of `ShadingSituation` that the producer fills where it states the displace flag; the origin is internal to Shading and the producers and is not added to `ShaderGlobals`. The classification MUST read that statement. The classification MUST NOT infer camera-ness from the batch's dimension or from whether the frame's hider rasterises.
- **FR-006**: A producer that does not state an origin MUST get the no-ray origin. Every producer in the renderer (the REYES and z-buffer grid, point and curve paths, the raytrace hider's cell and per-hit paths, the secondary and shadow bundles, the displacement and estimate paths, the cell shader's capture) MUST state its origin explicitly; none relies on the default for a camera hit.
- **FR-007**: The two `shade()` tests of the form `rayType == None || rayType == Camera` (the camera-primitive branch of the test observer and the camera-hit opacity overwrite) MUST become a test of `Camera` alone, with the same effect on every hit mode and every hider.
- **FR-008**: The change MUST add no include or link edge outside Principle VIII's allowed-dependency table (the origin is part of what Hiders hand to Shading, in the direction Hiders already depend on Shading) and MUST add no `ctest -L architecture` allowlist line.

**The interface and its documentation**

- **FR-009**: `kRendererServicesVersion` MUST step once, as a MINOR step within the unstable 2.x, because the documented meaning of an existing value narrows ("`None` covers a rasterised grid or point" becomes untrue). Its history entry MUST say that the step is breaking within 2.x for a consumer that relied on `None` for a grid or point batch, and what that consumer does instead. The step is a MINOR step (2.7.0 to 2.8.0, decided 2026-12-02; MAJOR stays 2 until spec 055), and the entry says in so many words that it is breaking within 2.x. The number does not depend on the merge order: spec 060 (#286) does not step `kRendererServicesVersion` (its plan, confirmed 2026-12-03), so this spec takes 2.8.0 whether it merges before or after 060.
- **FR-010**: The `RayType` enumerators, `ShaderGlobals`' layout, the closure ABI (1.0.0), the Bxdf interface (1.0.0) and the `.rslo` and `.slo` formats MUST be unchanged: no member is added, removed or reordered, and the `None` enumerator's value stays 0. The header comments that describe `None` MUST be corrected.
- **FR-011**: Spec 035's consumer contract MUST drop the interim rule ("treat `Camera` and `None` together as a camera hit"), and the closure notes (`DEVNOTES_DETAILS/CLOSURES.md`), `CLAUDE.md` gotchas 35 and 49, spec 029's `contracts/point-source-and-globals.md` (the corrected situation table and its rows 1 and 2) and the test-double descriptions MUST say what the code does after the change. The 029 and 035 contracts are edited in place, each change marked with a dated "amended by spec 058" line. Spec 026's situation table stays as it is (a merged spec's record; spec 029 treats it the same way).
- **FR-012**: The closure consumer's batch record (`ClosureBatch::rayType`) MUST carry `Camera` for every camera-visible batch, so a consumer under `closuremode` `both` or `closures` sees one value in every hider.

**Tests and process**

- **FR-013**: The approved tests that pin the old rows MUST change only with the maintainer's approval, each listed with its old and new expectation before it is edited: `tests/shading_contract/case_situations.cpp` (the classification table), `case_producer_situations.cpp` (`sit_row1_camera_shaded`, `sit_row1_camera_primitive` and `sit_row2_points`), `case_globals_double.cpp` (the "camera grid (row 1)" batch), and `tests/closures/test_mode_step.cpp` and `test_mode_det.cpp` (the `ClosureMode_Both_*` and `ClosureDet_HiderParity` expectations). The maintainer approved these five edits on 2026-12-02 (each `None` to `Camera`). The two doubles at `case_point_source.cpp` that use `None` for a batch describe camera situations (plan, D2, approved 2026-12-03) and move to `Camera`. The added assertions and inputs of D1 (approved 2026-12-03) are made in the same files: `case_situations.cpp`'s expectation edits come with the other test edits (T015), and its input edits, which use `BatchOrigin`, come with the source change at T034; the new classify-only test `ShadingContract_OriginClassification`, which also needs `BatchOrigin`, is registered behind the `OPENRENDER_058_RED_TESTS` CMake option (default OFF) until the source change removes the guard (T026, T045), so the tree stays buildable while it is red. No threshold is widened and no test is disabled.
- **FR-014**: The spec MUST add tests for the new behaviour: every camera hider by every camera-hit setting by three shading rates reports `Camera` for the batches of a surface the camera sees (including points, curves and the per-hit fallbacks); the no-ray situations report `None`; the classification gives one answer for one origin across shapes and hider kinds; and a producer that states no origin reports `None`.
- **FR-015**: No requirement or task of this spec may depend on a merge: no merge-commit hash, no post-merge step. The issue closes through a `Closes #267` line the maintainer writes in the merge message.

### Key Entities

- **Batch origin**: where a shading batch came from: a camera visibility pass (the eye sees the surface), a traced ray (a ray a shader spawned, a shadow or transmission ray, or a probe), a displacement pass, or none (a bare execution, the imager). It is stated by the producer, per batch.
- **Ray type**: the batch's `RayType` (`None`, `Camera`, `Secondary`, `Shadow`, `Photon`): a function of the origin, the shadow state, the ray depth and the illumination hook, with the shape and the hider kind no longer among its inputs.
- **Camera-visible batch**: a batch shaded because the camera sees the surface, at ray depth 0 and not in a shadow: a grid, a span of ray hits or a point set.
- **Situation table**: the 14 rows (spec 026, corrected by spec 029) that name the ray type, hit mode, transport and pass of every shading situation. Rows 1 and 2 change; no other row does.
- **Closure batch**: what the closure consumer receives for a batch that built trees (`ClosureBatch`): its record of the batch's ray type is the label this spec makes uniform.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In the camera-hider matrix (reyes, zbuffer, raytrace with `camerahits` `cells`, raytrace with `hits`; shading rates 0.25, 1 and 4; a polygon mesh, a quadric, a patch, a subdivision surface, points, curves, an implicit surface and a DSO object), every camera-visible batch reports `Camera`: the count of camera-visible batches that report `None` is 0 in every cell of the matrix.
- **SC-002**: The count of no-ray situations that stop reporting `None` is 0: the displacement-only pass, the displacement estimate, the layout capture, the imager and a bare execution report `None` in every hider.
- **SC-003**: Every other row of the situation table (rows 3 to 7 and 10) reports the same ray type, hit mode, transport and pass as on the starting tree: 0 differences over the producer-situation scenes and the classification table.
- **SC-004**: Every image and data file of the oracle scene set hashes identically on the starting tree and the changed tree, on macOS and on Linux (0 differing outputs); the determinism sweep has the same number of entries and the same result for each.
- **SC-005**: The tests that pin the old rows are the only tests whose expected values differ after the change, each edited with the maintainer's approval; the number of widened thresholds and of disabled tests is 0.
- **SC-006**: A search of `src/` finds 0 tests of the form `rayType == None || rayType == Camera` and 0 consumers that special-case a grid batch's ray type; a search of the documents finds 0 statements of the interim rule outside the history entries that record this change.
- **SC-007**: Two batches with the same origin classify identically across the three shapes and the two hider kinds (0 differences over the cases of the shape-independence test), and two batches with different origins classify differently where the origins differ in their rows.
- **SC-008**: `ctest -L architecture` passes with the allowlist and the metrics baseline unchanged (0 lines added).

## Assumptions

- **Origin is the producers' statement, internal to Shading and the producers (maintainer ruling, 2026-12-02).** The origin is a new field of `ShadingSituation`, an input of the classification function that the producer fills; its vocabulary is camera visibility, traced ray, displacement and none (the default); it is not added to `ShaderGlobals`. If the plan finds a consumer that needs the origin itself (not only the ray type), that is a separate MINOR addition and is raised at the plan stage.
- **The services version steps MINOR, not PATCH (maintainer ruling, 2026-12-02).** The old meaning of `None` for a grid or point batch is written in `shaderGlobals.h` ("`None` covers a rasterised grid or point"), so a consumer may rely on it; the change is a change of documented behaviour within the unstable 2.x, which the policy allows as a MINOR step that says it breaks: 2.7.0 to 2.8.0.
- **"Camera visible" means ray depth 0, not in a shadow, not a displacement pass.** That is what row 3 already uses for a raytrace hit; the change gives the rasterised batches the same meaning. No camera-visible batch exists at depth 1 or more, and no batch at depth 0 outside a shadow, a displacement pass and photon emission is something other than a camera hit: a surface's spawned rays all enter ray level 1 before their hits shade.
- **Volume steps and the atmosphere are not classified batches.** The `Interior`, `Exterior` (spec 056) and `Atmosphere` runs execute their shaders without calling `classifyShading()`; their `rayType` is untouched and out of scope.
- **The 054 Phase 7 re-check no longer exists as a task.** The issue asks to retire "the 054 Phase 7 task that re-checks the closure ray type after the flip"; the merged `tasks.md` of spec 054 has no such task, and the observation is recorded in its `validation.md` (the "035 x 054 interactions" item). This spec leaves that record as it is and closes the question by FR-011 and SC-006. Spec 054's `camerahits "hits"` pins are unaffected: the label no longer depends on `camerahits`, but the pinned tests do not assert the label.
- **Spec 041 does not read the ray type.** Its issue (#80) describes the light service (direct and emission sampling, three light kinds, the classic adapter, exact or approximate visibility queries) and names no ray type. Spec 042 (#81) is the first integrator that consumes the closure batch's ray type; that is why this spec blocks it.
- **Overlap with spec 060 (`shadow()`, #286).** Spec 060 states that a traced `shadow()` called from a surface adds a shadow-type ray whose hit mode and type are this spec's to define, and relies only on today's rule (a shadow hit reads `transmissionhitmode` at every dimension). This spec does not redefine the `Shadow` row (FR-004), so the two specs touch the situation table's different rows: this one rows 1 and 2, spec 060 none of them as written. Whichever merges second rebases the other's table and its test references (its probes shade through cells and per hit, so they also meet the camera label on their receivers); the two do not edit the same code line today, but `situation.cpp` and `shadingProducer.cpp` are shared files, so whichever merges second rebases its hunks there. Only this spec steps `kRendererServicesVersion`: spec 060 does not (its plan, confirmed 2026-12-03), so 058 takes 2.8.0 whatever the merge order and neither spec renumbers a history entry; neither spec waits for the other. Keep the test-shader names layout-neutral (a shader is named, not its directory, since #290).
- **Overlap with spec 034 (pattern and Bxdf networks).** Spec 034 changes how shaders are bound (`ShaderGroupBuilder`, groups of more than one layer) and may add a network node's evaluation context. If a network node evaluates in a batch, it receives the batch's ray type; nothing in this spec constrains that, and it needs no change from 034. If 034 adds a batch kind or a producer (a pattern pass), that producer states its origin under FR-005; the origin vocabulary must then grow, which is not a conflict. No spec 034 text existed at this stage to check; the overlap is recorded, not resolved.
- **Overlap with the later specs that read the label.** Spec 042 (the direct integrator and the matrix suite), spec 047 (RSL 2.0 ray queries) and spec 049 (the OSL adapter, which adapts `ShaderGlobals`) read `rayType`. They get the uniform label this spec supplies. Their own vocabularies (PRMan's `light`, `diffuse`, `specular`, `transmission` and `march` ray types, OSL's ray flags) are theirs to map; this spec adds no enumerator.
- **The label is per batch (maintainer ruling, 2026-12-02).** A batch has one origin and one `rayType`; per-point and per-ray labels are an explicit non-goal and would change `ShaderGlobals`' layout.
- **The camera label does not change what a consumer sees of a cell-shaded hit.** Under `cells` a consumer still receives the cell's vertices once per (cell, time stratum), with the grid shape and the cell's keys; only the ray type is uniform. Whether a per-hit consumer must interpolate the cell's trees is the question spec 054's validation records and spec 042 owns.
- **Platforms.** The byte-identity oracle runs on macOS and on Linux (Ubuntu 24.04, GCC 13 `-Werror`), as the previous specs' validations do; the label is platform-independent, so a difference on one platform only would be a defect of the change.

## Out of scope

- A `rayinfo("type", ...)` query for shaders, and `rayinfo`'s other PRMan queries (`speculardepth`, `diffusedepth`, `shadowdepth`, `"hitmode"`): not in RISpec 3.2; belongs with the ray-label and `rayinfo` work spec 060 lists as later.
- New `RayType` enumerators (PRMan's `light`, `diffuse`, `transmission`, `march`), and splitting `Secondary` by lobe.
- A change to any hit mode, to `camerahitmode`'s rule (PRMan: the shaders run and `"primitive"` overwrites the opacity), to `specularhitmode`, `transmissionhitmode` or `diffusehitmode` (still parsed and never read).
- A change to batch granularity, shape or keys (spec 054's cells and strata), to the lighting gate, to the interim rules IR-017, IR-018 and IR-026 (specs 036, 041 and 042 retire them), or to `ClosureBatch`'s other fields.
- Classification of the volume steps and the atmosphere, of photon hits (no shader runs), of probe rays (no shading), and of the imager beyond keeping `None`.
- Any rendering change. Filed issues stay as they are (#279, #210 and the rest of 054's open list).
