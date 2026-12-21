# Research: The Hider Frame Value

Read from the source at `f35d5193`; line numbers are of that tree. Nothing was built or run. "Baseline task B-n" names a task of
[contracts/tests.md](contracts/tests.md) that confirms a fact by running it before any source edit.

## R1. The slot is one object, filled by copy

**Decision**: the value is one process-wide object, all zero from program start, written only by the install functions. The accessor
is an inline function that returns a `const` reference to it.

**Rationale**: the reference is never null by construction, with no test. A read compiles to what a static read compiles to now: the
address of a global and one load. The slot and the statics are written at the same moments, so the compiler's aliasing assumptions do
not change either. FR-004 asks for exactly a plain load, and some of these reads run once per sample.

**Alternatives**:
- A pointer slot, as `frameParams()` has (`state/frameParams.h:76-79`). It costs one more load and a null test on every read, or a
  bound reference in every function that reads. It was chosen there for few reads per function; here there are hundreds.
- An atomic pointer behind an out-of-line call, as `geometryFrame()`. A call per read is worse again.
- A pointer held by each hider. The rasterizer macros, `trace.cpp`'s free functions and `reyes.h`'s inlines have no common object to
  read it from, and it would change every constructor.

This is an implementation of Q4 ("a process-wide read-only value with an install function and a never-null accessor"), not a change to it.

## R2. Members, types and owner

**Decision**: the owner is the Hiders domain. The header includes `state/options.h` (for `EDepthFilter` and `COptions::CClipPlane`) and
`common/` headers, and forward-declares `CObject`, `CXform` and `CShaderInstance`. 38 members are in the value and 7 are read from
`FrameParams`; [data-model.md](data-model.md) lists the source and type of each. Every field has its static's type.

**Evidence**: `FrameParams` is installed before the first constructor (`renderer.cpp:834`; the hider loop starts at 864).
`CGeometryFrame` is installed after the last one, because the constructors write `raytracingFlags` (`photon.cpp:77`,
`raytracer.cpp:394`). So the six members that only `CGeometryFrame` holds are copied.

**Note**: `FrameParams::projection` is an `int` where the static is an enumeration. The reads compare it with an enumerator (three in
`reyes.h`, one in `reyes.cpp`), so the result is the same. `sampling.nx` and `sampling.ny` are `int`, as the statics are.

## R3. The installs against every reader

**Decision**:

| Moment | Where | What |
|---|---|---|
| First install | `beginFrame()`, directly after `beginFrameParams(...)` (834) | the whole value, late members at their defaults |
| Second install | `renderFrame()`, after the emitter resolve, before `installFrameShadingTime()` | the world bound, the light list |
| Uninstall | `endFrame()`, next to `endFrameParams()` (937) | the slot back to zero |

**Evidence, per reader**:

| Reader | What it reads | Why the value is there |
|---|---|---|
| Constructors (`reyes.cpp:161-177`, `stochastic.cpp:86-102`, `zbuffer.cpp:58-59`, `raytracer.cpp:393`, `photon.cpp:79`) | early members | the first install precedes the hider loop (864) |
| The world block: `drawObject()` from `CRenderer::render()` on `contexts[0]` | early members | same |
| The emitter resolve in `renderFrame()`, with `*contexts[0]` as the ray context | early members (`trace.cpp`, `reyes.cpp`) | it runs before the second install and reads no late member |
| `prepareToRender()` (`reyes.cpp:199-207`) | `flags`, `numExtraSamples` | after both installs |
| Render threads | everything | created after both installs, joined before `endFrame()`; thread creation orders the writes before the reads, so no lock or atomic is needed |
| The photon hider's destructor (`photon.cpp:105`) | `world` | the hiders are destroyed before line 937 |
| The destructors of `CReyes` (286-287) and `CStochastic` (135) | `xBuckets`, `yBuckets`, `numExtraSamples` | same |
| A refused frame (a hider and an integrator that do not fit) | nothing: no hider is built, `renderFrame()` returns at once | the first install still runs and `endFrame()` still clears the slot |
| An aborted frame (`create` returns null, `prepare` fails) | the destructors of the hiders already built, inside `beginFrame()` | the first install is done; `endFrame()` clears the slot |
| A `-P:N` server | `numThreads` is 1 | it is set at 771, before the first install |

