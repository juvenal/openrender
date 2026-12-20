# Feature Specification: Hider Frame Value

**Feature Branch**: `063-hider-frame-value`
**Created**: 2026-12-20
**Status**: Draft (specify stage; three clarification markers and three further open questions for the clarify stage); starting tree `f35d5193` (master, 2026-12-20)
**Input**: GitHub issue #344 ("Spec 063: hider frame value, DB-011 part 1"; the whole body: summary, scope, resolves, acceptance, depends-on); issue #345 (spec 064, which takes what 063 leaves); `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` DB-011; constitution Principle VIII (`.specify/memory/constitution.md`); `CLAUDE.md` gotchas 26, 28, 35, 38, 39, 47, 50 and 56; spec 042 (`specs/042-direct-integrator`, merged after the issue was written, and edited the same hider files); the research note `docs-tools/research/architecture-revamp-remaining-specs.md` (2026-12-14), sections 3.1 to 3.5. Base: `master` at `f35d5193`, with specs 029, 030, 031, 041, 042 and 052 merged. Parallel work: spec 044 (RSL 2.0 structs and arrays, #83) and spec 067 (machine interface, #349); neither has a commit yet, so every overlap named below is inferred from their issue text.

## User Scenarios & Testing *(mandatory)*

### Measured starting point (2026-12-20, tree `f35d5193`; read from the source and the documents, nothing was built or rendered for this stage)

Every figure says which measure it is. They are different measures and must not be mixed.

