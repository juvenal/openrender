# Feature Specification: Hider Host Interface (work, film and outputs)

**Feature Branch**: `064-hider-host-interface`
**Created**: 2026-12-28
**Status**: Clarified 2026-12-28 and 2026-12-29 (Q1 to Q6 answered as recommended; the plan's Q7 and Q8 approved 2026-12-29; no open question)
**Input**: GitHub issue #345 ("Spec 064: hider host interface for work, film and outputs; DB-011 resolved", the whole body: summary, scope, resolves, acceptance, depends-on); the research note `docs-tools/research/architecture-revamp-remaining-specs.md` (2026-12-14), sections 3.2 to 3.4 and 5; what spec 063 left (`CLAUDE.md` gotcha 58, `DEVNOTES_DETAILS/HIDER_FRAME.md` "The hand-off to spec 064", `specs/063-hider-frame-value/contracts/allowlist-and-handoff.md`); spec 042's host and film services (`OrTransportServices`, `OrTransportFilm`, `src/ri/transport/film.h`, gotcha 56 "Hand-off", `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md` section 13); DB-011 in `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`; `tests/architecture/allowlist.txt` and `ribvector-core-residual.txt`; constitution Principle VIII. Base: `master` at `fb1dc405`, with specs 029 to 031, 041, 042, 044, 052, 063 and 067 merged. Parallel work: spec 045 (#84, RSL 2.0 class shaders) and spec 073 (#476, binary RIB); neither has a spec directory yet, so every overlap named below is read from their issues.

## Clarifications

### Session 2026-12-28

The maintainer accepted the recommendation of each of the five questions of the specify stage, and of the three smaller points inside Q3 to Q5 (the third is the reading of the issue's third acceptance line).

- Q1: Where does the film part live? -> A: follow spec 042's hand-off. The channel layout, the pixel filter and the deep-output writer are appended to `OrTransportFilm` (integrator interface 2.2.0, additive). The work unit, the bucket commit with the `-P:N` send and the statement of ray flags are a Hiders-owned host, internal until spec 051. (So the bucket commit is **not** a member of `OrTransportFilm`: 042's hand-off listed "a commit" there; that sentence is amended, FR-018.)
- Q2: The residual list and #289? -> A: the bug-fix session lands GitHub #289 item 1 first. Spec 064 then removes the `rendererStatics.cpp` row together with the by-value fixes in `dataLoad.cpp` and `photonMap.h`. If #289 has not landed when the plan's last phase starts, 064 removes only the three reasons it owns (the cell of the row) and says so.
- Q3: Which hiders does the double drive? -> A: all four built-in hiders (reyes, zbuffer, raytrace, photon).
- Q4: The deep-shadow tile? -> A: begin and end tile. Begin takes the lock and returns the file position; the hider computes into a buffer; end writes it, records the index entry and releases the lock. The lock window, the tile order and every success-path byte are unchanged; a failed write is one `CODE_SYSTEM` error, no index entry and the lock released (refined by Q7 below).
- Q5: The three work-unit test doubles? -> A: each is edited to the new work unit, mechanically, and shown to the maintainer before it is written; no expectation or threshold changes.
- Q7 (plan stage): What does a failed deep-shadow write do once the tile is buffered? -> A: one `CODE_SYSTEM` error, no index entry for the tile and the lock released (today's behaviour of the dummy-pixel writes); the success path writes the same bytes. Today's per-sample failures report and carry on and still record the entry, so "a failed write behaves as today" was not one behaviour; the single end-of-tile failure is the accepted reading. (Approved 2026-12-29.)
- Q8 (plan stage): May `tests/preview/test_data_world_init.cpp` and `tests/preview/test_dataview_chunking.cpp` be edited for `CPhotonMap`'s new constructor and `write(NULL)`? -> A: yes; each edit is shown to the maintainer before it is written and no expectation changes. (Approved 2026-12-29.)
- Q6: Who may call the film table's deep-output writer? -> A: the hider's film only. The layout and the filter are filled in every film; the deep-output writer is filled only in the film the host gives a hider and is NULL in the film passed to `render`; the header and the guide say so; a later spec (050) can fill it for integrators as a MINOR step. (Answered 2026-12-29.)
- Reading of the issue's third acceptance line -> A: "a test double drives a hider with no renderer core" means no `CRenderer` is reached at run time (its statics poisoned) plus a link-level check that the hider objects have no undefined `CRenderer` symbol; a core-free link of the hiders waits for spec 065.

Also from the maintainer: spec 073 adds a `rib` object to the capability report, gathered in `src/ri/render/capabilities.cpp`. That file already reports the integrator interface version (`OR_INTEGRATOR_ABI_VERSION`, line 187), so a 2.2.0 step changes what `orender --capabilities` prints; if spec 064 edits the file, the plan says so (Overlaps).

### Session 2026-12-30 (analyze)

The maintainer applied every finding of the analyze stage as recommended and decided the two questions it raised.

- Analyze Q-A: Which statics does the no-core test poison, and when? -> A: the test grows with the phases. Phase 2 poisons only the work, send and ray-flag statics (clusters F, G and W); phases 3, 4 and 5 add D (layout), E (filter) and H (deep-shadow), and each extends the `_Drives_*` programs to read the double's film; phase 6 finalises it with all 23. (A test that poisoned all 23 in phase 2 could not go green: the film does not exist yet.) US3 and SC-004 say so.
- Analyze Q-B: Is US3 scenario 4 (a layout and a filter from the double give the oracle's result) a new test? -> A: no, it is covered by the byte-oracle scenes that render those layouts and filters (tasks T077 and T098); the spec says so. Only the deep-shadow tile through the stochastic hider gets a new test, `HiderHost_Drives_reyes_deep` in phase 5.
- Process: the version marker (`OPENRENDER_VERSION_PRERELEASE`) set in the converge task is recomputed whenever master moves (spec 073's marker task and every other merge).

Checked against the source on 2026-12-28: nothing in the answers conflicts with the text below except the amended 042 sentence above and the placement of the commit (Hiders' host, not the film table), which the requirements now state.

## User Scenarios & Testing *(mandatory)*

### Measured starting point (2026-12-28, tree `fb1dc405`; read from the source and the documents, nothing was built or rendered for this stage)

Every figure says which measure it is. They are different measures and must not be mixed.

| Figure | Value | Measure |
|---|---|---|
| DB-011 lines in `tests/architecture/allowlist.txt` | 49 (6 include, 43 link) | the lines of the file; equals `HIDER_FRAME.md` and DB-011's Size line |
| Hiders `CRenderer::` references, archcheck's counter | 78 references, 23 members, in 7 files | a port of `tests/architecture/archcheck/metrics.cpp` (comments and literals stripped, `CRenderer::` or `CRendererContext::` and an identifier) over `src/ri/hiders/`; equals the Hiders row of `metrics-baseline.txt`; archcheck itself was not run (it needs a build) |
| Files that include `renderer.h` | 6: `compositor.cpp`, `occlusion.cpp`, `photon.cpp`, `pixelFilter.h`, `raytracer.cpp`, `reyes.h` | the allowlist's include lines; `reyes.h` also supplies the header to `reyes.cpp`, `stochastic.cpp` and `zbuffer.cpp` |
| `ribvector-core-residual.txt` | 4 rows: `rendererFileSearch.cpp`, `rendererNetwork.cpp`, `rendererMutexes.cpp`, `rendererStatics.cpp` | the file |

The 78 references and 43 link lines, by cluster (references / link lines; the clusters are `HIDER_FRAME.md`'s). "Where read" is the hot-path column that FR-014 uses:

| Cluster | Members (references) | Refs | Lines | Where it is read |
|---|---|---|---|---|
| D, the film's channel layout | `nonCompChannelOrder` 7, `sampleDefaults` 6, `numExtraNonCompChannels` 5, `numExtraCompChannels` 2, `compChannelOrder` 2, `numExtraChannels` 2, `sampleOrder` 2 | 26 | 17 | `stochastic.cpp` per fragment (the `sampleDefaults` copy) and per pixel; `raytracer.cpp` per hit and per bucket; `compositor.cpp` per pixel; `reyes.cpp` once per bucket |
| E, the pixel filter | `pixelFilterWidth` 5, `pixelFilterHeight` 5, `pixelFilter` 3, `pixelFilterKernel` 3, `pixelFilterMode` 2, `FILTER_MODE_PRECOMPUTED` 2 (a constant, no link line) | 20 | 11 | `stochastic.cpp`, `zbuffer.cpp` and `raytracer.cpp` per sample (the kernel lookup and the continuous filter call); `raytracer.cpp` constructor |
| F, work and commit | `CJob` 9 (a type, no link line), `dispatchJob` 3, `commit` 2 | 14 | 5 | once per bucket or photon bundle |
| G, the `-P:N` send | `netClient` 2, `sendBucketDataChannels` 2 | 4 | 4 | once per bucket, right after the commit |
| H, deep-shadow output | `deepShadowFile` 5, `deepShadowMutex` 4, `deepShadowIndex` 2, `tsmThreshold` 1 | 12 | 4 | `stochastic.cpp`: per pixel (the file and the threshold go to `startSample`) and per tile (the writer) |
| W, writes | `raytracingFlags` 2 | 2 | 2 | the constructors of `CPhotonHider` and `CRaytracer` |
| **Total** | 23 members | **78** | **43** | |

The 6 include lines are the rest of the 49. The sums check against `HIDER_FRAME.md` and the metric (78, 23, 43, 6).

### Differences between the issue and the tree

The issue was written on 2026-12-14. These are the places where the tree on 2026-12-28 differs from it (spec 063 and the 042 hand-off moved things).

- **D-1. The size is 78 references and 49 lines, not "about 111 references and 44 link lines".** Spec 063 took clusters A, B, C and I and `numExtraSamples`; the two writes of `raytracingFlags` (W) were left to this spec (063 Q1). The clusters F, G, D, E and H of the issue are unchanged in membership.
- **D-2. The film is not "the same film service" yet; it is two things that share a name.** Spec 042's `OrTransportFilm` (`film.h`) holds one member, `writeSamples`: a staging buffer of colour and opacity per visibility sample, written by an integrator. The film the hiders read is the display setup's channel layout and the framebuffer commit. The two meet already in one place: `attachFrameTransport()` (`rendererTransport.cpp`, lines 201 to 206) reads `numExtraSamples`, `compChannelOrder` and `nonCompChannelOrder` from the `CRenderer` statics to fill `OrIntegratorFrame`'s film layout (`numExtraSamples`, `ciChannelOffset`). Spec 042 recorded that spec 064 appends to `OrTransportFilm` "a commit, a layout query and the filter" as a later MINOR step (`DIRECT_INTEGRATOR.md` section 13, `film.h`'s header). The issue says "Hiders-owned host interface" and also "the same film service the integrators use". Settled by Q1 (Clarifications): the layout, the filter and the deep-output writer go to `OrTransportFilm`; the commit stays in the Hiders' host.
- **D-3. Two of the issue's targets are not under this spec alone.** `ribvector-core-residual.txt` holds three more rows that spec 064 does not own (`rendererFileSearch.cpp`, `rendererNetwork.cpp`, `rendererMutexes.cpp`, GitHub #289 item 1, which has landed on master as PR #498 since this paragraph was written; it kept `rendererStatics.cpp` listed). `rendererStatics.cpp` is a Core file that defines the statics those three read (`netFileMappings`, `temporaryPath`), so it cannot leave the list before they do. The issue's "the residual list is empty" therefore depends on #289; settled by Q2 (the bug-fix session lands #289 item 1 first).
- **D-4. `NETWORK_BUCKET` and `NETWORK_PHOTON_BUNDLE` are never produced.** The work unit `CRenderer::CJob` lists five types; the core makes `BUCKET`, `PHOTON_BUNDLE` and `TERMINATE` only, and the three hider loops handle only those. The `-P:N` receive (`dispatchReyes` reading `netClient`) is Core-side and stays as it is.
- **D-5. `commit` already ends the `-P:N` case itself.** With a client, `CRenderer::commit` sends the pixels to the client and returns; the hider then calls `sendBucketDataChannels(x, y)` as a separate step (`reyes.cpp:567`, `raytracer.cpp:499`), with nothing between the two calls, and the commit's network lock is released before it. `sendBucketDataChannels` takes no lock of its own. Moving the second call into the commit keeps the wire sequence if the pixel send still ends (and releases `networkMutex`) before the channel send begins.
- **D-6. The deep-shadow tile is written under the core's mutex while it is computed.** `CStochastic::deepShadowCompute()` takes `deepShadowMutex`, notes `ftell`, computes the filter weights and writes float arrays to `deepShadowFile` through `writeFloat32Array`, and ends by writing two index entries; two error paths unlock and return with a partly written tile and no index entry (`stochastic.cpp:1317-1415`). The file and the threshold are also read once per pixel by `filterSamples()` (`startSample`, line 1217). The tile positions in the file follow the order the threads take the mutex; the oracle leaves `tsm-mixed.rib` out at `-t:4` (GitHub #413).
- **D-7. The hider table is still internal.** `OrHiderTable` is 2.0.0, internal until spec 051 (`hiderAbi.h`); `SHiderFrame` (`hiderAbi.hpp`) is a C++ struct the core builds on the stack for `create` and that already carries a pointer to spec 063's value. Nothing a hider reads from the host has a public contract yet.
- **D-8. Three existing test doubles name the work unit.** `tests/unit/registry/hider_double.cpp`, `tests/unit/hider_frame/frame_double.cpp` and `tests/lights/test_bound_emission_outside_shading.cpp` call `CRenderer::dispatchJob` and `CRenderer::CJob`; `tests/cellshading/test_cell_shading.cpp` reads `CRenderer::numExtraChannels` and `sampleOrder` (statics, which stay, so it is unaffected). Settled by Q5.
- **D-9. The shared oracle exists.** `tools/oracle.py` is at the repository root now (the research note and spec 063 predate it); a new spec keeps its records in `specs/064-hider-host-interface/oracle/` and its own `tools/scenes-{t4,p2,slow}.txt`.

### User Story 1 - Every render stays byte-identical, and no slower (Priority: P1)

A user renders any scene on any hider, at any thread count, with `-P:N`, with deep-shadow output, with AOVs and a custom pixel filter, or runs a photon pass, and gets the same image, data files and hashes as on the starting tree, in the same time. Where the hiders get their work, their film layout and their filter from changes; no value, expression or order of arithmetic does.

**Why this priority**: the first acceptance line of the issue, and the only reason a refactor of 78 read sites, several of them in the per-sample loops, is safe. A moved read that changes a bit is a defect, never a tolerance. A slower raster loop is a regression a user sees.

**Independent Test**: the shared byte oracle (`tools/oracle.py --spec specs/064-hider-host-interface`) over the same scenes on the starting tree and on the finished tree, at `-t:1`, `-t:4` and `-P:2`, with the deep-shadow scenes and the AOV, filter and photon scenes among them, on macOS and Linux; the everyday suite, the determinism sweep and the tests of `nightly-only.txt` at the end; and the timing gate of spec 063 (`specs/063-hider-frame-value/tools/timing.py`, adapted) on an idle machine.

**Acceptance Scenarios**:

1. **Given** the oracle's record of the starting tree, **When** the finished tree renders the same scenes, **Then** every output file's hash is equal (zero differences) on both platforms, including the `-P:2` renders and the deep-shadow maps.
2. **Given** the everyday suite, the determinism sweep and the nightly-only tests, **When** they run on the finished tree, **Then** the failing set equals the starting tree's on each platform, with no threshold widened and no test disabled.
3. **Given** the timing scenes of the gate (the slowest scene of each hider and the filter, AOV and deep-shadow scenes), **When** the finished tree is timed alternately with the starting tree at `-t:1` and `-t:4`, **Then** its median lies within the starting tree's own run-to-run spread.

---

### User Story 2 - The hiders reach the renderer only through a host interface (Priority: P1)

A contributor reading `src/ri/hiders/` finds no `CRenderer::` name and no include of `renderer.h`. A hider asks its host for the next unit of work, hands the finished bucket to the host to commit, reads the film layout and the pixel filter as per-frame values the host supplied, and hands a finished deep-shadow tile to the host; whether a `-P:N` client is attached is the host's business. The 49 allowlist lines are deleted, none added, and DB-011 moves to Resolved.

**Why this priority**: it is the point of the spec. DB-011 is the last open allowlist entry of Principle VIII, and spec 051 (hiders loaded at run time) cannot load a hider that links `CRenderer` symbols.

**Independent Test**: `ctest --test-dir build -L architecture` on a complete build (`Architecture_DomainBoundaries`, whose stale-line check fails if a deleted edge is still present), a text scan of `src/ri/hiders/` for the 23 moved names and for `renderer.h`, and a symbol check that the built hider objects have no undefined `CRenderer` symbol.

**Acceptance Scenarios**:

1. **Given** the finished tree, **When** archcheck runs, **Then** `allowlist.txt` holds no line, no line was added, `Architecture_DomainBoundaries` passes on both platforms, and every row of `metrics-baseline.txt` is 0 (Hiders from 78 references and 23 members).
2. **Given** the finished tree, **When** the hider object files are read, **Then** none has an undefined symbol of `CRenderer`, and no file of `src/ri/hiders/` includes `renderer.h` (`pixelFilter.h` and `reyes.h` are among the files that did).
3. **Given** a moved member, **When** a hider reads it, **Then** the read is a plain load of an immutable per-frame field in the same expression shape as before, bound once per bucket, grid or function where the static was read once there (gotchas 26 and 58).
4. **Given** DB-011, **When** the registry is read, **Then** the entry is in the Resolved section with spec 064 and the date, its history names the lines deleted, and the "Open" section holds DB-018, DB-023 and DB-024 only.

---

### User Story 3 - A host double drives a hider with no renderer core (Priority: P2)

A contract test program implements the host interface with a double (a scripted work list, a recording commit, a fixed film layout and filter, an in-memory tile sink) and drives the built-in hiders over a tiny scene with no display setup and no files, the way spec 031's Geometry contract programs drive Geometry with a dicer and a host double. A hider that reaches for a core service the interface does not offer reads a poisoned static and the program fails.

**Why this priority**: it is the issue's third acceptance line and the proof that DB-011 is gone in substance, not only in the allowlist. It is also what spec 051 needs: a hider that a module can supply.

**Independent Test**: a new label (named in the plan) whose programs assert what the double saw (the jobs asked for, the commits with their rectangles and pixels, the tile writes) while the `CRenderer` statics of the clusters moved so far hold a poison value (the set grows with the phases, 2026-12-30: phase 2 poisons the work, send and ray-flag statics, phases 3, 4 and 5 add the layout, the filter and the deep-shadow statics, and from phase 6 all 23 are poisoned) (null arrays, a zero filter width, a null file) that the hider would trip on if it read it. **What can be proved before spec 065:** the hiders are compiled inside `ribRender_obj` with the core (DB-023), and spec 031's Geometry programs could link a core-free `ribVector` only because Geometry had its own library; a hider has none. So the programs link `ribRender` and prove "no `CRenderer` reached at run time" (the poison) and, separately, "none referenced at link level" (the symbol check of SC-003 on the hider objects). A core-free link of the hiders is spec 065's.

**Acceptance Scenarios**:

1. **Given** a double that hands out three buckets and then terminate, **When** a camera hider runs its loop, **Then** the double sees three commits, each with the rectangle and the pixels of its bucket, and the hider returns.
2. **Given** a double that hands out photon bundles, **When** the photon hider runs its loop, **Then** it asks for work until terminate and writes nothing the double did not offer.
3. **Given** a double that reports a deep-shadow frame, **When** the stochastic hider runs a bucket, **Then** the double receives one begin-tile and one end-tile call per tile with the tile's buffer, and a double whose end-tile refuses makes the hider report one `CODE_SYSTEM` error for that tile, record no index entry and return cleanly (Q7). This is the one new test that goes through the stochastic hider's deep-shadow path (`HiderHost_Drives_reyes_deep`).
4. **Given** a double with a film layout (extra channels in and out of the composite) and a continuous filter, **When** a hider composites a pixel, **Then** the result equals the one the oracle's scene gives for the same layout and filter. This scenario is covered by the byte-oracle scenes that render those layouts and filters on the finished tree (tasks T077 and T098, phases 3 and 4); the double's own test reads the layout and the filter from the double's film and asserts the hider used them, not a pixel value (2026-12-30).

---

### User Story 4 - One film description for hiders and integrators (Priority: P2)

A developer of an integrator (spec 050's path tracer, spec 062) and a developer of a hider read the same description of the frame's film: the channel layout and the filter. The core builds it once from the display setup and the pixel-filter options; `OrIntegratorFrame`'s film layout (spec 042) and the hiders' reads come from that one source, not from two readings of the same statics.

**Why this priority**: the issue's "the same film service the integrators use" and the research note's one-design argument. It lets spec 050 build its film path on the host and not on `CRenderer`.

**Independent Test**: a test that the layout the integrator frame carries equals the layout a hider reads, for several channel configurations (no AOVs, composited and non-composited AOVs, a `Ci`-fed colour channel, a matte-mode channel); and `PluginAbi_DocPaths` and the integrator guide agreeing on the version (if Q1 steps it).

**Acceptance Scenarios**:

1. **Given** a frame with a `Ci` AOV in a composited channel and another outside the composite, **When** the integrator frame and the host's film layout are read, **Then** their channel offsets agree.
2. **Given** `rendererTransport.cpp`, **When** it fills the integrator frame, **Then** it reads no film-layout static of its own.
3. **Given** the interface version history (the 2.2.0 step of Q1), **When** the table is read, **Then** the new members are in the history, a 2.1.0 writer still works (the table's `structSize` rule), and `DIRECT_INTEGRATOR.md` section 13 and `film.h`'s header describe what was done.

---

### Edge Cases

- **A constructor reads the host's data.** `CRaytracer`'s constructor reads `numExtraChannels` and the filter width and height; `CPhotonHider`'s constructor writes `raytracingFlags`. Whatever the hiders read in a constructor must be installed before the first hider is built, as spec 063's early members are (after `beginDisplays()`, which builds the film layout, and after the pixel-filter options are copied). The late members of spec 063 (installed in `renderFrame()`) are not a model for these.
- **`raytracingFlags` is a write whose result is read later.** Geometry's `CGeometryFrame` copies it after the hiders' constructors (gotcha 39). The hider states what it needs to the host in its constructor; the frame's copy must hold the same bits as before, for every hider and in every frame, a second frame of a session included (the core sets it before the constructors run, so a flag must not leak from one frame to the next).
- **A refused or an aborted frame.** The host's data is installed for a refused frame and an aborted one, as spec 063's value is (`HiderFrame_Lifetime`), and is still there when the photon hider's destructor runs at `endFrame()`.
- **A network server.** `-P:N` makes `numThreads` 1 on the server and sets `netClient`; the hider is unaware. The commit's network branch and the bucket-channel send keep their wire sequence and the `networkMutex` region of the pixel send (D-5); the byte identity of the `-P:2` renders is the evidence, as in spec 063 (M-3).
- **A cancelled frame (spec 067).** `dispatchReyes` stops handing out buckets and the frame is cut by the core; a deep-shadow file is deleted by the core. Neither path moves into the hiders or out of the core; `Cancel_*` and the `MachineInterface_*` tests stay green.
- **Deep-shadow write failure.** Today the per-sample dummy-pixel writes report `CODE_SYSTEM` and carry on, and the tile's index entry is still recorded. With the tile buffered there is one write at the end of the tile (Q7): a failure reports one `CODE_SYSTEM` error for the tile, records no index entry for it, releases the file's lock and leaves the frame's other tiles as they were. No success path changes.
- **No AOV.** With no extra channel `numExtraChannels` is 0 and the layout arrays exist but are empty (`new int[0]`); a hider reads a count of 0 and no element. A layout with no extra channel must read the same on a host double that supplies null arrays.
- **Hot loops.** The per-fragment `sampleDefaults` copy, the per-pixel channel loops, the kernel lookup in the filter's inner loop and the continuous filter call are inside the rasterizers. A host call (a virtual or a table call) at any of those sites is a regression; they read a per-frame value (FR-014).
- **Includes the removal reveals.** `reyes.cpp`, `stochastic.cpp` and `zbuffer.cpp` get `renderer.h` through `reyes.h`; `occlusion.cpp` names no `CRenderer` member and its include may be unneeded (spec 063 left that to a build). Dropping `renderer.h` can reveal a header a file used only through it; each such need is met by the include of the header that defines it, from a domain Principle VIII allows, never from the core.
- **Statics other readers use.** The core and the other domains read the 23 statics (`rendererTransport.cpp`, `rendererShadingServices.cpp`, `rendererDisplay.cpp`, `remoteChannel.cpp`, `renderer.cpp`); they stay in `CRenderer` and the host's values are copies or views taken when the frame begins (as spec 063's A4). A change to one of them must change its copy; a test compares them.
- **Tests that name the statics.** The three work-unit doubles of D-8 (Q5); the others keep working.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001 (identity).** Every image, data file and hash of every scene the oracle covers is byte-identical to the starting tree at `-t:1`, `-t:4` and `-P:2`, including deep-shadow maps and photon maps, on macOS and Linux. The oracle's own left-out scenes (renders that differ run to run on the starting tree) are listed with their issue.
- **FR-002 (no core in the hiders).** No file of `src/ri/hiders/` names a `CRenderer::` or `CRendererContext::` member or includes `renderer.h`, directly or through another hider header. The hiders' interface to the renderer is Hiders-owned and the core implements it; the hiders keep their allowed edges (Infra, Geometry, Shading, Graphics State, Texturing, and Transport as `hiderAbi.h` does) and gain none.
- **FR-003 (work).** A hider asks its host for each unit of work and learns from the answer whether it is a bucket (its coordinates), a photon bundle (its count and the first photon's index in the frame's sequence) or the end. The unit replaces `CRenderer::CJob` and `CRenderer::dispatchJob`; the core builds the host over the dispatcher the hider table names (`dispatchReyes` or `dispatchPhoton`), which keep their behaviour, their locking and the cancel check. The two unused types of D-4 are not carried.
- **FR-004 (commit and the send).** A hider hands a finished bucket to the host (its rectangle, its pixels and its bucket coordinates); the host does what `CRenderer::commit` does today (the progress count, the frame observer, the clearing of the crop margins, the dispatch to the displays, or the send to a `-P:N` client) and then, when a client is attached, the bucket's remote channels (`sendBucketDataChannels`). No hider tests `netClient`. The bytes and the order of what is sent to the client, the point at which `networkMutex` is released (before the channel send) and the count of `numRenderedBuckets` are unchanged.
- **FR-005 (film layout).** The film table supplies, per frame and before the first hider is built, the film's channel layout: the extra-channel counts (`numExtraChannels`, `numExtraCompChannels`, `numExtraNonCompChannels`), the three order arrays (`sampleOrder`, `compChannelOrder`, `nonCompChannelOrder`, four ints per channel for the last two) and the per-sample defaults (`sampleDefaults`), with the lengths those arrays have today. They are read-only for the frame; the pointers and the numbers equal what the statics hold. `numExtraSamples` is already in spec 063's value and stays there.
- **FR-006 (one description).** The layout of FR-005 is the one `attachFrameTransport()` uses to fill `OrIntegratorFrame` (the count of extra samples and the `Ci` channel offsets); the core reads the display setup's channel statics in one place to build the description and in no other place for this purpose. The description is the film table (`OrTransportFilm`, appended, FR-017); `OrIntegratorFrame`'s own film-layout members stay (a 2.1.0 reader keeps working) and are filled from it.
- **FR-007 (pixel filter).** The film table supplies, per frame and before the first hider is built, the filter's width and height, its mode (precomputed or continuous), the precomputed kernel and the continuous filter function. The mode constants are the options' (`COptions::FILTER_MODE_*`), not `CRenderer`'s. `CPixelFilterAccumulator` (`pixelFilter.h`) reads the description, not `CRenderer`. Each site keeps its normalize policy and its expression shape (`pixelFilter.h`'s header records the three policies: z-buffer never, stochastic in continuous mode only, raytrace always).
- **FR-008 (deep-shadow output).** The stochastic hider writes a deep-shadow tile through the film table's deep-output writer, in two steps (Q4): begin takes the file's lock and returns the tile's place, the hider computes into a buffer, end writes the bytes in the file's layout and the tile's index entry and releases the lock. The core owns the file, the index and the mutex; the threshold the hider's `startSample` reads comes from the frame's description, not from `CRenderer`. The file the frame writes is byte-identical (FR-001) **at `-t:4` too**: a tile's place in the file and its index entry are taken where they are taken today, when the thread starts the tile under the lock, never when it finishes (reordering tiles changes the bytes). A failed end-of-tile write reports one `CODE_SYSTEM` error, records no index entry and releases the lock (Q7); the success path is unchanged byte for byte.
- **FR-009 (ray flags).** A hider that needs primary-visible rays (`CPhotonHider`, `CRaytracer`) states that to its host in its constructor or through its table; the core combines the statements into the value `CGeometryFrame` copies, which equals today's `raytracingFlags` for every hider and frame. No hider writes a `CRenderer` static.
- **FR-010 (the include lines).** The six include lines of `renderer.h` are deleted. `occlusion.cpp`'s is removed if a build shows it unneeded, otherwise it is replaced as in the edge case of the includes the removal reveals.
- **FR-011 (the registry and the baselines).** `tests/architecture/allowlist.txt` holds no DB-011 line and no line of any other entry (its header comment stays); `metrics-baseline.txt` has Hiders at 0 references and 0 members and the TOTAL equal to its other rows; DB-011 moves to Resolved with spec 064 and the date (set in the converge commit), its Size line says 0 and its history names the 49 deleted lines; the `Architecture_DomainBoundaries` stale-line check passes.
- **FR-012 (no re-reads).** A scan like spec 063's `HiderFrame_MovedNames` covers the 23 names of this spec as `CRenderer::<name>` (whole identifier, comments included, the way spec 063's scan matches) and fails on a hider file that includes `renderer.h`, so none returns to `src/ri/hiders/`, and it has a fixture of seeded violations that must fail.
- **FR-013 (the residual list).** The two by-value fixes the issue names are made: `dataviewer/dataLoad.cpp` seeds and passes the matrices and the world bound as values instead of writing the `CRenderer` statics, and `render/photonMap.h`'s read constructor and `write()` take the world matrices as values (the core and the data viewer pass them). `rendererStatics.cpp` leaves `ribvector-core-residual.txt` when no file `libRIBVector` compiles needs it; Q2 settled that this follows #289 item 1, and without it only the three reasons spec 064 owns are removed.
- **FR-014 (shape and cost).** Every per-sample, per-fragment, per-pixel and per-vertex expression keeps its operands, order, casts and number of reads (gotchas 26 and 58); a per-frame value is bound once per bucket, grid or function where the old static was read once, and a plain load stays a plain load. No indirect call is added inside a loop that had none; the continuous filter is called through the function pointer it is called through today. The cost is gated by the timing check of SC-006.
- **FR-015 (lifetime and order).** The host's per-frame data is installed in `beginFrame()` after `beginDisplays()` and the filter setup and before the first hider is built, is never null (a default outside a frame, as `hiderFrameValue()` is), stays installed until the last hider is destroyed, and is removed in `endFrame()` on every path. Reads of it need no lock.
- **FR-016 (the statics stay).** The 23 statics stay defined in `CRenderer`; the core, the other domains and the tests keep reading them. The host's per-frame data is a copy or a view of what the core built, taken once.
- **FR-017 (versions).** `OrHiderTable` stays internal (2.0.0 until spec 051) and `SHiderFrame` may gain members. `OrTransportFilm` gains the layout, the filter and the deep-output writer as members after `writeSamples`, read only when `structSize` covers them; the integrator interface takes a MINOR step (2.2.0, additive, a 2.1.0 writer unchanged) with a history entry, `PluginAbi_DocPaths` and the guide agree. `orender --capabilities` reports the new version (`capabilities.cpp` reads the macro). The existing tests that pin the 2.1.0 layout or text (`tests/direct/test_abi_layout.cpp`, `test_table_checks.cpp`, the direct doc-path checks, `tests/unit/registry/integrator_doubles.cpp`, and any machine-interface reference that prints the version) move with the step, one by one and shown to the maintainer, with no threshold widened. `kRendererServicesVersion` stays 2.10.0 (no Shading interface changes). No `.rslo`, `.slo` or `op_*` step.
- **FR-018 (documents).** `DEVNOTES_DETAILS/HIDER_FRAME.md`'s hand-off section is closed out, a guide for the host (`DEVNOTES_DETAILS/HIDER_HOST.md`, with a `*_DocPaths` check that compares it with the headers) is added, DB-011 and the architecture documents are updated, `DIRECT_INTEGRATOR.md` section 13, `film.h`'s header and gotcha 56's "Hand-off" are brought to what was built (the commit is the Hiders' host's, not a member of the film table), `NEWS.md` and the `CLAUDE.md` entry (a new gotcha, "Recent Changes" and the overview text that names `CRenderer` statics) are written. `ChangeLog.md` is not edited (the documentation session's).
- **FR-019 (no merge dependency).** No task depends on the merge: no post-merge step, no merge-commit hash. Registry entries move to Resolved with the spec number and the date; the PR body lists every issue the spec closes, #345 included.

### Key Entities

- **Host (the hider host interface)**: what the core hands each hider for the work it asks for and the results it hands back: the next work unit, the bucket commit with its `-P:N` send, and the statement of ray flags; it also gives the hider the film table. Hiders-owned, implemented by the renderer core, doubled in tests; internal until spec 051.
- **Work unit**: a bucket (x, y), a photon bundle (count, first index) or the end of the frame; replaces `CRenderer::CJob`.
- **Film description (`OrTransportFilm`, appended)**: the per-frame, read-only description of the film: the extra-channel layout (counts, orders, defaults), the pixel filter (size, mode, kernel, function) and the deep-output writer; built once by the core from the display setup and the options; read by the hiders and by the integrator frame.
- **Deep-shadow tile**: the bytes one bucket contributes to a deep-shadow file and its place in the index; written by the host.
- **Frame value (spec 063)**: unchanged; the options and the raster window. The host's per-frame data is installed next to it and does not duplicate its members.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001 (identity)**: the oracle reports zero differences between the starting tree and the finished tree at `-t:1`, `-t:4` and `-P:2` on macOS and on Linux, over the scene sets of FR-001 (the deep-shadow, AOV, filter, photon and `-P:2` scenes included); the everyday suite, the determinism sweep and the nightly-only tests have the starting tree's failing set on both platforms.
- **SC-002 (the registry)**: `allowlist.txt` goes from 49 DB-011 lines to 0, none added; every row of `metrics-baseline.txt` is 0; DB-011 is Resolved; `ctest -L architecture` passes on both platforms.
- **SC-003 (the hiders)**: 0 files of `src/ri/hiders/` name `CRenderer`/`CRendererContext` or include `renderer.h` (from 78 references in 7 files and 6 includes); no built hider object has an undefined `CRenderer` symbol.
- **SC-004 (the double)**: a contract program drives each of the four built-in hiders (reyes, zbuffer, raytrace, photon) through a host double with the statics of the clusters moved so far poisoned (phase 2: the work, send and ray-flag statics; phases 3, 4 and 5 add the layout, the filter and the deep-shadow statics; from phase 6 all 23), and each asserts what the double saw (the programs link `ribRender`; a core-free link is spec 065's, US3); the deep-shadow tile and a refused write are driven through the stochastic hider (`HiderHost_Drives_reyes_deep`, phase 5).
- **SC-005 (one film)**: the layout `OrIntegratorFrame` carries equals the layout the hiders read in every channel configuration of the test; `rendererTransport.cpp` has no film-layout read of its own.
- **SC-006 (cost)**: the median of the finished tree's timing runs lies within the spread of the starting tree's three runs, for each timing scene at `-t:1` and `-t:4` (the same bound spec 063 settled; Assumption A5), measured alone on an idle machine.
- **SC-007 (guard)**: the moved-names scan finds 0 of the 23 names under `src/ri/hiders/` and fails on each of its seeded violations; mutation evidence per phase (a restored `CRenderer::` read makes `Architecture_DomainBoundaries` and the scan fail; undone).
- **SC-008 (the residual list)**: `rendererStatics.cpp` has no 064-owned reason in `ribvector-core-residual.txt`; if #289 item 1 has landed the list is empty (Q2).

## Assumptions

- **A1.** Specs 063 and 042 are merged (they are: `fb1dc405`), and 042's published hand-off (`DIRECT_INTEGRATOR.md` section 13) is the base of the film design, as Q1 settled.
- **A2.** Nothing under `src/libshader` is edited. The work unit does not touch `CShadingContext`'s `currentXBucket`/`currentYBucket` (the core's dispatcher reads them there, as it does today); `shade()`, `shading.{h,cpp}`, `rendererServices.h` and the compiler are not touched (see Overlaps).
- **A3.** The statics stay in `CRenderer` (FR-016), as spec 063 decided (its A4).
- **A4.** The byte oracle's scene set is spec 063's plus scenes for what this spec adds that 063 did not cover (a custom pixel filter in each mode, a deep-shadow frame at `-t:1`, AOVs in and out of the composite on each hider, a `-P:2` render with a bucket-data channel); the plan lists them. A scene that differs between two renders on the starting tree is left out and listed with its issue (`tsm-mixed.rib` at `-t:4`, GitHub #413).
- **A5.** The cost bound is spec 063's accepted one (Q6 there): no slower than the starting tree's own run-to-run spread, as the median of three runs of the slowest scenes, with the timing gate run alone on an idle machine.
- **A6.** The work follows the project's rules for a spec: a worktree, one phase of the task list at a time with CI between phases, the byte oracle, the sweep and the nightly-only tests once at the end of converge on macOS and Linux, and no commit by an agent.
- **A7.** Photon maps and the irradiance cache are untouched: only where the photon hider gets its work changes.
- **A8.** The Linux validation host is referred to as "the Linux validation host" in every tracked file; no address or user name is written.

## Overlaps with Work in Flight

- **Spec 045 (#84, RSL 2.0 class shaders; the compiler and the shading engine).** It works in `src/libshader/` (`shade()`, the loaders, the compiler) and "must hold the 022 architecture allowlist: no new allowlist lines". This spec edits no file there (A2); it edits `src/ri/hiders/`, `src/ri/render/` (`renderer.cpp`, `rendererJobs.cpp`, `rendererDisplay.cpp`, `rendererTransport.cpp`, `rendererFrame.*`), `src/ri/transport/film.h` and `src/ri/transport/integratorAbi.h` (Q1). The shared files are the documents and the counters: `CLAUDE.md`, `DEVNOTES.md`, `NEWS.md`, the `OPENRENDER_VERSION_PRERELEASE` marker in the root `CMakeLists.txt`, `tests/architecture/allowlist.txt` and `metrics-baseline.txt` (045 should change neither), and the shader-file count lines of `CLAUDE.md` if 045 adds test shaders. Whichever merges second merges master in and takes both edits. If the plan finds that the work unit needs a change in `shading.h` (it should not), the plan names the lines first so 045 can be told.
- **Spec 073 (#476, binary RIB; the Scene Interface).** It works in `src/ri/parse/` (`rib.l`, `rib.y`), `ribOut`, `ReadArchive` and tools, and adds a `rib` object to the capability report in `src/ri/render/capabilities.cpp`. Spec 064 needs no edit of that file (it reads `OR_INTEGRATOR_ABI_VERSION`, so the 2.2.0 step shows without one); if the plan finds it must edit the file, it says so and the two merge in either order. The shared files are the documents and the marker, as above; and, if both change what `orender --capabilities` prints, the machine-interface schema file `capabilities.schema.json` and the tests that pin the report. No ordering.
- **Spec 065 (#346)** (domains as build targets) needs DB-011 resolved: it waits for this spec. **Spec 051 (#91)** needs a hider that links no `CRenderer` symbol (SC-003). **Spec 050 (#90)** should build its film path on this host and so lands after this spec.
- **The bug-fix queue.** A fix that moves a hider file or a core display file while 064 is open is merged into the spec branch only when it conflicts or affects the spec; any fix that changes an image re-records the oracle base from that master.

## Out of Scope

- DB-018 (message passing reads `CAttributes`), DB-023 (domains as build targets, spec 065) and DB-024 (tools reach into domain internals); the entry moves of those are not this spec's. DB-024's data-viewer write of the statics is touched only by the by-value fix of FR-013.
- A public contract for hiders: `OrHiderTable` and the host stay internal until spec 051; no module loads a hider here.
- A change of how buckets are dispatched, ordered or sized, of the `-P:N` protocol, of the deep-shadow file format, or of what a display driver receives.
- Moving the 23 statics out of `CRenderer`, or changing the core's own readers of them.
- GitHub #289 item 1 (the bug-fix session's: it drops only `rendererFileSearch.cpp`, `rendererNetwork.cpp` and `rendererMutexes.cpp` from `libRIBVector` and landed first, Q2; `rendererStatics.cpp` stays listed because ribVector's `compositor.cpp` and `dataLoad.cpp` still read statics, a row this spec decides: see `plan.md`); #289 item 2 (the metric drift) is closed by spec 063's baseline note.
- Open hider bugs that touch these files (#210, #413 and the rest of the tracker): none is fixed here.

## Open Questions

None. Q1 to Q8 are answered, and the two analyze decisions of 2026-12-30 are recorded (Clarifications). Plan-stage decisions are in `plan.md` and `research.md`.