**No static is written after its install**: `numSamples`, `numExtraSamples`, `depthFilter` and `flags` are last written in
`beginDisplays()`, which precedes 834. The world bound grows in `CRenderer::render()` only, during the world block; objects a
procedural or an instance creates while the frame renders go to the ray hierarchy and never through `CRenderer::render()`.
`HiderFrame_EqualsCore` guards this: it compares the value with the statics again at the end of the rendering loop and in the hider's
destructor.

**Alternative**: one install at the start of `renderFrame()`. Rejected: constructors and the world block read earlier.

## R4. With nothing installed

**Decision**: `hiderFrameValue()` answers zeros, null pointers and `DEPTH_MIN` (the first enumerator, `state/options.h:60`). The
`FrameParams` members answer `FrameParams`' own default (one sample per pixel, image plane 1).

**Which tests build a hider, and where**:

| Test | What it builds | Slot |
|---|---|---|
| `tests/shading_contract/case_hider_tracer.cpp:75-103` | `CRaytracer`, `CPhotonHider` between `RiWorldBegin()` and `RiWorldEnd()` | installed: `RiWorldBegin` runs `CRenderer::beginFrame()` (`rendererContext.cpp:1189`) |
| `tests/closures/test_mode_state.cpp:116-130` | `CRaytracer`, same | installed |
| `tests/lights/test_service_eligibility_nostate.cpp:54` | `CProbeHider : CRaytracer` through a registered table | installed |
| `tests/lights/test_bound_emission_outside_shading.cpp:51`, `tests/unit/registry/hider_double.cpp` | doubles of `CHider` that read `CRenderer` themselves | installed; they read statics, which stay |
| `tests/unit/raster/test_raster_shaded_flags.cpp` | only a `CRasterGrid`, no hider | not read |
| `tests/unit/raster/test_occlusion_culler.cpp` | `COcclusionCuller`, which names no `CRenderer` member | not read |
| `tests/cellshading/test_cell_shading.cpp` | whole RIB sessions | installed |

So no test builds a hider outside a frame, and no test source needs an edit. Four tests read hider sources as text:
`D20_HookClassicInert` pins a hash (R7, M-1). `D20_RasterEndOnly`, `test_direct_registered.cpp` and `check_reyes_shade_flags.cmake` look for
function names, capability names and flag assignments that this spec does not change. Tests that write a carried static
(`tests/shading_contract/case_volume_segments.cpp`, `case_area_light.cpp`, `tests/gi_split/test_gi_remote_loopback.cpp`,
`tests/preview/test_data_world_init.cpp`, `tests/geometry_contract/test_frame_default.cpp`) do it for readers outside
`src/ri/hiders/`. The gate confirms both statements in Phases 2 to 6.

## R5. The photon hider's lights

**Decision**: the value carries the pointer to the live list, `CRenderer::allLights`. The photon hider reads its length and array per
job, exactly where it does now (`photon.cpp:142-143`). `LightFrame` does not replace it.

**Evidence**: the two sets differ in two cases.
1. *A later frame of the same session.* `allLights` is created in `beginRenderer()` (134), grows with each light
   (`rendererContext.cpp:477`) and is freed in `endRenderer()` (164). `LightFrame` holds only the lights bound since the previous frame
   ended and those active at `WorldBegin` (`rendererLightFrame.cpp:75-83`).
2. *A light created while the frame renders*, by a procedural: the list grows after `lightFrameBuild()` has copied it.

A light's position in the list also seeds its photons, so even the same set in another order changes a map.

