# Implementation Plan: ShadingRate in Every Hider

**Branch**: `054-shading-rate-all-hiders` | **Date**: 2026-11-23 | **Spec**: [spec.md](spec.md) (clarified 2026-11-23)

**Input**:
- `specs/054-shading-rate-all-hiders/spec.md`, master `b9dec4e5`.
- CLAUDE.md: the Spec-kit agent rules and gotchas 13-19, 22-28, 31, 35-40 and 46.
- `DEVNOTES.md` and `DEVNOTES_DETAILS/{DOMAIN_BOUNDARIES,HIDER_PARITY,RENDER_ARCHITECTURE_REFERENCES}.md` (D20, with D1, D2, D28 and D30;
  §5.5, §8.1-§8.3).
- Constitution 1.5.0.

**Status: plan amended twice on 2026-11-23** (section "Decisions approved"):
- The plan questions Q1-Q8, Q16 and Q18-Q20 are answered.
- The RISpec 3.2 review questions RQ1-RQ5 are answered (RQ5, 2026-11-23: zbuffer keeps time 0). RQ3 was changed from the recommendation: **#196 is now part of 054**. REYES
  shades over the shutter with the raytrace cell path's time strata (section "REYES over the shutter"); zbuffer keeps time 0.
- Q9-Q12 were answered at Phase 0 (2026-11-24), Q14 and Q17 at the line-up (2026-11-28); Q15 is closed (2026-11-23: oracle case B proves the `hits`-prepended path from Phase 1). The Phase 5 to 7 decisions are under "Decisions approved" (2026-11-26 to 2026-11-28).
- RQ3 raised NQ1-NQ11; all were approved as recommended (2026-11-23).