| Figure | Value | Measure |
|---|---|---|
| DB-011 lines in `tests/architecture/allowlist.txt` | 142 (7 include, 135 link); no line carries a platform tag | the lines of the file; the per-platform edge count needs an archcheck run on a complete build and is not re-measured here |
| Hiders `CRenderer::`/`CRendererContext::` references, archcheck's counter | 503 references, 68 distinct members | a port of `tests/architecture/archcheck/metrics.cpp` (`stripCommentsAndLiterals` and `countCoreUsage`) run over every `.c .cc .cpp .h .hpp .y .l` file under `src/ri/hiders/`; archcheck itself was **not** run (it needs a complete build) |
| Same, raw text | 519 | `grep -o` of `CRenderer::name` and `CRendererContext::name`, comments and literals included |
| Hiders row of `tests/architecture/metrics-baseline.txt` | 488 references, 68 members | the file; its own comments say archcheck reported 497 on `bce0c8b8` (GitHub #289) |
| The issue's figures | 498 references (baseline 488), about 387 removable, 91 link lines, 1 include line | measured by the research note on `3a332e31` with a replica of archcheck's counter |

What moved since `3a332e31` (2026-12-14): the hiders gained **5 references** (503 against 498) in the commits that touched `src/ri/hiders` since then, which are spec 042's phases and `03352d2a`: `pixelXsamples` +1, `pixelYsamples` +1, `flags` +1, `clipMax` +2. They are all members the issue already lists, so the member list is unchanged and the link-line counts are unchanged; only the reference counts of clusters A (+3) and B (+2) grew. The older gap between the baseline (488) and archcheck's figure (497 at `bce0c8b8`) is not attributed yet: GitHub #289 item 2 asks for it, and the issue's acceptance asks for it "found and accounted for on the way".

The clusters of the issue, re-counted on `f35d5193` (references / DB-011 link lines; the per-member table is in "Member inventory" below):

| Cluster | Members | References | Link lines | Issue's figure |
|---|---|---|---|---|
| A, already in a frame value | 14 | 186 | 33 | 183 / 33 |
| B, raster window and per-frame limits | 16 | 138 | 34 | 136 / 34 |
| C, bucket grid | 8 | 55 | 17 | 55 / 17 |
| I, scene | 7 | 13 | 7 | 13 / 7 |
| **A + B + C + I** | **45** | **392** | **91** | 387 / 91 |
| `trace.cpp -> renderer.h` (include line, goes with the above) | | | 1 include | 1 |
| Left for spec 064 (D, E, F, G, H) | 23 | 111 | 44 | about 111 / 44 |
| `numExtraSamples`, cluster D, the issue's optional move | 1 | 35 | 3 | 35 / 3 |

After the clusters are all moved the allowlist would hold 44 link and 6 include lines (50 lines) and the Hiders metric 111 references in 9 files (`stochastic.cpp` 43, `raytracer.cpp` 28, `reyes.cpp` 22, `compositor.cpp` 5, `photon.cpp` 4, `stochasticQuad.h` 4, `stochasticPoint.h` 3, `zbuffer.cpp` 1, `pixelFilter.h` 1). Three findings below shrink what a pure substitution can reach; the figures that follow from the recommended answers are in the Success Criteria.

### Differences between the issue and the tree

- **D-1. `raytracingFlags` is written, not read.** Both hider references (`photon.cpp:77`, `raytracer.cpp:394`) are `CRenderer::raytracingFlags |= ATTRIBUTES_FLAGS_PRIMARY_VISIBLE`, in constructors. A substitution of reads cannot remove them. This is also why `CGeometryFrame` is installed after the constructors (gotcha 39). The substitutable figure is **390 references and 89 link lines**, not 392 and 91 (Q1 asks what happens to the two writes).
- **D-2. The scene members are not all final when the hiders are built.** `beginFrame()` runs at `RiWorldBegin` (`rendererContext.cpp:1189`) and the hiders are built in it; the world's objects arrive after, and `renderFrame()` (`RiWorldEnd`) takes the world bound (`CRenderer::worldBmin/worldBmax`, grown by `addObject`) and the light list (`allLights`, pushed to by every light statement) only at its start (`renderer.cpp:1173`). The issue asks for one value "installed before the hiders are constructed"; the world bound and the lights cannot be in it by value (Q3). `root`, `world`, `hierarchyMutex` and `numEmitPhotons` are set before the hiders are built (pointers or scalars).
- **D-3. `SHiderFrame` cannot be the value.** It is a stack local of `beginFrame()`, documented as valid only for the `create` call (`hiderAbi.h`, `renderer.cpp:864`). It can carry a pointer to the value. The rasterizer headers and `pixelFilter.h` read statics with no hider object at hand, and the photon hider's destructor still reads `CRenderer::world` in `endFrame()`, so the value must also outlive `create` (Q4).
- **D-4. `CHiderPeers` does not hold `numThreads`.** It holds `members` and `count` (`hiderPeers.h`). `numThreads` is in `CGeometryFrame` (installed late) and in `OrHiderCreateInfo`.
- **D-5. Two values exist for cluster A, and they are installed at different times.** `FrameParams` (installed before the hiders: `pixelXsamples` and `pixelYsamples` as `sampling.nx`/`ny`, `imagePlane`, `invImagePlane`, `dSampledx`, `dSampledy`, `projection`) and `CGeometryFrame` (installed after: `flags`, `pixelLeft`, `pixelTop`, `clipMin`, `numThreads`, `maxGridSize`, `raytracingFlags`, `imagePlane`, `projection`). A hider constructor reads `flags` (`CReyes`, `reyes.cpp:171, 200, 204`), which only the late value holds.
- **D-6. The generated header is produced by a pinned tool.** `stochasticPrimitives.h` is written by `src/precomp/precomp.cpp:398` (the literal `CRenderer::depthFilter`); its raw output is pinned by `Precomp_OutputUnchanged` against `tests/precomp/reference/stochasticPrimitives.raw.h`, and the tracked header is a reformatted copy. A change of that one reference changes the pinned output (Q5).
- **D-7. The registry tidy the issue asks for is mostly done.** The allowlist header already says 142, DB-011's Size line already says 142 (7 include, 135 link) and its Tracking line already names 063 and 064. What is stale is DB-011's Evidence ("489 ... a raw grep counts 573") and the metrics baseline (488 against 503 by archcheck's counter).
- **D-8. The byte oracle is spec-local.** `CLAUDE.md` says `tools/oracle.py`; there is no such file at the repository root. The oracle is `specs/042-direct-integrator/tools/oracle.py` (and the copies of specs 041, 052, 054, 058 and 060), with its records in `specs/<spec>/oracle/`; this spec copies and adapts the latest.
- **D-9. Spec 042 added a pattern to follow.** `attachCellShader` and the integrator attach "three pointers, no `CRenderer::` read" (spec 042 FR-051, R12): the frame's installed values reach the hiders without the hider naming the core.

### User Story 1 - Every render stays byte-identical (Priority: P1)

A user renders any scene on any hider, at any thread count, with `-P:N`, with deep-shadow output or a photon pass, and gets the same image, data files and hashes as on the starting tree. The change moves where a hider reads its per-frame values from; no value, expression or order of arithmetic changes.

**Why this priority**: the issue's first acceptance line, and the only reason a refactor of 387-odd read sites is safe. A moved read that changes a bit is a defect, never a tolerance.

**Independent Test**: the byte oracle (a copy of spec 042's `tools/oracle.py`, adapted) over the same scene set on the starting tree and on the finished tree, on macOS and on Linux, plus the everyday suite and the determinism sweep (`-L '^determinism-sweep$' -j2`) on both. The oracle's own set includes `-P:N`, TSM and photon scenes; each is named in the plan.

**Acceptance Scenarios**:

1. **Given** the oracle's record of the starting tree, **When** the finished tree renders the same scenes, **Then** every output file's hash is equal (zero differences) on both platforms.
2. **Given** the everyday suite and the determinism sweep, **When** they run on the finished tree, **Then** the failing set equals the starting tree's on each platform (the Linux everyday run keeps the one failure the starting tree already has, if it still has it), with no threshold widened and no test disabled.
3. **Given** the generated rasterizer switch (`stochasticPrimitives.h`), **When** the tree is built, **Then** the code it selects is the same set of grid variants as before (Q5 says how the one read in it changes).

---

### User Story 2 - The hiders read their per-frame values from a Hiders-owned frame value (Priority: P1)

A contributor reading `src/ri/hiders/` finds the per-frame values of clusters A, B, C and I (Q1 to Q3 say which members the finished spec covers) read from one immutable, Hiders-owned frame value, or from the existing frame values where those already hold the member, and no longer as `CRenderer::` statics. The allowlist lines of the moved members are deleted; no line is added.

**Why this priority**: it is the point of the spec (DB-011, the last open allowlist entry of Principle VIII, blocks spec 064 and spec 051: a hider loaded at run time cannot link the `CRenderer` statics).

**Independent Test**: `ctest --test-dir build -L architecture` on a complete build (`Architecture_DomainBoundaries`, whose stale-line check fails if a deleted edge is still present or a kept line is gone), and a text scan that no file under `src/ri/hiders/` names a moved member.

**Acceptance Scenarios**:

1. **Given** the finished tree, **When** archcheck runs, **Then** the DB-011 lines of every moved member are absent from `allowlist.txt`, no line was added, and `Architecture_DomainBoundaries` passes on both platforms.
2. **Given** the finished tree, **When** the Hiders metric is read, **Then** it equals archcheck's measured figure and `metrics-baseline.txt` is set to that figure (it falls by the references moved), with the old 488-to-503 drift stated in the baseline's comment.
3. **Given** a moved member, **When** a hider reads it, **Then** the read is a plain load of an immutable field at the same place the static was read, in the same expression shape.

---

### User Story 3 - The frame value is correct, early enough and long enough (Priority: P2)

The value exists when the first hider constructor runs, holds the same number as the core static for every member it carries, is never null (a program with none installed reads a defined default), and is still installed when the last hider is destroyed. A unit test shows each of these without a render.

**Why this priority**: a wrong or late value is silent (a zero where a bucket count was). The research found two ordering traps already (D-2, D-5) and gotcha 39 records a third.

**Independent Test**: a test modelled on `tests/unit/motion/test_frame_params_equal_core.cpp` (every field against the static of the same name after `beginFrame()`, on several scene shapes: a crop window, a changed bucket size, `PixelSamples` other than 1 1, a network server's single thread) and on `tests/geometry_contract/test_frame_default.cpp` (the default value).

**Acceptance Scenarios**:

1. **Given** a frame begun by `beginFrame()`, **When** the value is read, **Then** each carried field equals the core static of the same name, bit for bit for floats.
2. **Given** no frame, **When** the value is read, **Then** it is defined (all zero or the documented default) and the read never dereferences null.
3. **Given** the photon hider's destructor, which writes the photon maps with `CRenderer::world` at `endFrame()`, **When** it runs, **Then** the value is still installed; it is uninstalled after the last hider is destroyed, with `endFrameParams()`.
4. **Given** a hider built by a table's `create`, **When** its constructor reads any carried member, **Then** the member is final (`numSamples`, `depthFilter` and `flags` are last written in `beginDisplays()`, so the install is after it).

---

### User Story 4 - The registry, the baseline and the notes say what is true (Priority: P3)

The maintainer reads DB-011, the allowlist header, `metrics-baseline.txt` and the guide notes and finds the numbers of the finished tree, the spec's history entry, and a precise list of what spec 064 inherits.

**Why this priority**: the allowlist may only shrink and the registry is the audit trail; stale text already misled the issue (D-7).

**Independent Test**: `Architecture_DomainBoundaries` and the registry-document checks of `-L architecture`; the 064 hand-off list is compared with the allowlist lines that remain.

**Acceptance Scenarios**:

1. **Given** the finished tree, **When** DB-011 is read, **Then** its Size line and Evidence match the allowlist and archcheck, it has a History entry for spec 063 (date, lines deleted, metric before and after), and its Tracking line names 064 as the spec that resolves it.
2. **Given** the allowlist header, **When** its count is compared with the DB-011 lines, **Then** they agree.
3. **Given** the members and files that remain, **When** spec 064's author reads the hand-off, **Then** each remaining line is named with the cluster (D to H, and anything Q1 to Q3 leave) that owns it.

---

### Edge Cases

- **A constructor reads a member before the late value exists.** `CReyes` reads `flags` and `CStochastic` reads `pixelXsamples`, `bucketWidth` and `xSampleOffset` in constructors (`reyes.cpp:171, 200, 204`, `stochastic.cpp:86`); `CRaytracer`'s constructor reads `shootStep`, `numSamples`, `bucketWidth` and the filter size. The value must be installed first (FR-001).
- **A `-P:N` server.** `beginFrame()` forces `numThreads = 1` on a server (`renderer.cpp:771`) after the options are copied; the value takes the forced figure. The oracle covers `-P:N` renders.
- **A deep-shadow frame.** `beginDisplays()` sets `OPTIONS_FLAGS_DEEP_SHADOW_RENDERING` in `CRenderer::flags` (`rendererDisplay.cpp:799`) and may reset `depthFilter` to `DEPTH_MIN` (`:924`); the value is built after those writes, or the TSM maps and `directBucket` (spec 042) change.
- **A refused or aborted frame.** No hider is built (gotcha 38), but the value is installed and uninstalled on every path `endFrame()` passes, like `FrameParams`.
- **Pointer-valued members.** `root`, `world`, `allLights`, `hierarchyMutex` and `clipPlanes` are immutable as pointers; the objects they point to (the hierarchy, the light array, the mutex) are mutated by the core exactly as today. The value is not a copy of them.
- **Array members.** `opacityThreshold` and `zvisibilityThreshold` are three-float vectors; the value holds a copy of each, equal to the static after `beginFrame()`.
- **A hot loop.** `stochasticQuad.h`, `zbufferQuad.h`, `reyes.h` and the macros read `CRenderer::pixelXsamples`, `clipMax` and others per quad or per sample. The replacement is a plain load of a field of the installed value; it must not add a lock, a function call that cannot be inlined, or a local that changes the grouping of an expression (gotcha 26).
- **Tests that name the statics.** The test doubles `tests/unit/registry/hider_double.cpp` and `tests/lights/test_bound_emission_outside_shading.cpp` read `CRenderer::xBuckets` and `dispatchJob`; they are not hiders of the domain and the statics stay, so they keep compiling. The four white-box tests named in the research (`tests/direct/test_d20_grids.cpp`, `tests/unit/raster/test_raster_shaded_flags.cpp`, `tests/visual/test_depth_analytic.cpp`, `tests/shading_parity/test_state_services.cpp`) name no moved member, so none is expected to change (the plan re-checks).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001 (the value, early).** The renderer core MUST build one immutable per-frame value, owned by the Hiders domain, in `beginFrame()` after `beginDisplays()` (the last writer of `numSamples`, `depthFilter` and `flags`) and install it before the first hider is built, so a hider constructor can read it. The value MUST NOT include a renderer-core header and MUST NOT name `CRenderer`. How it is carried is Q4.
- **FR-002 (members).** The value, or the existing frame values where they already hold a member, MUST serve every member of clusters A, B, C and I that Q1 to Q3 leave in scope, as listed in "Member inventory". `numExtraSamples` (35 references, 3 link lines, cluster D) is in scope only if Q2 says so [NEEDS CLARIFICATION: Q2, recommended: yes, as the issue's optional move]. Each field MUST have the type of the static it replaces. `opacityThreshold` and `zvisibilityThreshold` are copied by value.
- **FR-003 (one source per member).** For a member that `FrameParams` or `CGeometryFrame` already holds (cluster A), the plan MUST state one source for the hiders. The value MUST NOT hold a second, differently timed copy that a hider could read by mistake (Q4).
- **FR-004 (read-only, lock-free).** The value MUST be immutable from its install until its uninstall, read without a lock, and a read inside a per-quad or per-sample loop MUST be a plain load of a field. A function or grid that reads a member more than once MAY keep the first load in a local only where the current code already does.
- **FR-005 (lifetime).** The value MUST stay installed until every hider is destroyed (the photon hider's destructor reads `world`), and be uninstalled with `endFrameParams()` on every path of `endFrame()`. With nothing installed a read MUST return a defined default and never dereference null (the contract of `geometryFrame()`).
- **FR-006 (substitution only).** Every moved read MUST keep its expression shape, operand order and precision (gotcha 26). No arithmetic, comparison, cast or loop bound changes; no value is hoisted, cached or recomputed in a way that changes a result. Where the current code reads a static twice in one expression, the new code reads the field twice.
- **FR-007 (writes).** The two writes of `CRenderer::raytracingFlags` (`photon.cpp:77`, `raytracer.cpp:394`) are not reads. They MUST be handled as Q1 resolves [NEEDS CLARIFICATION: Q1, recommended: leave the two lines for spec 064], and the answer MUST leave `CGeometryFrame::raytracingFlags` equal to what it is on the starting tree.
- **FR-008 (late values).** The world bound (`worldBmin`, `worldBmax`) and the light list (`allLights`) are not final when the hiders are built. They MUST be served as Q3 resolves [NEEDS CLARIFICATION: Q3, recommended: a second install at the start of `renderFrame()`, lights from `LightFrame` only if the photon maps are measured unchanged]. If the photon hider's lights come from `LightFrame` instead of `allLights`, a photon map MUST NOT change (the set differs: `LightFrame` holds lights bound since the previous frame ended and those active at `WorldBegin`, `allLights` every allocated light); this MUST be measured on the starting tree first, never assumed.
- **FR-009 (generated switch).** `stochasticPrimitives.h` MUST NOT be hand-edited. If its one `CRenderer::depthFilter` read is moved, the change MUST come from `precomp` and the pinned reference MUST be re-captured only as Q5 resolves, with the maintainer's approval of that one line.
- **FR-010 (allowlist and metric).** The DB-011 allowlist lines of every member whose last reference leaves an object MUST be deleted, together with the `trace.cpp -> renderer.h` include line if every `CRenderer` reference of `trace.cpp` is gone; no line may be added; `Architecture_DomainBoundaries` MUST pass with no stale line. `reyes.h` keeps its include (the three rasterizer sources get `renderer.h` through it; moving the include into them would add lines). `metrics-baseline.txt` MUST be set to archcheck's figure on the finished tree, and its comment MUST state the 15-reference gap between the old baseline (488) and the starting tree (503 by archcheck's counter), attributed as far as the replica run on the intermediate commits allows (#289).
- **FR-011 (boundaries).** The change MUST add no include or link edge outside the allowed-dependency table (Hiders may use Graphics State, Geometry, Shading, Display Outputs and Transport), no `friend`, and no mutable global shared across a boundary. The renderer core (the composition root) MAY include the value's header.
- **FR-012 (no step).** No `kRendererServicesVersion` step, no change of `OrHiderTable`, `OrHiderCreateInfo`, the integrator interface or any other versioned interface, no new RIB statement, option or token. `SHiderFrame` is internal; extending it is not an ABI step (hider ABI 2.0.0 stays).
- **FR-013 (identity).** Every image, data file, hash, photon map, irradiance cache, deep-shadow map and statistics-independent output MUST be byte-identical to the starting tree on macOS and Linux, including `-P:N` renders and at any thread count (User Story 1).
- **FR-014 (tests).** The spec MUST add (a) the field-equals-static test of User Story 3, (b) the default-value test, (c) a lifetime test (installed during hider destruction), (d) a scan that no file under `src/ri/hiders/` names a moved member (the scan is `ctest -L architecture`'s kind and takes a mutation run: a deliberately restored read must fail it), and (e) red/green evidence for each. No test is disabled and no threshold widened.
- **FR-015 (documents).** DB-011 gets the History entry, the corrected Evidence and Size lines; the allowlist header count is corrected; a note in `DEVNOTES_DETAILS/` (and a gotcha in `CLAUDE.md`) records the frame value, its install point, its lifetime and what it does not hold; `DEVNOTES.md` status is updated. A document check (the kind `Direct_DocPaths` is) MAY read the note against the header; if added it takes mutants.
- **FR-016 (hand-off).** The spec MUST record, per remaining allowlist line, the cluster (D to H, or a member Q1 to Q3 left) and file that spec 064 inherits, and MUST NOT design 064's host interface (work dispatch, commit, film layout, pixel filter, `-P:N`, deep-shadow output).
- **FR-017 (scope exclusions).** Open hider bugs (#279, #107, #367) and any defect found on the way are out of scope: they are filed or added to the bug queue, never fixed here, and a fix that lands on master meanwhile is merged in without being counted as this spec's.
- **FR-018 (no task depends on the merge).** No task in this spec depends on its merge; DB-011 stays Open (it resolves with spec 064); the PR body lists every issue the spec closes, including its own (#344) as `Closes #344`.

### Key Entities

- **Hider frame value**: the immutable per-frame record of the raster window, the per-frame limits, the bucket grid and the scene pointers a hider reads. Built by the renderer core in `beginFrame()`, owned by the Hiders domain, read lock-free.
- **Existing frame values**: `FrameParams` (Graphics State; installed before the hiders), `CGeometryFrame` (Geometry; installed after them), `CHiderPeers` (the frame's per-thread hiders), `LightFrame` (Shading; built at the start of `renderFrame()`), `SHiderFrame` (what `create` receives, valid for the call).
- **Allowlist line**: one known violating edge in `tests/architecture/allowlist.txt`; the list may only shrink. DB-011 holds 142 of them.
- **Cluster**: a group of `CRenderer` members given to exactly one step, named A to I in the research note; 063 takes A, B, C and I (and optionally part of D).

### Member inventory (references and DB-011 link lines on `f35d5193`)

Cluster, member, references in `src/ri/hiders/` by archcheck's counter, link lines in `allowlist.txt`, and for cluster A the frame value that already holds the member. Sums: A 186/33, B 138/34, C 55/17, I 13/7.

| Cluster | Member | Refs | Link lines | Already in |
|---|---|---|---|---|
| A | `pixelXsamples` | 37 | 4 | FrameParams (sampling.nx) |
| A | `pixelYsamples` | 37 | 4 | FrameParams (sampling.ny) |
| A | `imagePlane` | 15 | 2 | FrameParams, CGeometryFrame |
| A | `flags` | 15 | 4 | CGeometryFrame |
| A | `dSampledx` | 13 | 2 | FrameParams |
| A | `pixelLeft` | 13 | 2 | CGeometryFrame |
| A | `pixelTop` | 13 | 2 | CGeometryFrame |
| A | `dSampledy` | 11 | 2 | FrameParams |
| A | `invImagePlane` | 8 | 2 | FrameParams |
| A | `clipMin` | 7 | 3 | CGeometryFrame |
| A | `numThreads` | 6 | 1 | CGeometryFrame, OrHiderCreateInfo |
| A | `maxGridSize` | 5 | 2 | CGeometryFrame |
| A | `projection` | 4 | 1 | FrameParams, CGeometryFrame |
| A | `raytracingFlags` | 2 | 2 | CGeometryFrame (read side); the hiders WRITE it |
| B | `numSamples` | 32 | 3 | none |
| B | `xSampleOffset` | 21 | 4 | none |
| B | `ySampleOffset` | 21 | 4 | none |
| B | `opacityThreshold` | 18 | 3 | none |
| B | `clipMax` | 17 | 5 | none |
| B | `depthFilter` | 6 | 2 | none |
| B | `sampleClipRight` | 4 | 1 | none |
| B | `sampleClipBottom` | 4 | 1 | none |
| B | `zvisibilityThreshold` | 3 | 2 | none |
| B | `xPixels` | 2 | 2 | none |
| B | `yPixels` | 2 | 2 | none |
| B | `sampleClipLeft` | 2 | 1 | none |
| B | `sampleClipTop` | 2 | 1 | none |
| B | `maxRayDepth` | 2 | 1 | none |
| B | `shootStep` | 1 | 1 | none |
| B | `clipPlanes` | 1 | 1 | none |
| C | `xBuckets` | 14 | 3 | none |
| C | `bucketWidth` | 13 | 4 | none |
| C | `bucketHeight` | 13 | 4 | none |
| C | `yBuckets` | 9 | 2 | none |
| C | `invBucketSampleWidth` | 2 | 1 | none |
| C | `invBucketSampleHeight` | 2 | 1 | none |
| C | `xBucketsMinusOne` | 1 | 1 | none |
| C | `yBucketsMinusOne` | 1 | 1 | none |
| I | `root` | 3 | 1 | none |
| I | `hierarchyMutex` | 2 | 1 | none |
| I | `world` | 2 | 1 | none |
| I | `worldBmax` | 2 | 1 | none |
| I | `allLights` | 2 | 1 | none |
| I | `worldBmin` | 1 | 1 | none |
| I | `numEmitPhotons` | 1 | 1 | none |

## Success Criteria *(mandatory)*

### Measurable Outcomes

The counts below assume Q1 to Q3 take the recommended answers (the other readings are stated beside each). Every figure is re-measured by archcheck on the finished tree; the numbers here are the targets, derived from the table above.

- **SC-001**: Zero differing output bytes between the starting tree and the finished tree over the oracle's scene set, on macOS and on Linux, including `-P:N`, deep-shadow and photon scenes (FR-013). The count of scenes is the oracle's own (spec 042's record is the model; this spec records its own start tree before the first edit).
- **SC-002**: The everyday suite and the determinism sweep (`-L '^determinism-sweep$' -j2`) on both platforms have the starting tree's failing set and no other; no threshold widened, no test disabled, no reference re-captured except the one line Q5 may need, approved by the maintainer.
- **SC-003**: The DB-011 allowlist falls from 142 lines to **49** (43 link, 6 include) with the recommended answers (Q1 a, Q2 a, Q3 a): 89 link lines of A, B, C and I (the 91 less the two `raytracingFlags` lines), the 3 of `numExtraSamples` and the `trace.cpp` include line go, and none is added. If Q1 is solved as well the figure is 47 (41 link, 6 include); if Q2 and Q3 both stay with spec 064 it is 55 (49 link, 6 include).
- **SC-004**: The Hiders renderer-core metric, by archcheck's counter, falls from 503 to **78** with the recommended answers (390 references of A, B, C and I and 35 of `numExtraSamples` moved); to 76 if `raytracingFlags` also goes; to 113 if `numExtraSamples` stays. The old baseline of 488 is replaced by the measured figure and the drift is accounted for in the baseline's comment (#289).
- **SC-005**: With the recommended answers the files under `src/ri/hiders/` that still name `CRenderer::` are seven (`stochastic.cpp` 29, `raytracer.cpp` 28, `reyes.cpp` 9, `compositor.cpp` 5, `photon.cpp` 5, `zbuffer.cpp` 1, `pixelFilter.h` 1: 76 references of clusters D to H plus the 2 `raytracingFlags` writes of Q1 option a, 78 in all); `reyes.h`, `trace.cpp`, `stochasticQuad.h`, `stochasticPoint.h`, `zbufferQuad.h`, `zbufferPoint.h` and `stochasticPrimitives.h` name none (the last only if Q5 is a). That list is the hand-off of FR-016.
- **SC-006**: A frame value read costs no more than the static read it replaces: the gate scenes' render times on the starting and finished trees differ by no more than their run-to-run spread (Q6 fixes how the spread is measured and the bound; a hot loop that gets slower is a defect, not a trade).
- **SC-007**: Every carried field equals its static after `beginFrame()` (User Story 3, scenario 1) on every scene shape the test lists; the lifetime and default tests pass; each new test shows red on a deliberately broken change and green on the fix, and the scan of FR-014 (d) fails on a restored read.
- **SC-008**: `ctest --test-dir build -L architecture` is green on both platforms and DB-011's text, the allowlist header and the baseline agree with archcheck's output.

## Assumptions

- **A1.** "Immutable" means the fields of the value do not change between install and uninstall. Pointer-valued members are immutable as pointers; the objects they point to are the core's and change as they do today.
- **A2.** Cluster A members that `FrameParams` or `CGeometryFrame` already hold are served from there where the existing value is installed at the time of the read; the issue's wording ("or from the existing frame values") says so. Whether a late-installed member (`flags`) is moved earlier or copied into the new value is Q4.
- **A3.** The value is read through the hider frame carried by `SHiderFrame` where a hider object is at hand, and through a process-wide installed value (the pattern of `frameParams()` and `geometryFrame()`) where none is, as in the rasterizer headers. Which of the two is the primary carrier is Q4; the immutable-global pattern is already accepted by the repository for the two existing frame values.
- **A4.** The scene's `CRenderer` statics stay in the core and keep their names: the core, the data viewer, the display code and the tests still read them. Only the hiders stop. No `CRenderer` member is deleted by this spec.
- **A5.** Spec 064 (#345) takes clusters D to H (work dispatch, commit, film layout, pixel filter, `-P:N` send, deep-shadow output) and removes the last `#include "renderer.h"` lines; nothing here pre-empts its host interface.
- **A6.** The renderer builds and tests run through `~/.claude/bin/cpujob`; no phase runs the everyday suite locally (the project rules: CI validates each phase). The three end-of-converge runs (nightly-only tests, determinism sweep, byte oracle) are local, on macOS and Linux.
- **A7.** The Python replica of archcheck's counter used for the figures above is a measuring aid, not a project file; the plan's baseline task runs archcheck on a complete build and replaces every figure here with its output.

## Overlaps with the parallel specs (inferred from their issues; neither has a commit yet)

- **Spec 067 (machine interface, #349)** adds three read-only hooks to the renderer core: a diagnostic sink, a progress callback and a capability query, and reads `hiderRegistry()`. Likely shared files: `src/ri/render/renderer.cpp` (063 edits `beginFrame()` and `endFrame()`; 067 the end-of-frame statistics near `:1058` and, through the frame, the capability query), `src/ri/render/renderer.h` (a new static or declaration in each), `src/ri/render/rendererDisplay.cpp` (067's progress counter is in `CRenderer::commit`; 063 does not edit it but reads `numSamples`/`flags` there only), `src/ri/hiders/hiderRegistry.h` (067 reads it, 063 does not change it), and the documents `CLAUDE.md`, `DEVNOTES.md`, `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` (067 adds no allowlist line, so only text conflicts are expected). `tests/architecture/metrics-baseline.txt` can conflict if 067 changes the TOTAL row (it adds core references that Consumers use, not Hiders).
- **Spec 044 (RSL 2.0 structs and arrays, #83)** works in `src/libshader/compiler/`, `src/libshader/shading/` and the shader tests; no file under `src/ri/hiders/` or `src/ri/render/` is expected. Shared files are the documents above, `tests/CMakeLists.txt` and `tests/architecture/allowlist.txt` (044 adds no line, so a merge conflict there is textual only).
- **Files only 063 edits**: every `.cpp` and `.h` under `src/ri/hiders/` that names a moved member (`reyes.cpp`, `reyes.h`, `stochastic.cpp`, `stochasticQuad.h`, `stochasticPoint.h`, `zbuffer.cpp`, `zbufferQuad.h`, `zbufferPoint.h`, `raytracer.cpp`, `photon.cpp`, `trace.cpp`, `compositor.cpp`), `src/precomp/precomp.cpp` (Q5), the new header of the value, `src/ri/render/rendererFrame.{h,cpp}` (its install), and `tests/architecture/allowlist.txt`, `metrics-baseline.txt`.
- **Merge order**: spec 063 has no dependency on 044 or 067; whichever merges second merges master first (`master-gate` requires an up-to-date branch).

## Out of Scope

- Clusters D, E, F, G and H (the film's channel layout, the pixel filter, work dispatch and commit, the `-P:N` send, deep-shadow output) and the removal of the last `#include "renderer.h"` lines: spec 064 (#345). `numExtraSamples` is the one cluster D member whose move is open (Q2).
- `rendererStatics.cpp` leaving `tests/architecture/ribvector-core-residual.txt` (spec 064).
- Open hider bugs (#279, #107, #367) and any defect found on the way (FR-017).
- Any change to a `CRenderer` static's definition, to the options, to RIB or to a plug-in interface (FR-012).
- A performance improvement. The spec only forbids a regression (SC-006).

## Open Questions (for the clarify stage; each with options and a recommendation)

Three are marked in the requirements (Q1 in FR-007, Q2 in FR-002, Q3 in FR-008); the other three are unmarked because the recommended answer is a safe default the requirements already assume.

- **Q1. What happens to the two writes of `CRenderer::raytracingFlags`?** (Marked.) The photon and raytrace constructors OR `ATTRIBUTES_FLAGS_PRIMARY_VISIBLE` into it; `beginGeometryFrame()` copies it after the constructors. Options: **(a)** leave the two lines (2 references, 2 link lines) for spec 064 and keep `CGeometryFrame`'s late install as it is; **(b)** the hider declares the flag in its table or traits and the core ORs it in before `beginGeometryFrame()` (removes the writes; touches a table or the capability vocabulary, so it risks a hider ABI step, which the issue forbids); **(c)** a mutable slot in the value (breaks "immutable"). Recommendation: **(a)**; it keeps the byte-identical, no-ABI promises and costs 2 of 392 references.
- **Q2. Is `numExtraSamples` (35 references, 3 link lines, cluster D) in 063?** (Marked.) It is a per-frame scalar like `numSamples`; moving it keeps spec 064 out of the rasterizer headers (`stochasticQuad.h`, `stochasticPoint.h` hold 7 of its references and nothing else of the rest of D). Options: **(a)** move it in 063; **(b)** leave it for 064 with the rest of D. Recommendation: **(a)**: the issue offers it, it is the same substitution, and 064's host interface then starts from 76 references and 41 link lines instead of 111 and 44.
- **Q3. How are the late values served: the world bound (`worldBmin`, `worldBmax`, 3 references, 2 link lines) and the light list (`allLights`, 2 references, 1 link line)?** (Marked.) They are final only at the start of `renderFrame()`. Options: **(a)** a second install at the start of `renderFrame()` (the pattern of `installFrameShadingTime()` and `lightFrameBuild()`, which already run there, on the main thread, before any render thread), with the lights taken from `LightFrame` if a measurement on the starting tree shows the photon maps unchanged, else from a list the value carries; **(b)** the value holds pointers to the core's own storage (not immutable by content, but Hiders-owned and `CRenderer`-free); **(c)** leave the three members for 064. Recommendation: **(a)**, with the `LightFrame` measurement first, as the issue says; `root`, `world`, `hierarchyMutex` and `numEmitPhotons` are early and are not part of this question.
- **Q4. What carries the value, and where is it installed?** `SHiderFrame` is a `create`-call stack local (D-3); the rasterizer headers have no hider at hand; `CGeometryFrame` is installed after the constructors, and `flags` is in it only. Options: **(a)** a process-wide immutable value with an install function and a never-null accessor, like `frameParams()`, plus a pointer to it in `SHiderFrame` for the constructors, built in `beginFrame()` after `beginDisplays()` and uninstalled with `endFrameParams()`; the members already in `FrameParams` are read from it, the rest are in the new value (which then also holds a copy of `flags`, `pixelLeft`, `pixelTop`, `clipMin`, `numThreads` and `maxGridSize`, so no hider reads `CGeometryFrame` in a constructor); **(b)** the same, but `CGeometryFrame` is installed before the constructors and only `raytracingFlags` stays late (conflicts with Q1 option a unless the write is handled); **(c)** extend `FrameParams` (Graphics State), which breaks the Principle VIII ownership the issue asks for ("Hiders-owned"). Recommendation: **(a)**. A copy is a duplicate source (FR-003), so the plan states for each member which one the hiders read and a test (User Story 3) checks the copies equal the statics.
- **Q5. How is the one generated read (`stochasticPrimitives.h`: `CRenderer::depthFilter == DEPTH_MID`) handled?** `precomp` writes it and its output is pinned. Options: **(a)** change `precomp.cpp:398` to emit the new read, regenerate the header, and re-capture the one line of `tests/precomp/reference/stochasticPrimitives.raw.h` with the maintainer's approval (`OR038_RECAPTURE`; the reference is a text file, not an image); **(b)** leave that read (1 reference, 1 link line of `stochastic.cpp` stays) and let spec 064 or a later spec change the generator; **(c)** hand-edit the header (forbidden by gotcha 47's rule that it is regenerated; it would also make the tracked file differ from the tool's output). Recommendation: **(a)**: it is one line, it is the tool's own output, and the oracle shows no image change; never (c).
- **Q6. What is the performance bound (SC-006) and how is it measured?** Options: **(a)** at `-t:1` and `-t:4`, three runs each of the oracle's slowest hider scenes, median within the starting tree's own run-to-run spread; **(b)** a fixed percentage; **(c)** no measurement. Recommendation: **(a)**: no percentage is invented, the spread is measured on the starting tree (the method of spec 054's `perf-phase5.md`), and a deliberate slowdown (an out-of-line accessor in a hot loop) must show red.