**Why a comparison over the existing scenes would mislead**: every photon scene of the repository (24 files with `Hider "photon"`)
runs its photon pass in the first or only frame and creates no light from a procedural, so the two sets are equal in all of them. B-3
therefore uses two constructed scenes that can tell them apart. It confirms the decision; it cannot overturn it, because equality on
some scenes does not make the sets equal.

**Observation, out of scope (FR-017)**: case 1 means that a photon pass in a later frame also emits from the lights of the earlier
frames. This was read from the source; B-3 has since rendered it (Phase 1, `validation.md` T018): it happens, and the spec preserves it. Filed as GitHub #412, "Photon hider emits from lights of earlier frames". See M-4.

**Alternative**: a copy of the array at the second install. Rejected: it loses case 2.

## R6. Hot loops

**Decision**:
- A member of the value is read in place: `CRenderer::numSamples` becomes `hiderFrameValue().numSamples`. Where the code reads it
  twice it is still read twice.
- A member of `FrameParams` is read through `fp`, bound once at the top of the function or grid. `fp` is already bound at
  `reyes.cpp:156, 647, 1244, 1540`, `stochastic.cpp:173` and `stochasticQuad.h:490`. New bindings: `raytracer.cpp` in `sample()` (521) and
  `splatSamples()` (723); `zbuffer.cpp` in the constructor (55), `rasterBegin()` (95), `rasterDrawPrimitives()` (162, once per grid,
  before it includes `zbufferQuad.h`, whose one use at line 40 is per grid) and `rasterEnd()` (235); the functions of `reyes.cpp` and
  `stochastic.cpp` that read such a member and have no binding yet.
- `rasterTimeStrata()` and `rasterCameraMotionTransform()` (`reyes.h:63-91`) take `const openrender::FrameParams &fp` as a parameter.
- `distance2samples()` and the two `camera2samples()` (`reyes.h:382-440`) bind `fp` at entry, outside their vertex loops.

**Rationale**: `frameParams()` is a pointer load and a null test. The first helper runs once per sample (`stochastic.cpp:210`) and the
second once per vertex, and four times per sample on a moving quad (`stochasticQuad.h:654-657, 940-943`). Binding `fp` inside them would
add both to every call. Every caller has `fp` in scope. The projections run once per grid.

**What does not change**: the order and grouping of every expression. Phase 5's and Phase 6's diffs must be readable as a textual
substitution plus `fp` bindings.

**Proof**: the timing gate of Q6 with the scenes that exercise these paths (`camera-motion-huge-reyes`, `motion-3-reyes`).

## R7. The generated switch

**Decision**: `precomp.cpp:398` writes `hiderFrameValue().depthFilter` in place of `CRenderer::depthFilter`. The tracked header
`stochasticPrimitives.h:24` takes the same one-token change. The reference `tests/precomp/reference/stochasticPrimitives.raw.h:5` is
replaced by the tool's output. All three are in Phase 6.

**A second reference pins this file.** `D20_HookClassicInert` (`tests/direct/test_d20_grids.cpp:137-143`, spec 042) compares the SHA-256 of
`src/ri/hiders/stochasticPrimitives.h` with `tests/direct/fixtures/stochasticPrimitives.sha256`. Any change to the header, even this
one token, fails the test. It is in the gate. The approval of Q5 covers one line of the `precomp` reference and nothing else, so the new
hash needs the maintainer's approval: question M-1. Phase 6 does not touch the generated header until it is answered. If the answer is
no, the read stays, with one allowlist line.

**How, without touching another reference**: `tests/precomp/check_precomp_output.cmake` is run directly with `-DMODE=capture
-DRECAPTURE=ON` on a scratch directory. The build target `scene-interface-capture-baselines` with `-DOR038_RECAPTURE=ON` would also
replace other references of spec 038 and is not used. The diff is shown before staging and must be one line.