Nothing that depends on an open question is to be
implemented before it is answered (the maintainer's rule: always ask, never guess).

## Summary

The raytracer gets REYES's cells by running REYES's own dicing (`CSurface::dice` -> `CPatch::probe` / `CPatchLayout`) through a second `IDicer`
that records the grids instead of rasterizing them (research R1). The rate, its corrections (CSG seam, depth of field, `motionfactor`) and the
split layout are therefore REYES's by construction, and no raytrace-side rate exists.

A camera hit (depth 0, primary or transparency continuation) is mapped to its cell by a Geometry-owned, pure hit-to-cell mapping (FR-063).
The cell's grid is shaded once per frame (per time stratum in a motion frame) through one grid-shading function that REYES also uses. It is
published with the #127 release/acquire pattern, and the hit's Ci, Oi and channels are interpolated bilinearly at its (u, v). The raytracer's
existing compositing then runs unchanged.

Kinds that cannot be diced (implicit surfaces, DSO objects) and hits in nodes REYES culls fall back to per-hit shading with the
`sqrt(ShadingRate)` footprint. Secondary hits are untouched.

Since the RISpec review (RQ3), REYES also shades over the shutter (#196, RISpec 3.2 §6; zbuffer keeps time 0, RQ5) with the same K = 16 time strata. A REYES
grid in a frame that is not static for shading is shaded at the 17 times `k/16`. Its visibility keeps REYES's positions at shutter open and
close, and the rasterizer blends the shaded values between the two strata around each sample's time. zbuffer, which supports no motion blur, shades at
time 0 in every frame (RQ5: RISpec §6 uses t0 where motion blur is not supported). Frames that are static for shading (FR-061) stay byte-identical on every hider.

A scene-wide Option selects the path. It defaults to off, and with it off every image is byte-identical. The default flips in the last phase,
after a reference line-up that the maintainer approves.

054 changes no Shading file and leaves `kRendererServicesVersion` at its starting value, 2.6.1 (master's value after #115; the first master sync brings it in).

## Technical Context

**Language/Version**: C++20 (`-Werror`), CMake >= 3.19; Python 3 for the scene generator, the line-up and the oracle tools (spec-local, never
called by a build or a test).

**Primary Dependencies**: none new.

**Storage**: N/A. Memory only: a per-frame cell cache. The recorded references move only in the flip phase, after approval.

**Testing**: CTest with a new label, `cellshading`, plus `visual`, `parity`, `determinism`, `determinism-sweep`, `gi_split`, `state`, `common`,
`arealight` and `architecture`. Two observers check cell identity: Shading's existing point-key observer and a new Hiders grid-shade
observer. A spec-local byte oracle proves inertness.

**Target Platform**: macOS (Apple Silicon, Clang) and Ubuntu 24.04 (GCC 13 `-Werror`). Linux is baselined in Phase 0 and validated at the motion phase (4), at phase 5 and at the flip.

**Project Type**: renderer library and CLI (`orender`).

**Performance Goals** (research R14; budget to be confirmed, Q10):
- a shading-dominated static raytrace scene at 8 x 8 and rate 1: at least 3 times faster than today;
- the same scene with motion: no slower than today;
- a sparsely hit large object: no more grids shaded than REYES draws (SC-007);
- peak memory recorded.

**Constraints**:
- Byte identity with the Option off (FR-050), and for reyes and zbuffer always (FR-061).
- No new allowlist line, and no increase of the `CRenderer::` metric (FR-060, SC-008).
- No widened threshold and no disabled test.
- Identical output at any thread count and under `-P:N` (FR-031).
- No task depends on the merge.
- Tests and builds never call git.

**Scale/Scope**:
- about 30 existing files edited and 6 new source files (section "Files and interfaces 054 changes");
- about 30 new tests (contracts/tests.md);
- about 20 new scene files;
- the line-up covers about 600 to 700 renders.

## Constitution Check

*GATE: passed before Phase 0 research; re-checked after Phase 1 design (end of this section).*

- **I. Clean code**:
  - one branch in `traceGroups`, one grid-shading function shared by two hiders;
  - one capture dicer, one mapping;
  - named constants: `kCellTimeStrata`, the reason codes.
- **II. C++20**: `std::call_once`, `std::atomic` with explicit orders, `std::mutex`, `std::unique_ptr`. Nothing platform-specific.
- **III. TDD**:
  - every test in contracts/tests.md is written, seen red and approved at its phase's test pause before the first implementation task;
  - tests that arrive green (for example REYES byte identity after a refactor) record their red evidence by a deliberate mutation.
- **IV. CLI**: the Option is reachable from RIB and from `RiOption`; `orender` is unchanged.
- **V. Dependencies**: none added.
- **VI. Platforms**: macOS and Linux. Nothing Windows-specific is removed.
- **VII. Docs**:
  - the manual page `docs/site/content/manual/reference/hiders.md`, `RIB_GUIDE.md` and `HIDER_PARITY.md` are updated;
  - CLAUDE.md is only drafted (FR-052).

**Principle VIII — Domain Separation and Modular Boundaries**:

- [x] **Domains touched are named**:
  - **Hiders**: the cell shader, the capture dicer, the grid-shading function, the `traceGroups` branch, REYES's refactor, the raytracer,
    and (RQ3) REYES's time strata (`reyes.cpp`, `stochasticQuad.h`; zbuffer is not touched, RQ5);
  - **Geometry**: the cell layout and mapping, `CSurface::hitParameters`, the frustum planes and test in `CGeometryFrame` (Q18, approved);
  - **Graphics State**: `COptions`, `FrameParams`, the standard declarations, and (RQ3) the per-frame "static for shading" value;
  - **Scene Interface**: tokens, `ribOut`;
  - **the renderer core**: `RiOptionV`, `beginFrameParams`, `initDeclarations`, the option query;
  - **Infra**: tokens, stats counters.

  Shading, Texturing and Transport are not touched.
- [x] **No new cross-domain dependency outside the table**:
  - Hiders -> Geometry, Shading and Graphics State are allowed;
  - Geometry's new file includes only Geometry and Infra headers;
  - no domain depends on the core;
  - no new hider file names a `CRenderer::` symbol (research R12, R13).
- [x] **Every altered cross-domain interface is specified**:
  - `CSurface::hitParameters` (contracts/cell-mapping.md);
  - `FrameParams::cameraHits` (data-model.md §1-2);
  - `CGeometryFrame` frustum planes and the Geometry `inFrustum` (research R12; Q18 approved);
  - `CHider`'s new protected members (contracts/cell-shading.md).
- [x] **No hider-specific special case for a primitive or an effect**:
  - the mapping is generic, with one virtual instead of a kind test;
  - motion blur, depth of field and the CSG seam come from the shared `CPatch::probe`;
  - REYES and raytrace share the grid shading;
  - the time strata apply to every cell of a frame that is not static for shading and, since RQ3, to every REYES grid of it (zbuffer keeps time 0: RQ5):
    one mechanism for the camera hiders that support motion blur.
- [x] **No plug-in interface changes**: display 2.0.0, shadeop 1.1.0, dlo, implicit and the hider ABI (`OR_HIDER_ABI_VERSION`) are
  unchanged. `kRendererServicesVersion` stays 2.6.1 (its value after the first master sync).
- [x] **Registered violations are not extended**:
  - DB-011: no line added. `reyes.cpp -> CRenderer::inFrustrum` is retired (Q18, approved), which constitution rule 8 asks for when
    touching the area.
  - DB-004 and DB-006 are untouched.
  - `ribvector-core-residual.txt` gains no line: the new hider files compile into `ribVector_obj` beside `trace.cpp` and need no Core file.

**Re-check after Phase 1 design**: passed. Two items are conditional on answers:
- Q18 (frustum, approved (b)): the allowlist and the Hiders metric fall by one line and one reference (RQ4: SC-008's wording);
- Q4 (layout owner, approved): the hider-side map; Geometry gains no per-surface slot.

## Design overview (details in research.md and contracts/)

| Layer | What changes | Where |
|---|---|---|
| Option | `Option "shadingrate" "string camerahits" ["hits"\|"cells"]` (Q1, approved), four layers plus `ribOut`, copied into `FrameParams::cameraHits` | contracts/option.md |
| Cells | the capture dicer `CCellDicer : IDicer` runs `leaf->dice()` once per hit surface; the leaves form a `CCellLayout` | research R1; contracts/cell-shading.md §2 |
| Mapping (FR-063) | `CCellLayout::locate(u, v)` returns the leaf, quad, 4 corners and 4 weights; `CSurface::hitParameters` converts a hit's (u, v) to `sample()`'s domain (bilinear-patch override) | contracts/cell-mapping.md |
| Grid shading | `CHider::shadeGridVertices`, used by REYES's `shadeGrid` (byte-identical) and by the cell shader; grid-shade observer for tests | research R6 |
| Hit shading | the `traceGroups` branch for the camera bundle: fallback first, then the cells in an isolated shading state, once per (leaf, time), release/acquire, write-back, unchanged `postShade` | research R10 |
| Footprint | cells: REYES's grid du/dv and finite differences; fallback camera hits: `da` and `db` times `shadingRate` | research R11 |
| Motion | a frame that is not static for shading (FR-061; NQ1 replaced Q2's shutter-only test) -> every cell **and every REYES grid** is shaded at `t_k = k/16`, k = 0..16, with REYES's flags at 0 and 1 and one key scheme for all 17 times (NQ3), blended by the sample's or hit's time (zbuffer keeps time 0: RQ5) | research R4, R7; section "REYES over the shutter" |
| Static for shading | decided once per frame by the core at render start, before the threads: shutter closed, or no camera motion, no moving object or light, no bound shader reading `time`/`dtime`/`dPdtime`, and no unexpanded procedural (NQ1, NQ2 approved); published as a Graphics State per-frame value read by every hider | section "REYES over the shutter" |
| AOVs | all channels interpolated, as REYES does | research R8 |
| Displaced | no special case: the capture runs REYES's no-layout probe recursion | research R9 |
| Frustum | the frustum planes in `CGeometryFrame` and a header-only Geometry `inFrustum`, called by `CReyes::inFrustum` and the capture dicer (Q18 approved) | research R12 |

## Phasing

Each phase ends with a pause for the maintainer and a reminder to commit. Each phase starts with a test pause: the tests are written, seen
red and approved. Every phase before the flip proves inertness:
- the byte oracle (`tools/oracle.py`), which hashes every file a scene writes (images, depth and AOV displays, photon maps, cache files),
  in three cases:
  - every scene of every hider with the Option absent;
  - every raytrace scene with `hits` prepended, the line-up's "before" form;
  - the reyes and zbuffer scenes with `cells` prepended;
- `ctest -L architecture`;
- the everyday run.

The sweep runs at the gates of phases 2, 4 and 5 and at the flip. The oracle's cases per phase are fixed by the maintainer's answers of 2026-11-23 (tasks.md, "Oracle scope"): phase 1 runs the three cases, phase 2 A, B and C restricted to ray-tracing reyes and zbuffer scenes, phases 3 and 4 B and a sampled tripwire, phase 5 A on non-raytrace scenes, B and C, phase 6 a `src/` unchanged check.

| Phase | Content | User stories / FR | Gate |
|---|---|---|---|
| **0. Setup and baselines** | The first master sync (the first task of Phase 0: the coordinator merges current master, which carries #197, #199, #200, #204 and #115, so the services are 2.6.1; #205 is not on master yet and comes with the Phase 2 sync) comes first, so every baseline is recorded once, on the synced tree. Then: the phase-0 byte oracle (`tools/oracle.py --record`); the performance baseline (3 scenes, R14); check whether `Motion_Replay_*` sessions render raytrace motion; check how a shader that reads `time`, `dtime` or `dPdtime` is detected at render start (stop and ask if that needs a Shading or services change: "Stop condition" below); the Linux tree and its baseline; characterisation tests for the two suspected defects (Q11 bilinear-patch parameter, Q12 REYES AOV fourth corner), then a GitHub search, and the maintainer decides whether to file | prerequisites | oracle recorded; findings reported |
| **1. Foundational (inert)** | the Option (four layers, `FrameParams`, `ribOut`, default `hits`); `shadeGridVertices` and REYES's `shadeGrid` on it; the frustum planes in `CGeometryFrame` (Q18), with `Geometry_FrustumEquivalence` and the deletion of the retired allowlist line; `cellMap.h` and `hitParameters`; the grid-shade observer; stats counters | US4; FR-050, FR-061, FR-063 | oracle 0 differences; architecture; everyday |
| **2. Cell shading, static frames (MVP)** | the capture dicer, the per-surface layout, the cell cache and its publication, the `traceGroups` branch, the per-hit fallback, the write-back. In a frame that samples motion the Option still shades per hit until phase 4 (temporary, removed there) | US1, US2; FR-001-FR-016, FR-030 | the cellshading tests of phase 2; oracle; sweep |
| **3. Footprint** | fallback differential scaling; the derivative and secondary-footprint tests | US3; FR-015, FR-020, FR-021 | the phase tests; oracle |
| **4. Motion on raytrace, determinism, GI** | the time strata and their keys (an interim shutter test, Q2, which phase 5 replaces by NQ1; Q3 and NQ3); `CellTime_*`; `CellGi_RecordsAgree`; `CellCrop_Equals`; the new sweep entries (`-t:1`, default, `-P:2`); `AreaLight_EmitterMotion*` with the Option on (prediction R7; a failure is an FR-017a finding); the cost and memory measurement; the Linux build and the new entries on Linux | US6; FR-017, FR-017a, FR-031, FR-032, FR-040 | sweep on macOS; the new entries on Linux; oracle |
| **5. REYES over the shutter (#196; zbuffer keeps time 0, RQ5; gated, inert with the Option off: NQ7)** | the per-frame "static for shading" value (core at render start, Graphics State; NQ1, NQ2); REYES's `shadeGrid` shades a grid of a non-static frame at the 17 strata through `shadeGridVertices`; the inner strata's shaded values are stored per vertex beside the existing two stages (NQ5); the moving colour and extra-sample macros of `stochasticQuad.h` blend the two strata around the sample's time; static-position grids of a non-static frame take the moving path with equal positions (NQ4); zbuffer is unchanged (`ZbufferTime0_Unchanged`, RQ5); the replacement of `AreaLight_EmitterMotion_GridTime` for reyes and the new reyes `AreaLightProbe_EmitterMotion-*` probes (NQ8), reviewed; REYES motion render time measured; sweep entries; Linux build and the new entries | FR-017, FR-017a, FR-061; SC-009 | oracle (Option off, and frames static for shading with the Option on); sweep; the new probes; Linux |
| **6. Documents and parity measurement (inert)** | the manual, `RIB_GUIDE.md`, `HIDER_PARITY.md` (the "raytrace ignores ShadingRate" gap and D3/D4 rewritten as "closable by opt-in, closed at the flip"), `DEVNOTES.md`, the CLAUDE.md draft (`claude-md-draft.md`, including gotcha 46's "Motion" paragraph and the "REYES shading vs. sampling trap"), the manual's and `RIB_GUIDE.md`'s account of the time-0 behaviour replaced, `Cell_DocPaths`; `Parity_*-cells` measured and recorded with the Option on | US7; FR-052; SC-003 measurement | `Cell_DocPaths`; oracle; everyday |
| **7. Line-up and flip (last)** | `tools/lineup.py` on the synced tree, now including every reyes and zbuffer frame that is not static for shading (28 reyes scene files, counted in T015; the zbuffer ones never change), then **stop for the maintainer's approval**. After approval: flip the default; re-render the approved references once (`rerendered-references.md`); pin `hits` where approved (Q14); re-record the approved non-image artifacts; lower the parity thresholds (SC-003); update the DOMAIN_BOUNDARIES history; full validation on macOS and Linux | US5; FR-051, FR-053; SC-003-SC-006, SC-008 | everyday, sweep, architecture on both platforms; no threshold widened |

**Master fixes before phase 2** (RQ1, RQ2; bug-fix session, not 054 work): `ShadingInterpolation "constant"` on every hider (GitHub #204) and
`GeometricApproximation "focusfactor"` (default 0; GitHub #205). #204 is already on master (`4ee81900`) and comes in with the Phase 0 sync; #205 is still to be fixed and comes in with the Phase 2 sync, together with #212 ("Too many eye splits" under an orthographic camera: a fix in `CPatch::probe` on top of #205, touching only the eye-plane test (line 426), the warning guard (line 479) and the "(null)" name; no shading-rate, DOF, motion or `estimateDicing` line). Bug-fix queue as the coordinator gave it: #205, then #16 and #201, then #212, then #211, #113, #203, #209, #208, then #210 (queued to land before Phase 5; the SYNC 3 path owns it, and `Cell_Characterize_StaticAovFourthCorner` flips when it lands), then #169 and #156. Both touch the REYES and zbuffer rasterizers or
`CPatch::probe`; phase 5's `stochasticQuad.h` change is written on top of the constant fix.

**What #204 changed on master** (read at the sync): `rasterFlags.h` has `RASTER_CONSTANT_SHADING = 1<<14` (above `RASTER_GLOBAL_MASK`, no dispatch case); `reyes.cpp`'s `shadeGrid` copies the attribute flag onto the quad grids; `stochasticQuad.h` has a `flatUV()` macro and changed `cu`/`cv` in `colorOpacityUpdate` and `drawExtraSamples` (about 215 macro lines were re-aligned by clang-format); `zbufferQuad.h`'s `recordPixel` changed; `state/attributes.h` has `ATTRIBUTES_FLAGS_CONSTANT_SHADING = 1<<26`; `RiShadingInterpolation` is implemented in `rendererContext.cpp` (an unknown type is a `CODE_RANGE` error); CLAUDE.md gotcha 47 describes it. The "constant" corner is **v0, the grid vertex (i, j): the cell's lowest-u, lowest-v corner**, and the cell mapping uses the same corner. The first sync happens before any 054 source edit, so these arrive without a textual conflict; the later edits of `reyes.cpp` (phase 1's `shadeGrid` routing), `stochasticQuad.h` and `zbufferQuad.h` (phase 5) are written on top of them, and the Phase 2 sync (#205) may conflict in the files phase 1 touched.

**Master sync before implement.**
- The first sync is the first task of Phase 0, before any baseline, so baselines are recorded once. The worktree starts at `b9dec4e5`; master now also carries #197, #199, #200, #204 (`4ee81900`) and #115 (services 2.6.1).
- #205 comes with the Phase 2 sync (a second oracle baseline, because it moves REYES depth-of-field images).
- A later master move before phase 7 means the line-up is taken again (contracts/lineup.md); a last sync precedes the closing validation.

## Files and interfaces 054 changes

Status: planned. Rows marked with a Q or an RQ that is still open depend on its answer.

**Existing files edited**

| File | Domain | Change |
|---|---|---|
| `src/ri/hiders/hider.h` | Hiders | new protected `shadeGridVertices(...)`; protected `cellShader`, `cellBundle` members; public inline `probeSurface(...)` for the capture dicer |
| `src/ri/hiders/trace.cpp` | Hiders | the branch at `traceGroups`' shading call (`:210`) |
| `src/ri/hiders/reyes.cpp`, `reyes.h` | Hiders | `shadeGrid`'s four grid shadings go through `shadeGridVertices`; `inFrustum` calls the Geometry test (Q18) |
| `src/ri/hiders/raytracer.cpp`, `raytracer.h` | Hiders | owns or shares the frame's `CCellShader` (create/destroy in the table functions), sets `cellBundle`, passes the channel layout |
| `src/ri/geometry/object.h` | Geometry | `virtual void CSurface::hitParameters(const CRay &, float &, float &) const` (default inline identity) |
| `src/ri/geometry/patches.h`, `patches.cpp` | Geometry | the `CBilinearPatch::hitParameters` override (Q11) |
| `src/ri/geometry/geometryFrame.h` | Geometry | the frustum plane coefficients and a header-only `inFrustum(frame, bmin, bmax)` with `CRenderer::inFrustrum`'s expression (Q18) |
| `src/ri/state/options.h`, `options.cpp` | Graphics State | `COptions::cameraHits`, its default `constexpr` (the flip changes it), `find("shadingrate:camerahits")` |
| `src/ri/state/stateVocabulary.h`; `src/ri/state/frameParams.h` (and `frameParams.cpp`, the default value) | Graphics State | `CameraHitShading` (vocabulary, global namespace) and `FrameParams::cameraHits` |
| `src/ri/state/declarations.cpp` | Graphics State | the standard declaration of `camerahits` (string) |
| `src/ri/render/rendererContext.cpp` | Core | the `RiOptionV` branch |
| `src/ri/render/rendererDeclarations.cpp` | Core | pre-declaration |
| `src/ri/render/rendererFrame.cpp` | Core | `beginFrameParams` copies `cameraHits`; the geometry frame takes the frustum planes (Q18) |
| `src/ri/render/rendererShadingServices.cpp` | Core | the `option("shadingrate:camerahits")` answer (beside `arealight:*`) |
| `src/ri/parse/ri.h`, `ri.cpp` | Scene Interface | tokens |
| `src/ri/output/ribOut.cpp` | Scene Interface | the Option round trip |
| `src/common/riVocabulary.h`, `riTokens.cpp` | Infra | tokens (`Common_VocabularyConsistency`) |
| `src/common/stats.h`, `stats.cpp` | Infra | three counters |
| `src/ri/CMakeLists.txt` | build | the new sources in both source lists (`ribRender_obj` and `ribVector_obj`) |
| `tests/CMakeLists.txt`, `tests/visual/CMakeLists.txt`, `tests/visual/determinism-scenes.cmake` | tests | the new `cellshading` directory, `Parity_*-cells`, the sweep entries |
| `tests/visual/parity-thresholds.md`, the threshold values in `tests/visual/CMakeLists.txt` | tests | phase 7 only: lowered |
| `tests/architecture/allowlist.txt`, `metrics-baseline.txt` | tests | phase 1: the line `reyes.cpp -> CRenderer::inFrustrum` deleted, the Hiders baseline lowered (Q18; RQ4) |
| `tests/shading_contract/scenes/sit_row3_raytrace_*.rib` | tests | phase 7, Q14: pin `hits` |
| recorded artifacts: `examples/rib/tests/references/*`, `tests/shading_contract/replay/*`, `tests/gi_determinism/*`, `tests/gi_split/reference/*`, spec 039's occlusion golden, possibly `tests/unit/motion/replay/*` | tests | phase 7 only, each after approval |
| `docs/site/content/manual/reference/hiders.md`, `DEVNOTES_DETAILS/RIB_GUIDE.md`, `DEVNOTES_DETAILS/HIDER_PARITY.md`, `DEVNOTES.md`, `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` (history or "Specs that moved no entry"), `DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` §8.1 (as built) | docs | phase 6 |

**New files**:
- `src/ri/hiders/cellShading.h`, `cellShading.cpp` (the `CCellShader` and `CCellDicer`);
- `src/ri/hiders/gridShading.cpp`;
- `src/ri/geometry/cellMap.h`, `cellMap.cpp`;
- `tests/cellshading/*`;
- `examples/rib/tests/cell-*.rib`;
- `specs/054-shading-rate-all-hiders/tools/{gen_scenes.py,oracle.py,lineup.py,predict_emittermotion.py}`;
- `specs/054-shading-rate-all-hiders/{lineup.md,rerendered-references.md,claude-md-draft.md,validation.md}`.

**Internal APIs added or changed**:
- `CHider::shadeGridVertices`, `CHider::probeSurface`, `CHider::cellShader`, `CHider::cellBundle`;
- `CHider::traceGroups` (behaviour, Option `cells` only);
- `CReyes::shadeGrid` (internal), `CReyes::inFrustum` (body: the Geometry test);
- `CCellShader`, `CCellDicer`;
- `CCellLayout`, `CCellLeaf`, `CCellHit` (Geometry);
- `CSurface::hitParameters` (new virtual);
- `CGeometryFrame` (frustum planes) and the Geometry `inFrustum`;
- `FrameParams::cameraHits`, `CameraHitShading`;
- `COptions::cameraHits`;
- `RiOption "shadingrate"` (public RIB/RI behaviour);
- `setGridShadeObserver`, `CGridShadeReport` (test seam);
- stats counters;
- (RQ3) the per-frame "static for shading" value (Graphics State; its name is fixed with NQ1), installed by the core at render start;
  `CReyes::shadeGrid`'s strata; REYES's per-vertex strata block (`CRasterGrid`, `newGrid`, `copySamples` stage index); the moving
  colour and extra-sample macros of `stochasticQuad.h`.

**Existing files added by RQ3 (#196)**:

| File | Domain | Change |
|---|---|---|
| `src/ri/hiders/reyes.cpp`, `reyes.h` | Hiders | a protected virtual `shadesOverShutter()` (true for `CReyes` and `CStochastic`, false in `CZbuffer`) gates the strata; `shadeGrid` shades non-static frames at 17 strata; `newGrid`/`numVertexSamples` size the strata block; `copySamples` writes stage k |
| `src/ri/hiders/stochasticQuad.h` (and `stochastic.cpp` where the per-sample stage is read) | Hiders | the moving `colorOpacityUpdate`/`drawExtraSamples` blend between strata k and k+1. The static macros are untouched. Written on top of the RQ1 master fix, which also edits this file |
| `src/ri/hiders/zbuffer.h` | Hiders | **one line**: a `shadesOverShutter()` override returning false (RQ5: zbuffer keeps time 0; `CZbuffer` derives from `CReyes`); `zbuffer.cpp` and `zbufferQuad.h` are not edited, and NQ6's time average is withdrawn |
| a new `src/ri/state/frameShadingTime.h` (name with NQ1) | Graphics State | the per-frame "static for shading" value and its accessor (installed and uninstalled like `FrameParams`) |
| `src/ri/render/rendererContext.cpp` (`addObject`), `renderer.cpp` or `rendererFrame.cpp` (render start) | Core | gather the moving objects, lights, time-reading shaders and unexpanded procedurals; install the value before the threads start |
| `tests/arealight/CMakeLists.txt`, `tests/visual/arealight-probes.cmake` | tests | `AreaLight_EmitterMotion_GridTime` replaced for reyes (its zbuffer assertion stays); reyes EmitterMotion probes added (NQ8, a reviewed task) |
| `docs/site/content/manual/reference/hiders.md`, `DEVNOTES_DETAILS/RIB_GUIDE.md`, `HIDER_PARITY.md`, the CLAUDE.md draft (gotcha 46 "Motion") | docs | the time-0 description replaced |

**Not changed** (the files that matter for spec 035's boundary):
- `src/libshader/**`: `shading.cpp` (including `shade()`, `fillPointKeys`, the derivative branches), `shaderGlobals.h`, `situation.cpp`,
  `rendererServices.h` (2.6.1 after the first sync), the bundles and the point-key observer;
- `src/ri/hiders/shadingProducer.cpp`;
- `src/ri/geometry/surface.cpp`, `patchLayout.{h,cpp}`, `object.cpp` (`estimateDicing`);
- the hider ABI headers.
- (No longer in this list since RQ3: `stochasticQuad.h`, `stochastic.cpp`; `zbuffer.cpp` and `zbufferQuad.h` stay unchanged since RQ5.)

## Coordination with other specs

- **035 (closure tree, Bxdf)**:
  - 054 touches no Shading file and not `shadingProducer.cpp`, so `shade()`'s surface step is 035's alone.
  - Likely shared files with mechanical conflicts: `ri.h`/`ri.cpp`/`riVocabulary.h`/`riTokens.cpp` (token lists), `rendererContext.cpp`
    (`RiOptionV`, if 035 adds `Option "closuremode"` per D13), `options.h`/`options.cpp`, `state/declarations.cpp`,
    `rendererDeclarations.cpp`, `rendererShadingServices.cpp`.
  - Semantic coupling: 035's per-cell closure evaluation will run inside 054's grid shading (the cell cache stores colour channels today; a
    closure-tree payload per vertex is 042's corner-tree rule, FR-063 and FR-070).
  - Recommended boundary: 054 owns `hiders/cellShading.*`, `gridShading.cpp`, `trace.cpp`'s branch and `geometry/cellMap.*`; 035 owns
    `libshader/**` and `shadingProducer.cpp`; whoever merges second takes the token and option list conflicts.
- **042 (direct integrator)**: consumes `CCellHit` (Geometry, reachable from Transport), the Option and the footprint rule (binding constraints
  in spec.md).
- **057**: `AreaLight_EmitterMotion` is governed by FR-017a (prediction R7). The static probes are predicted to pass (research R7).
  `AreaLight_EmitterMotion_GridTime` is replaced in a reviewed task (NQ8).
- **The RQ1 and RQ2 master fixes** (bug-fix session): they touch `stochasticQuad.h`, the zbuffer rasterizer, `attributes.*`,
  `rendererContext.cpp` and `CPatch::probe` (`surface.cpp`). Phase 5 edits `stochasticQuad.h` after them. The order is: fixes on master,
  then a master sync, then phase 2.

## Versioning

- **Internal, no version**:
  - the hit-to-cell mapping (`CCellLayout`, `CCellHit`) is internal C++ inside `libRIBRender`/`libRIBVector`, not a plug-in boundary
    (Principle VIII rule 4 names the plug-in families; D7 and D30 part 3 extend it to every plug-in type at spec 051);
  - `FrameParams`, `CGeometryFrame` and `CHider` are internal.
- If 051 exposes the mapping in an integrator plug-in table, it starts there at **1.0.0** as a new interface (the maintainer's rule of
  2026-11-23).
- **Unchanged**: `kRendererServicesVersion` 2.6.1 (FR-062: `shadingCellFootprint` already exists and no member changes), the hider ABI, and
  display, shadeop, dlo and implicit.

## Resources

- **CPU** (research R15 and R16; all through `cpujob`, `-j4` at most, sweeps, the oracle, the line-up and Linux at `-j2`, foreground; re-derived 2026-11-23 after the analyze stage and the maintainer's decisions, with the byte oracle costed for the first time). Derived from the line-up's rate of about 4 to 5 s per render at `-j2` (600 to 700 renders in 40 to 60 min); nothing is measured yet:
  - oracle cost: about 750 scenes (case A), about 310 raytrace scenes (B) and about 420 reyes and zbuffer scenes (C). A record or case A is about 0.8 h, A+B about 1.2 h, A+B+C about 1.8 h;
  - cases per phase: see tasks.md "Oracle scope" (phase 1 A+B+C; phase 2 A+B and C restricted to ray-tracing scenes; phases 3 and 4 B and a sampled tripwire; phase 5 A non-raytrace, B and C; phase 6 none unless `src/` changed);
  - per phase, macOS / Linux: phase 0 about 2.8 h / 2 h (the sync, the from-scratch build, the oracle record, the performance baseline, the Linux tree and baseline); phase 1 about 3.1 h / 0; phase 2 about 4.4 h / 0 (the #205 and #212 sync, a second oracle record); phase 3 about 1.3 h / 0; phase 4 about 3.2 h / 1.5 h; phase 5 about 4.6 h / 1.5 h (incl. the REYES motion measurement; zbuffer is not touched, RQ5); phase 6 about 0.5 h / 0; phase 7 about 5 h / 2.5 h (the line-up about 1.5 h; after the flip the everyday run grows from about 8 to about 15 min wall and the sweep from about 13 to about 22 min on macOS and from 26 to about 45 min on Linux);
  - total: about 25 h of macOS and about 7.5 h of Linux `cpujob` time. The plan's earlier figure (11 to 14 h and 5 h) did not cost the oracle, which is about 8.1 h of the macOS total after the scope reductions (11.7 h before them).
  - The slower REYES motion tests may exceed their per-test `TIMEOUT` after the flip (NQ10).
- **Disk** (Q20, approved option B: the maintainer frees space before builds, and a full build tree per spec is available):
  - the worktree build tree: about 2.8 GB;
  - oracle hashes: about 1 MB (the oracle hashes outputs as it renders and keeps no image);
  - line-up images: about 150 to 300 MB, written **outside the build tree** to a directory given to `tools/lineup.py --images <dir>`
    (default: a fresh directory under the system temporary directory). Only `lineup.md` and the difference maps of the `changed` rows are kept
    until approval, and the directory is deleted after the re-render;
  - re-rendered references: about 5 to 8 MB of churn;
  - sweep outputs: about 250 MB transient.

  Total: about 2.8 GB long term, plus about 0.5 GB transient during the line-up.

## Decisions approved (2026-11-23)

The maintainer approved every plan question that was due before tasks.md, as recommended, through the coordinator:
- **Q1**: `Option "shadingrate" "string camerahits" ["hits"|"cells"]`.
- **Q2**: whole-frame motion, decided by the shutter. *(Superseded by NQ1 for the final rule; it stays as phase 4's interim test.)*
- **Q3 and Q3a**: K = 16. *(Q3a, "REYES's keys at times 0 and 1", is superseded by NQ3: one key scheme for all 17 times.)*
- **Q4**: the hider-side layout map.
- **Q5**: FR-061 amended: the shared interpolation is the hit-to-cell mapping.
- **Q6**: SC-002 equality on scenes the primitive fills; silhouette differences recorded only.
- **Q16**: per-hit shading in motion frames until phase 4.
- **Q18**: the frustum planes in `CGeometryFrame`; the DB-011 line `reyes.cpp -> CRenderer::inFrustrum` is retired.
- **Q20**: option B; the line-up's images stay out of the build tree's long-term footprint (section "Resources").
- **Confirmed**: Q7, Q8, Q19.
- **At their later phases**: Q9-Q14 and Q17 (Q15 closed), all answered since: Q9-Q12 at Phase 0 (spec.md, "Session 2026-11-24"), Q13 by RQ4, Q14 and Q17 at the line-up (below, 2026-11-26 to 2026-11-28).

spec.md carries the answers (Clarifications, "Session 2026-11-23 (plan)"; FR-017, FR-050, FR-061 and SC-002 amended).

**RISpec review answers (2026-11-23)** (spec.md, "Session 2026-11-23 (RISpec review)"):
- **RQ1**: `ShadingInterpolation "constant"` is fixed separately on master before phase 2. 054 maps `"constant"` to weights (1,0,0,0) on the
  v0 corner that fix chose (the grid vertex (i, j): lowest u and v). #204 is on master (`4ee81900`). This is a dependency, not 054 work.
- **RQ2**: `GeometricApproximation "focusfactor"`, default 0, is fixed separately on master before phase 2. REYES's depth-of-field images
  change there, and 054 inherits the rule through FR-003.
- **RQ3, changed from the recommendation**: #196 is fixed by 054 for the hiders that support motion blur (RQ5 excludes zbuffer). REYES shades over the shutter with the same K = 16 strata, one
  mechanism for every camera hider. FR-061's byte identity holds for frames static for shading. Changed REYES images join the
  line-up. 057's `_GridTime` test and the documents are updated in a reviewed task. The merge message closes #196 with #94.
- **RQ4**: FR-060 and SC-008 read "no line added; the retired `inFrustrum` line deleted, baseline lowered". This also answers Q13.

New constraint (maintainer, 2026-11-23): every decision is reviewed against RISpec 3.2 wherever the standard defines the behaviour, and follows it.
See "RISpec 3.2 conformance" below. The conflicts it found are the questions RQ1-RQ5.

**Decisions approved (2026-11-26 to 2026-11-28, Phases 5 to 7)** (spec.md, "Session 2026-11-26 to 2026-11-28"):
- **K = 16** time strata; no `TIMEOUT` raised (NQ10).
- **Q10**: met by the cell lookup's coherence cache (1.13 s).
- **Q14**: `sit_row3_raytrace_*` and the trace replay pin `hits`. **Q15**: closed, confirmed by the line-up's self-test.
- **Q17**: the 66 probe rows pin `hits`; 20 tests asserting per-hit behaviour pin it after the flip, and the two pair partners of a pinned probe.
- **`-P:N`**: no facts travel; `CellShade_NetworkIdentity` pins it.
- **The deforming-mesh fix**: `CObject::moving()` (a virtual) for the frame's decision.
- **Option C**: the time-varying coordinate systems are GitHub #278; `Visual_teapot-motion-reyes` re-rendered once.
- **T133 thresholds**: `Parity_hifreq-cells` lowered to 2; `Parity_flatshade-cells` and `Parity_aov-cells` stay at 20 (SC-003 amended: the aov value is bounded by #210).
- **The flip**: `cells` is the default (T129).

## Questions for the maintainer as asked at plan (recommendation first)

Q1-Q8, Q16 and Q18-Q20 are approved as recommended. **Q9 to Q12 are answered (2026-11-24, the Phase 0 ask-points):** Q9 accepted (cached shading results live for the whole frame; peaks are recorded); Q10 accepted as planned (a static 8 x 8 rate-1 scene at most 1.2 s, i.e. at least 3 times faster than raytrace's 3.64 s today; motion scenes no slower; sparse scenes judged by grid count; memory recorded); Q11 confirmed and **filed as GitHub #224 (P1)**, "Raytrace hider: wrong (u, v) on a bilinear patch mesh with more than one patch" (raytrace's shader-visible (u, v) is up to 0.25 off on a 2 x 2 mesh; not fixed in 054, so option-off images do not move); Q12 is GitHub #210 (confirmed: the static AOV differs from the colour by 0.0607 at `ShadingRate 16`; not fixed in 054). Q14 and Q17 are open until their phases; Q15 is closed (2026-11-23).

| # | Question | Recommendation | Alternatives | Source |
|---|---|---|---|---|
| Q1 | Option name and values | `Option "shadingrate" "string camerahits" ["hits"\|"cells"]`; since RQ3 (NQ7) it also gates the reyes time strata (the original "reyes and zbuffer ignore it silently" is superseded) | `Option "shade" "camerahits"` (next to `camerahitmode`, confusing); a hider parameter (forbidden by FR-050) | R3 |
| Q2 (superseded by NQ1; phase 4's interim test) | "Something moves"; whole frame or affected cells | whole frame, shutter-based: `OPTIONS_FLAGS_MOTIONBLUR` and `SAMPLEMOTION`. A static scene with an open shutter pays the strata | plus "camera moves or a moving object was added" (needs a core-to-hider channel, misses procedural contents); per cell (misses moving lights and occluders: violates FR-017) | R4 |
| Q3 | Number of time strata and their relation to REYES's times | K = 16, shaded at the boundaries `k/16` (17 times) including REYES's 0 (open) and 1 (close), lerp by the hit's time; K = 1 is REYES's moving-grid rule | K = 8 (3.2 sd margin on the 057 probes); `min(16, nx*ny)` (couples shading to `PixelSamples`, against D20); midpoint strata | R4, R7 |
| Q3a (superseded by NQ3) | Keys at the close time | REYES's keys (cell rule) at 0 and at 1, `cellKey(..., k)` inside | distinct key at 1 (loses bit-identity with REYES at time 1) | R4 |
| Q4 | Owner of the per-surface layout and cache | hider-side sharded map in the frame's cell shader, keyed by surface | a hider-owned slot on `CSurface` | R1 |
| Q5 | FR-061 says "interpolation" is shared by reyes and raytrace, which cannot hold with REYES byte-identical | read it as: dicing, rate and grid shading shared; interpolation = the FR-063 mapping (Geometry); REYES's rasterizer interpolation stays. Amend FR-061's wording | reroute `stochasticQuad.h` (breaks FR-061's byte identity) | R5 |
| Q6 | SC-002 exact set equality at silhouettes. REYES coverage is micropolygon-based and raytrace is exact, so a silhouette grid can be hit on one hider only; REYES's shaded set also contains grids later hidden | assert equality on frame-filling scenes (no silhouette, no overlap); record silhouette differences in a separate measured test; amend SC-002 | add a REYES "grid has a final visible sample" hook (more code in `stochastic.cpp`, which 054 otherwise leaves alone) | R2, tests |
| Q7 | Non-interpolable AOV types | none exist at displays: interpolate every channel bilinearly, as REYES | nearest vertex for declared integer-like channels (breaks FR-011) | R8 |
| Q8 | Camera hits in nodes REYES culls (frustum for DOF lens rays, backface, eye-split cap, trims, region) | per-hit fallback with the FR-020 footprint, counted, listed in the manual | probe the culled node on demand (no REYES counterpart; the cell set would depend on hits) | R2 |
| Q9 | Cell cache memory at film resolution: about 100 MB static, about 1.7 GB in a 1080p motion frame | accept frame lifetime now (FR-012), record peaks; revisit with a measured case | eviction with deterministic re-shading (needs FR-012 changed) | R14 |
| Q10 | Performance budget for SC-007 | static 8x8 rate-1 shading-dominated: >= 3x faster; motion 8x8: not slower; sparse object: <= REYES's grids; memory recorded. Confirmed after the phase-0 baseline | none fixed until the baseline is measured | R14 |
| Q11 | `CBilinearPatch::intersect` writes the mesh-global (u, v) where `sample()` reads local: a suspected pre-existing raytrace defect for bilinear patch meshes | confirm by a characterisation test in phase 0, search the issues, file if new; do not fix in 054 (option-off images would move); the cell path converts through `hitParameters` | fix in 054 (violates FR-050) | R2 |
| Q12 | REYES's static `drawExtraSamples` reads `v2` for the fourth corner (`stochasticQuad.h:106`), while the static colour macro in the same `drawPixel()` reads `v3` (`:294-303`): a suspected AOV defect, read in the code but not yet tested. It bounds how far `Parity_aov` can fall (SC-003) | **filed as GitHub #210 (2026-11-23), not fixed here** (fixing it may change AOV references; note it if 054 touches that code path); confirm by the characterisation test; keep SC-003 for `Parity_aov` as "below today's value" and accept a small drop | fix in 054 (breaks REYES byte identity) | R8 |
| Q13 | Q18 (b) would lower the allowlist and metric by one; SC-008 says "unchanged" | accept "unchanged or lowered" | see Q18 (a) | R12 |
| Q14 | `sit_row3_raytrace_*` (they assert situation row 3, a per-hit camera hit) and the trace replay at the flip | pin `hits` on `sit_row3_*`; re-record the trace replay after approval | re-record both on `cells` (row 3 then covered only by fallback kinds) | R15 |
| Q15 (closed 2026-11-23: oracle case B proves the path from Phase 1; one confirming line at the line-up PAUSE) | The line-up's "before" images | the same binary with `hits` prepended (byte-identical to the starting tree by the oracle); no second build tree | a second tree of the starting commit (+2.8 GB) | R15 |
| Q16 | Phase 2 behaviour with the Option on in a motion frame (strata come in phase 4) | per-hit until phase 4, as a temporary rule removed in phase 4 | land the strata in phase 2 | Phasing |
| Q17 | Scenes that used raytrace as shading ground truth ("PixelSamples supersamples shading") | line-up action `shading rate` (add a small `ShadingRate`) per scene, with approval | pin `hits` (expires with the legacy value) | US5-3 |
| Q18 | Frustum test reachable from the capture dicer | (b) the planes in `CGeometryFrame` and a Geometry `inFrustum`: retires a DB-011 line (rule 8) | (a) `static CReyes::frustumTest` around the existing call: no movement | R12 |
| Q19 | US2 scenario 2 continuity at T-junction leaf edges | record as a limitation shared with REYES (colour can step where grids of different rates meet; REYES snaps positions, not shading) | none | R2 (O1) |
| Q20 | Disk with 035, 043 and 054 building at once (about 2.8 GB each, about 8 GB free) | build one spec tree at a time, or free the other trees before phase 0 | none | Resources |

**When each open answer is needed.**
- **Before tasks.md**: none (NQ1-NQ11 approved 2026-11-23).
- **At their phase**:
  - Q9 and Q10: after the phase-0 baseline;
  - Q11 and Q12: after the phase-0 characterisation;
  - NQ10: K = 16 confirmed after the phase-5 measurement; any timeout raise approved separately;
  - Q14 and Q17: at the flip. Q15 is closed.
- Q13 was answered by RQ4.

## RISpec 3.2 conformance

The text checked is `docs/references/RISpec3_2.md`; line numbers refer to that file.
- **Conforms**: the decision obeys what the standard defines.
- **Not defined**: the standard is silent, and the decision is kept.
- **Conflict**: the decision cannot obey the standard as it stands. It becomes a question (RQ).
- "Pre-existing" marks a deviation of the starting tree that the decision does not create, but that it either carries into the cell path or
  leaves in place.

| Decision | RISpec 3.2 | What the standard says | Verdict |
|---|---|---|---|
| FR-001: `ShadingRate` is an area in pixels, the number of shading evaluations per pixel area, the same on every hider | §4.2.7 `RiShadingRate` (l. 2144-2167) | "expressed in pixel area"; "a rendering program will shade at least at this rate, although it may shade more often"; "at least one shading calculation is done per primitive"; rate 1 is "at least once per pixel"; `RI_INFINITY` is once per primitive | **Conforms**. A cell's edge is at most `sqrt(rate)` pixels (`estimateDicing`), and every primitive gets at least one grid of 4 vertices. The legacy `hits` path shades more often, which the standard also allows. |
| FR-003: the rate correction for depth of field, `shadingRate *= max(1, coc/2)` (`CPatch::probe`), applied without a user control and shared with REYES | §4.2.7 (l. 2147-2149) | "will shade at least at this rate" | **Conflict, pre-existing on REYES; resolved by a master fix (RQ2 approved)**: `GeometricApproximation "focusfactor"`, default 0, before phase 2. 054 inherits the conforming rule through FR-003. |
| FR-003: the `motionfactor` correction | §4.2.12 `RiGeometricApproximation` (l. 2340-2354; "type value" is open to implementations) and Table 15.4 (`"GeometricApproximation:motionfactor"`, l. 5981) | the standard names the data and lets an implementation add approximation types | **Conforms**. It applies only when the user sets `GeometricApproximation "motionfactor"`; the default is 0 (`attributes.cpp:122`). Coarser shading is the user's request. |
| FR-003: the CSG seam clamp to rate 0.25 | §4.2.7 | "may shade more often" | **Conforms** |
| R5, FR-010: cells interpolated bilinearly (smooth) at the hit | §4.2.8 `RiShadingInterpolation` (l. 2172-2190) | `"smooth"`: "the color and opacity of all the pixels between shaded values are interpolated from the calculated values"; `"constant"`: "the color and opacity of all the pixels inside the region are the same" | **Conforms for `"smooth"`**, the default. The standard does not fix the interpolation formula, so parametric bilinear interpolation is allowed. **`"constant"`: conflict on every hider, resolved by a master fix (RQ1 approved)** before phase 2. 054 maps `"constant"` to the weights (1,0,0,0) on the corner that fix chooses, as a dependency. |
| R8, Q7: every display channel interpolated as colour is | §4.2.8 | speaks of colour and opacity only | **Not defined** for other channels; kept. Under RQ1's `"constant"`, the same rule applies to every channel. |
| D20, FR-002: `PixelSamples` is visibility only | §4.1.1 `RiPixelSamples` (l. 1393-1397) | "the effective hider sampling rate ... samples per pixel" | **Conforms**. The standard ties `PixelSamples` to hider sampling, not shading; with §4.2.7 it gives two independent controls. |
| FR-020, R11: the camera-hit footprint is `sqrt(ShadingRate)` pixels | §15 texture access (l. 5775-5776) | "the texture will be filtered over the area of the surface element being shaded (see the Shading Rate section)" | **Conforms**. The cell is the surface element being shaded. Per-hit fallbacks are scaled to the same area, and secondary hits keep their own element, the ray footprint. |
| FR-021: `Du`, `Dv`, `Deriv`, `area` as grid finite differences | §15 `Du`/`Dv`/`Deriv` (l. 5431-5442), `area` (l. 5541-5544), `du`/`dv` "change in surface parameters" (l. 4915) | forward differencing: `f(u+du) - f(u) = Du(f) du`; `area(P) = length(Du(P)*du ^ Dv(P)*dv)` | **Conforms**: REYES's grid differences are this definition. |
| Q2, FR-017: motion strata only in a frame with shutter open != close and motion sampling on | §4.1.1 `RiShutter` (l. 1300-1305) | "If min==max, no motion blur is done." | **Conforms** |
| Q3: K = 16 strata, shaded at `k/16` and blended linearly in time | §6 Motion (l. 4129-4146) | appearance parameters and moving lights change during the frame, "linearly over the intervals between knots"; the standard does not say when shading is evaluated within the shutter | **Not defined**; kept. The strata make moving lights and occluders show over the shutter on raytrace, which matches §6's intent. |
| FR-017a: REYES shades over the shutter (was: a static receiver at time 0, #196); zbuffer keeps time 0 | §6 (l. 4140-4142) | "Moving lights also are handled by placing them in a moving coordinate system." | **Conforms for reyes and raytrace after 054. zbuffer is excluded: §6 says "If the Motion Blur capability is not supported by a particular implementation, only the transformations, geometry and shading parameters from t0 are used to render each moving object." zbuffer supports no motion blur (manual hiders.md; HIDER_PARITY.md: "does no time sampling at all"), so time 0 is its conforming behaviour and #196 does not apply to it (RQ5).** (A hybrid, geometry at t0 with lighting averaged over the shutter, is a combination the standard does not describe: NQ6 is withdrawn.) |
| §4.2.8 `"constant"`: fallback kinds and the legacy `hits` value | §4.2.8 (l. 2172-2190) | one value per region | **Known deviation**: the per-hit fallback kinds (implicit, DSO, culled nodes) under `cells`, and raytrace under `hits` (gotcha 47: raytrace does not flatten yet), shade per hit. Recorded in the manual and `RISPEC_GAPS.md`; it closes for dicable kinds with the Option on. §6 Table 6.1 appearance motion (Surface, Color, Opacity, LightSource inside `MotionBegin`) is not supported by the renderer, so NQ1's list is complete for what it does. |
| Q1, FR-050: `Option "shadingrate" "camerahits"`, one value per frame | §4.1.4 `RiOption` (l. 1678-1695, Table 4.5); `RiWorldBegin` (l. 803) | implementation-specific options are set by `RiOption`; Table 4.5 names only typical options; "when RiWorldBegin is invoked, all rendering options are frozen" | **Conforms**. The name collides with no Table 4.5 name. The value is copied into `FrameParams` at frame begin (`WorldBegin`), when options are frozen. |
| Q1: an Option, not a hider parameter | §4.1.3 `RiHider` (l. 1598-1612) | the standard types are "hidden" and "null"; other hiders are implementation-specific | **Not defined**: the standard says nothing on how a hider shades or where such a control lives; kept. The standard hider "hidden" (openRender's reyes) is unchanged. |
| FR-016: matte objects keep today's behaviour | §4.2.9 Matte (l. 2192-2200) | "Matte objects are not shaded and are set to be completely opaque" | **Conforms in the output**. A matte cell is shaded, as on REYES, because displacement must run, but its colour is discarded (opacity -1, zero colour in compositing), so the image holds the matte. 054 does not change this. |
| FR-063, R2: the hit-to-cell mapping, the tie rule, the per-hit fallback kinds | none | | **Not defined**; kept. |
| FR-012, FR-031, R4 keys: one shading per grid per time, determinism, keys | none | | **Not defined**; kept. |
| R12: the frustum planes in `CGeometryFrame` | none (internal) | | **Not defined**; kept. |

### Questions from the RISpec review (answered 2026-11-23; see "Decisions approved")

RQ1, RQ2 and RQ4 were approved as recommended. RQ3 was changed from the recommendation: #196 is fixed in 054.

| # | Conflict | Recommendation | Alternatives |
|---|---|---|---|
| **RQ1** | `RiShadingInterpolation "constant"` is ignored by every hider. A cell path that always interpolates carries the gap to raytrace. | **Honour it on all three camera hiders, through a separate fix landed on master before 054's phase 2.** The fix (bug-fix session, after a GitHub search) adds the attribute's four layers (the RI call exists and is a no-op) and a constant variant to the REYES and zbuffer rasterizers: the micropolygon's value is its `(i, j)` corner, the lowest u and v. 054's mapping then gives `"constant"` the weights `(1, 0, 0, 0)` on the same corner, with no other change. No scene in the suite uses `"constant"`, so the REYES byte-identity of FR-061 holds on the suite. | (b) Do it inside 054 (phase 2): it touches `stochasticQuad.h`, `zbuffer*`, `attributes.*` and `rendererContext.cpp`, and FR-061's "REYES byte-identical" would need an exception for `"constant"` scenes. (c) Defer: record in `RISPEC_GAPS.md` and file an issue. The cell path then knowingly interpolates under `"constant"`, which the new constraint forbids. |
| **RQ2** | The automatic depth-of-field relaxation of the rate, `max(1, coc/2)`, shades less often than `ShadingRate` once the circle of confusion exceeds 2 pixels. That is a pre-existing REYES deviation, and FR-003 would share it with raytrace. | **Make the relaxation user-controlled for every hider, through a separate fix on master before 054's phase 2.** Add `GeometricApproximation "focusfactor" value` (the name PRMan uses; §4.2.12 allows implementation types; it mirrors the existing `motionfactor`, default 0 = off). REYES's depth-of-field images then change (the REYES DOF scenes and `Parity_dof`, listed by that fix), with their own diff and approval there. 054 shares the conforming rule by construction (FR-003 unchanged). | (b) Do it in 054's flip phase: it adds REYES references to the line-up and needs an FR-061 exception. (c) The cell path drops the factor alone: raytrace conforms, but its cells differ from REYES under DOF (breaks FR-003, FR-011 and D20's single rate). (d) Keep it and record the deviation: forbidden by the new constraint. |
| **RQ3** | REYES and zbuffer shade a static receiver at time 0, so moving lights and emitters act at their shutter-open pose (#196), against §6. The clarified decision (FR-017a) leaves #196 open. | **Keep the clarified scope: #196 stays its own spec.** 054 does not create the deviation, and fixing it changes REYES shading cost and images (strata on REYES grids). Record #196 in `RISPEC_GAPS.md` as a §6 deviation. If the maintainer wants it sooner, the cell strata of 054 (K = 16 at `k/16`) are the mechanism REYES would reuse. | (b) Bring REYES time strata into 054 after the flip: REYES images move under motion, FR-061 changes, and the cost grows. |
| **RQ5** (answered 2026-11-23) | Does #196 apply to zbuffer? RISpec 3.2 §6: "If the Motion Blur capability is not supported by a particular implementation, only the transformations, geometry and shading parameters from t0 are used to render each moving object." zbuffer supports no motion blur (manual hiders.md; HIDER_PARITY.md "does no time sampling at all"). | **zbuffer keeps time 0 in every frame**; #196 applies to reyes and raytrace. NQ6's time average is withdrawn (it would give geometry at t0 with lighting averaged over the shutter, a hybrid the standard does not describe). `CZbuffer` derives from `CReyes`, so a protected virtual `CReyes::shadesOverShutter()` (true for `CReyes` and `CStochastic`, false in `CZbuffer`, one line in `zbuffer.h`) keeps the strata off it (B1 of the second analyze run). | (b) Keep NQ6, record the hybrid as "Not defined; kept by decision" and say so in the manual. |

## REYES over the shutter (RQ3, #196; zbuffer keeps time 0: RQ5)

**What changes.** REYES today shades a static grid once, at time 0, and a moving grid twice, at 0 and 1. Its rasterizer blends a moving grid's
shaded values linearly by the sample's time `jt` (`stochasticQuad.h:80-158`). zbuffer samples no time and supports no motion blur, so it keeps time 0 (RQ5).

In a frame that is not static for shading, 054 makes every REYES grid shaded at the 17 times `t_k = k/16`, through the same
`shadeGridVertices` and the same keys as the raytrace cells:
- **Visibility is unchanged.** The grid's positions stay the two stages at shutter open and close, linear in time, as today. Bounds, strata
  culling and the rotation fast path are untouched.
- **Shaded values get strata.** The two existing stages hold `t_0` and `t_16`. A per-vertex block holds the 15 inner strata's Ci, Oi and
  channels (NQ5).
- **The rasterizer blends between strata.** The moving colour and extra-sample macros pick `k = min(floor(16 jt), 15)` and blend stage `k` and
  `k+1` with `f = 16 jt - k`. With K = 1 this is today's formula.
- **zbuffer.** Unchanged: time 0 in every frame (RQ5; NQ6's time average is withdrawn).
- **Shared mechanism.** The strata, the keys and the static-for-shading decision are one mechanism for the camera hiders that support motion blur, reyes and raytrace (Principle VIII
  rule 3; the project's rule that motion effects are implemented once).

**Q2 and Q3a revisited.**
- **Q2 (shutter-only "something moves") no longer fits.** Under it, every REYES frame with an open shutter would be shaded at 17 times. Such a
  frame changes on REYES even when nothing moves: the inner strata draw from other keys, and a blend of equal values can move by one ulp.
  - That breaks FR-061's byte identity for frames where nothing that reaches shading moves.
  - The suite has such frames, and they are exactly the controls: `arealight-emittermotion-static0-{reyes,zbuffer}` and
    `blobby-motion-still-{reyes,zbuffer}`.
  - Changed by **NQ1** (approved).
- **Q3a (REYES's keys at 0 and 1) still fits, but its reason is gone.** It kept raytrace bit-identical to REYES's two shading times while
  REYES did not change. Now both hiders use the same scheme, so cross-hider identity holds with either key at time 1. Changed by
  **NQ3**.
- **Q3 (K = 16) fits** for every hider. REYES's cost grows (NQ10).

### New questions (all approved as recommended, 2026-11-23)

| # | Question | Recommendation | Alternatives |
|---|---|---|---|
| **NQ1** (approved) | The exact "static for shading" condition (FR-061's byte identity; replaces Q2's shutter-only test for reyes and raytrace; zbuffer never reads it: RQ5) | Static for shading = shutter closed (open == close) or motion sampling off, **or**, at render start: no camera motion (`FrameParams.camera.hasMotion`), no object whose `moving()` is true, no light bound under a moving transformation (RISpec §6: lights move through moving coordinate systems; phase 0 confirms the renderer reads no motion keys on `LightSource` or `Surface`), no bound shader instance whose used parameters include `time`, `dtime` or `dPdtime`, and no procedural whose contents are unknown (NQ2). Decided once per frame by the core after `WorldEnd`, before the threads start, and published as a Graphics State per-frame value. Every hider reads it. Anything moving anywhere is taken to reach shading (conservative, frame level). The used-parameter test is a safe over-approximation: `PARAMETER_TIME` is also set by the `shadow()`, `environment()`, `visibility()` and `transmission()` builtins (`shaderFunctions.h:1959-2076`, `giFunctions.h:127-128`); `usedParameters` covers displacement, surface, atmosphere, interior, exterior and every bound light (`shaderParameters.cpp:35-49`) but not the imager (it does not read `time`). It needs no Shading change. | (b) Keep Q2: only closed-shutter frames are byte-identical, and the 4 static open-shutter reyes and zbuffer controls change. (c) Per grid: cannot see moving lights, occluders or reflections (violates FR-017). |
| **NQ2** (approved) | Procedurals and instances whose contents are unknown at render start (`DelayedReadArchive`, `RunProgram`, `DynamicLoad`) | Conservative: an unexpanded procedural in an open-shutter frame makes the frame not static. Object instances are inspected through their recorded definitions. Deterministic, because nothing is decided mid-frame. | Expand procedurals before rendering (changes memory, time and lazy semantics); decide on expansion (thread-order dependent: rejected). |
| **NQ3** (approved) | Keys at time 1 (Q3a revisited) | `k = 0` keeps the cell rule (byte identity of static frames); `k = 1..16` take `cellKey(id, u, v, k)`, **including time 1**. The end points decorrelate, and R7's margin model becomes exact rather than optimistic. | Keep Q3a (the cell rule at time 1 as well): also deterministic and the same on every hider, but the end points stay correlated. |
| **NQ4** (approved) | REYES grids whose positions do not move, in a frame that is not static for shading | Flag them `RASTER_MOVING` with stage 1's positions equal to stage 0's, so they take the moving raster path and its strata blend. No new rasterizer variant. Cost measured in phase 5. | A new flag and rasterizer variants for "static positions, time-varying colour": faster, but it doubles the macro-generated variants. |
| **NQ5** (approved) | Where the inner strata's values live | A per-vertex block after the two existing stages, `15 x (6 + E)` floats, allocated only for grids of non-static frames. P and the CoC stay in stages 0 and 1. | 17 full stages, positions included: changes REYES's visibility model and bounds (no). |
| **NQ6** (approved, **withdrawn by RQ5, 2026-11-23**) | zbuffer, which samples no time | ~~The shaded value is the trapezoid time average of the 17 strata.~~ **zbuffer shades at time 0 in every frame: no strata, no average, no change to its images.** RISpec 3.2 §6: without the Motion Blur capability only the t0 transformations, geometry and shading parameters are used. | The time average (a hybrid the standard does not describe). |
| **NQ7** (approved) | Gating, so every phase before the flip stays inert | REYES strata are gated by the same Option (zbuffer has none: RQ5). With `"cells"` they apply to non-static frames; with `"hits"` (the default until the flip, then the one-release legacy value) every hider keeps the starting tree's model. The legacy value then restores the pre-054 model on all hiders, documented. Names kept as approved (Q1). | Rename the values (for example `"legacy"`/`"054"`), changing the approved Q1; or land REYES strata ungated in phase 5 with its own approval (the suite goes red until references move). |
| **NQ8** (approved) | 057's `AreaLight_EmitterMotion_GridTime` and probes | In a reviewed task: `_GridTime` becomes `AreaLight_EmitterMotion_ShutterIntegrated`, asserting moving != static0 on reyes (the zbuffer assertion of `_GridTime` stays: it is true for both Option values). Add `AreaLightProbe_EmitterMotion-reyes_*` on the same three pixels and closed forms, registered from 054's own generator (057's `gen_scenes.py` and its scenes unchanged). R7's prediction applies: REYES blends corners and strata as the cell path does. `ZbufferTime0_Unchanged` (RQ5) covers zbuffer. | Edit 057's generator; or keep `_GridTime` pinned to `"hits"` only (it would then test the legacy value). |
| **NQ9** (approved) | Spec 057's own documents (gotcha 46's "Motion" paragraph, the 057 contracts) | Only the living documents change (the manual, `RIB_GUIDE.md`, `HIDER_PARITY.md`, the CLAUDE.md draft). Spec 057's directory is history and stays unchanged. | Annotate 057's validation.md with a pointer to 054. |
| **NQ10** (approved; K = 16 confirmed after the phase-5 measurement) | REYES motion render cost: grids are shaded 17 times instead of 1 (static) or 2 (moving) | Accept K = 16 for reyes and raytrace (one mechanism; zbuffer has none: RQ5), record the measured cost. Any per-test `TIMEOUT` raise for slower REYES motion tests needs its own approval (a timeout is not a tolerance). | A lower K for every hider (Q3's alternative K = 8: margin 3.2 sd on R7). |
| **NQ11** (approved) | Issue bookkeeping | Phase 7's validation records #196's test evidence on both platforms. The maintainer's merge message carries `Closes #94` and `Closes #196`, and no task depends on the merge. | none |

**Stop condition (maintainer, 2026-11-23; FR-062).** NQ1 needs to know, at render start, whether a bound shader reads `time`, `dtime` or `dPdtime`. Phase 0 reads how that can be detected (the shader's used parameters or flags, in Graphics State) and phase 5 implements it. **If detecting it needs a change to a Shading file (`src/libshader/**`) or to the services interface (`CRendererServices`, `kRendererServicesVersion`), 054 stops and asks the maintainer.** The plan assumes it does not.

## Open items recorded (not blocking the plan)

- **O1** Colour continuity at T-junction edges (Q19).
- **O2** The suspected defects Q11 and Q12: characterised in phase 0, not fixed here.
- **O3** Memory at film resolution (Q9).
- **O4** RENDER_ARCHITECTURE_REFERENCES §8.1's sketch ("hit region diced with `estimateDicing`, grouped per object per bucket") is superseded
  by FR-011's REYES grids; §8.1 is updated "as built" in phase 6.

## Risks

1. **REYES byte identity after the refactor.** `shadeGridVertices` must reproduce REYES's stores exactly; Q18 copies an expression across
   files.
   - Mitigation: the oracle on every REYES and zbuffer scene, `Geometry_FrustumEquivalence`, and a mutation run for each.
2. **The cell set differs from REYES's for reasons not foreseen**: a primitive whose hit parameter is not `sample()`'s domain (Q11 is one),
   or `stableId` differences between the dice and intersect creation paths.
   - Mitigation: `CellMap_RoundTrip_<kind>` and `CellSet_<kind>` in phases 1 and 2, before anything depends on them.
3. **Thread races** in the shared cache (#127 pattern).
   - Mitigation: one entry state machine, call_once for layouts, `CellShade_OncePerGrid` at `-t:4`, the determinism sweep; optionally the
     TSan tree (`OPENRENDER_TSAN=ON`, a separate build directory, JIT off) on `-L cellshading` if disk allows.
4. **The 057 EmitterMotion probes** (FR-017a): predicted to pass with K = 16 (worst margin 4.4 sd), but the realization is deterministic and
   could still land outside.
   - Mitigation: measured in phase 4 with the Option on; a failure is a finding.
5. **The line-up is larger than expected** (high-frequency shaders on raytrace at `PixelSamples >= 4x4` alias at rate 1).
   - Mitigation: classification and per-scene approval; the `shading rate` action (Q17).
6. **Memory at film resolution** (Q9).
7. **Merge conflicts with 035** on the token, option and declaration files.
   - Mitigation: the boundary in "Coordination", and a master sync before implement.
8. **Disk pressure** (Q20).
9. **The cost in motion frames** at low `PixelSamples` (about 1.9 times more shading at 3x3).
   - Mitigation: measured in phase 4; K is a constant the maintainer can lower (Q3).
10. **Serialization on displaced surfaces.** A displaced surface keeps no layout, so its first camera hit runs the whole recursive probe,
    with the displacement estimate at every node, inside one `call_once`, and every other thread hitting it waits. REYES spreads that work
    over buckets and threads. An undisplaced layout is built single-threaded on REYES too, so only displaced surfaces are exposed.
    - Mitigation: a large displaced ground plane joins the phase-4 cost measurement. If it serializes visibly, the lazy path-descent
      alternative of research R1 (probe only the ancestors of the hit's leaf; equivalent for displaced surfaces) replaces the full capture
      for them, with the maintainer's approval.
11. **REYES motion cost** (RQ3): grids of non-static frames are shaded 17 times. Render times of REYES motion scenes grow about 4 to 7 times
    (R16), and per-test timeouts may need raising (NQ10).
    - Mitigation: measured in phase 5, before the flip.
12. **The rasterizer change** (`stochasticQuad.h`'s moving macros) must leave every static-for-shading frame byte-identical, and it is
    written on top of the RQ1 fix.
    - Mitigation: the oracle with the Option on over every frame static for shading; the moving macros branch only on grids that carry a
      strata block.
13. **The static-for-shading test is conservative** (NQ1, NQ2). An unexpanded procedural or any moving object anywhere makes the whole frame
    pay the strata.
    - Mitigation: documented; measured on the suite (R16 lists which scenes are non-static).

## Project Structure

### Documentation (this feature)

```text
specs/054-shading-rate-all-hiders/
├── spec.md
├── plan.md                 # this file
├── research.md             # R1-R16
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── option.md
│   ├── cell-mapping.md
│   ├── cell-shading.md
│   ├── lineup.md
│   └── tests.md
├── tools/
│   └── predict_emittermotion.py   # research R7 (gen_scenes.py, oracle.py, lineup.py come with the tasks)
├── checklists/requirements.md
└── tasks.md                # next stage (/speckit-tasks)
```

### Source code (repository root)

```text
src/ri/geometry/cellMap.h, cellMap.cpp        # new: CCellLayout, CCellLeaf, CCellHit (FR-063)
src/ri/geometry/object.h                       # CSurface::hitParameters
src/ri/geometry/patches.{h,cpp}                # CBilinearPatch::hitParameters (Q11)
src/ri/geometry/geometryFrame.h                # frustum planes + inFrustum (Q18)
src/ri/hiders/cellShading.h, cellShading.cpp   # new: CCellShader, CCellDicer
src/ri/hiders/gridShading.cpp                  # new: CHider::shadeGridVertices, the grid-shade observer
src/ri/hiders/{hider.h,trace.cpp,reyes.{h,cpp},raytracer.{h,cpp}}
src/ri/state/{options.{h,cpp},frameParams.{h,cpp},declarations.cpp}
src/ri/render/{rendererContext.cpp,rendererDeclarations.cpp,rendererFrame.cpp,rendererShadingServices.cpp}
src/ri/parse/{ri.h,ri.cpp}  src/ri/output/ribOut.cpp  src/common/{riVocabulary.h,riTokens.cpp,stats.{h,cpp}}
tests/cellshading/                             # new: unit and render tests (label cellshading)
examples/rib/tests/cell-*.rib                  # new scenes (generated)
```

**Structure decision**: the existing domain directories. The mapping goes into Geometry because Transport (spec 042) must be able to reach
it. The cell cache and the capture dicer go into Hiders, because they drive shading and implement a Geometry interface.

## Complexity Tracking

No constitution violation to justify. One note: Q18 moves a frustum expression from the core into Geometry. It is a copy,
pinned by an equivalence test, and it retires a registered violation rather than adding one.