**The tracked header is not raw output**: it has a licence header and was formatted. So it is regenerated in a scratch tree, formatted
the same way, and compared: one line differs. B-2 first shows that the unmodified tool reproduces both files, so that the later
difference is the change and nothing else. If the tracked header cannot be reproduced from the tool's output, its licence header and the
formatter, the work stops there and the question goes to the maintainer: the only other way is an edit by hand, which FR-009 forbids.

**Evidence**: `precomp`'s `main()` writes only this file (the noise and subdivision tables are commented out), to a path relative to the
working directory, hence the scratch tree. `precomp.cpp` gains no include: the changed text is inside a string.

## R8. Constructors and the `SHiderFrame` pointer

**Decision**: the constructors keep their signatures and read `hiderFrameValue()`. `SHiderFrame` gains the pointer for the `create`
functions of the tables.

**Rationale**: the constructors do not receive `SHiderFrame` today. `CRaytracer(int, const ICamera &)` and `CPhotonHider(int,
CAttributes *)` are called by two tests and the first is a base class in a third (R4). Passing the pointer would change those signatures
and three tests, for the same object. The pointer is useful to a hider loaded at run time (spec 051), which receives only its
`create` information. See M-2.

## R9. The scan for moved names

**Decision**: `HiderFrame_MovedNames` is a `cmake -P` script. It fails on `CRenderer::<name>` for each of the 45 moved names in any
file of `src/ri/hiders/`, in code or comments, and on an empty directory or a missing name list. A fixture run with one restored read
must fail.

**Rationale**: it follows `Geometry_NoHiderShadingNames`, which also reads comments. Eight comments name a moved member and would then be
stale text: `pixelFilter.h:19`, `compositor.h:59`, `compositor.cpp:204`, `stochastic.cpp:445, 805, 835, 863, 911`. Each is updated in the
phase that touches its area.

**Alternative**: strip comments first, so that the scan counts as archcheck does. archcheck's function (`metrics.h:32`) is C++ inside
the tool; reaching it needs a new mode of the tool for a weaker check. The metric already gives archcheck's view.

## R10. The metric's drift (#289) and the baseline

**Finding**: archcheck never fails on the metric. An increase is a warning and a decrease a note, which is how the count rose unseen.

The gap between the baseline (488) and the tree (503) was attributed by running a copy of the counter on the commits since the baseline
was set:

| Commit | Date | Change | Count |
|---|---|---|---|
| `decb23e8` | 2026-11-24 | the baseline was set to 488 | 485 |
| `c85d260b` | 2026-11-26 | spec 054, time strata on reyes | +12 = 497 |
| `4fac0c86` | 2026-12-03 | the fix for #288, `maxRayDepth` | +1 = 498 |
| `96cd472d` | 2026-12-16 | spec 042, deferred lighting | +3 = 501 |
| `03352d2a` | 2026-12-17 | the raytrace hider's filter support | +2 = 503 |

The baseline was 3 too high when it was set, as its own comment says. These are the copy's figures; B-1 confirms the last one with
archcheck, and the intermediate ones are recorded as the copy's.

**Decision**: each phase that lowers the count sets the baseline to archcheck's figure, so that a reference that returns is at least a
warning from then on. Phase 7 writes the comment with this table.

## R11. The byte oracle needs more cases

**Finding**: the spec says the oracle's own set includes `-P:N`, deep-shadow and photon scenes. Spec 042's `oracle.py` renders at
`-t:1` only (line 236), reads four directories, and never sees:
- any `-P:N` render;
- `tests/unit/texture_tile/deep-shadow-fixture.rib`, the one scene file with a `"tsm"` display;
- the photon scenes of `tests/arealight/scenes/photon/` and `tests/photon_refraction/scenes/`;
- the scenes of `tests/direct/` (`Integrator "direct"`).

Its set does include 17 photon scenes.

**Decision**: this spec keeps its own copy of the tool under `specs/063-hider-frame-value/tools/` with those scenes added and two more
cases: `-t:4` and `-P:2` over a named list. The list is in [contracts/tests.md](contracts/tests.md).

## R12. Spec 067 in parallel

The first draft of 067's spec said that 063 moves the bucket-grid members off `CRenderer`. That is not so, and 067 was corrected: 063 keeps every static (A4) and only stops the
hiders from reading them. Spec 067's progress hook in `CRenderer::commit` (`rendererDisplay.cpp`) can keep reading `xBuckets` and
`yBuckets`. 063 does not edit `rendererDisplay.cpp` or `renderer.h`. In `renderer.cpp` it adds one call in `beginFrame()`, one in
`renderFrame()`, one in `endFrame()`, and a field in the `SHiderFrame` initialiser. The hook should be planned against the statics.

## Where the source differs from the spec

Item 1 was decided on 2026-12-20 and is in `spec.md`; the others change no requirement.

1. Q5 and FR-009 say that moving the generated read costs one re-captured line. It costs two references: the hash in
   `tests/direct/fixtures/stochasticPrimitives.sha256` changes as well (R7, M-1).
2. Q4 says the `SHiderFrame` pointer is for constructors. The constructors do not receive `SHiderFrame` (R8, M-2).
3. Success criterion SC-001 and User Story 1 rely on `-P:N` and deep-shadow scenes in the oracle. They are not there (R11).
4. User Story 3 lists "a network server's single thread" as a scene shape of an in-process test. A server exists only with a
   connected client, so the shape is covered by the `-P:2` renders (M-3).
5. FR-008 asks for a measurement to choose the light source. The source decides it: the sets differ (R5).
6. FR-008 calls the light list late. Its pointer is constant for the whole session; only its contents change. It still goes in the
   second install, as Q3 says.
7. The reads at `reyes.cpp:200` and `204` are in `prepareToRender()`, not in the constructor.
8. `tests/shading_parity/test_state_services.cpp:181` names `CRenderer::numThreads`. The static stays, so the test compiles as it is.
9. The spec does not mention that `compositor.cpp` is also compiled into `libRIBVector`, so the new source must be too (plan,
   "Structure Decision").
10. FR-002 wants each field to have its static's type. Two do not: `hierarchyMutex` is carried as its address, because a mutex cannot be
    copied, and `projection` is an `int` in `FrameParams` (R2).

## Questions for the maintainer

Answered 2026-12-20: (a) for each of the four.

**M-1. May the hash in `tests/direct/fixtures/stochasticPrimitives.sha256` be replaced together with the line approved in Q5?** This is
needed before Phase 6. The test checks that spec 042's deferred lighting added nothing to the generated dispatch. Its other check, that
the flag lies above the dispatch mask, does not change, and `Precomp_OutputUnchanged` still pins what the tool writes.
- (a) Yes: the one hash, in the same commit, with the one-line diff of the header shown first. *Recommended*: it follows from Q5, and the
  targets of SC-003 to SC-005 hold.
- (b) No: the read in the generated header stays for spec 064. `precomp.cpp`, the header and both references stay as they are. The result is 50
  allowlist lines (44 link) and 79 references with 24 members, and `stochasticPrimitives.h` still names `CRenderer`.

**M-2. May the constructors read the value through the accessor and not through `SHiderFrame`?**
- (a) Yes; the pointer is added for `create` functions. *Recommended*: it is the same object, no signature changes and no test is edited.
- (b) Pass the pointer to the five constructors. This edits three existing tests.
- (c) Leave the pointer out until spec 051 needs it. This drops a part of Q4.

**M-3. Is the network-server shape of User Story 3 covered well enough by the `-P:2` renders?**
- (a) Yes: byte identity of the `-P:2` scenes, and `numThreads` copied after the line that sets it to 1. *Recommended*.
- (b) Add an in-process test with a loopback client. It needs a client and a server in one process, whose renderer state is static.

**M-4. If B-3 shows that a photon pass in a later frame also emits from earlier frames' lights, may an issue be filed?** A search of the
issues found none.
- (a) Yes, after the render confirms it, with the scene attached; 063 keeps the behaviour. *Recommended*.
- (b) Record it in the spec only.
