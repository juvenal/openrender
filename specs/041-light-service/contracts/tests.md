# Contract: tests (FR-028, SC-001 to SC-010)

All the new tests live in `tests/lights/`, with their own `CMakeLists.txt` added from `tests/CMakeLists.txt`. Every test carries the
label `light_service` plus the labels named here. Three conventions apply, the first two from specs 035 and 057:
- **Red first.** A test that cannot compile before its API exists lives in its own executable inside
  `if(OPENRENDER_041_RED_TESTS)` (default OFF), so it never breaks the build. Its red evidence is that target's build failure. The task
  that creates the API moves the test out of the block.
- **Working directories.** Every test runs in `build/tests/lights/work/<name>`.
- **Scratch files.** A test that needs a scratch directory uses `ScopedTempDir` (`tests/support/scopedTempDir.h`). No source under
  `tests/lights/` names `mkdtemp`, `mkstemp` or a `"/tmp` path: the everyday test `TestTmp_NoRawTmp` (GitHub #56) fails on one. The
  `light_service` label joins the label list of the opt-in `TestTmp_NoLeak` (`tests/CMakeLists.txt`).

Test shaders (probe lights and surfaces) live in `tests/lights/shaders/`, never in `shaders/` or `tests/shaders/probes/`, so the
138-shader checks do not move (spec 034 O-4's rule).

**The harness** (`tests/lights/lightHarness.{h,cpp}`, the static library `light_harness`) is built unconditionally from tasks.md Phase 2, outside the red guard, so a test executable links it whether or not its own registration is guarded.

**Monte Carlo tolerances** (spec 035's method):
- each estimate is the mean of N batches;
- σ is measured over those batches;
- the check is `|mean - expected| <= 5 σ / sqrt(N)`;
- N and the measured σ are printed;
- no tolerance is set by eye, and none is widened afterwards.

**Bit-identity checks** are exact: no tolerance.

## Unit tests (no renderer; `light_service;common` or `light_service;shading`)

| Test | Checks | SC/FR |
|---|---|---|
| `LightKind_Rect_{Irradiance,PdfIntegral,PdfAgreement,Behind,Degenerate,Parallelogram}` | Ureña sampling against the closed-form irradiance of a rectangle (Lambert's form-factor formula); ∫pdf = 1 over the subtended solid angle by stratified quadrature; `pdfDirect == sampleDirect` bit for bit; behind a one-sided rect: `NO_SAMPLE`, finite and zero; zero area: `NO_SAMPLE`; the documented area fallback for a non-rectangle | SC-001, US1-1, US1-6 |
| `LightKind_Sphere_{OutsideIrradiance,Inside,PdfIntegral,PdfAgreement,ZeroRadius}` | cone sampling against `π Le (R/d)²`; the inside convention; ∫pdf = 1 | SC-001, US1-2 |
| `LightKind_Environment_{Irradiance,PdfIntegral,Distance}` | `π Le` on a plane; uniform-sphere pdf `1/(4π)`; distance +∞ | SC-001, US1-4 |
| `LightKind_{Point,Spot,Distant}_ClosedForm` | `Li` equals the RISpec standard-shader form to float rounding; spot outside the cone gives a zero contribution, `NO_SAMPLE` and a finite result; `measure DELTA` with `pdf 0` | SC-002, US1-3, US1-6 |
| `LightKind_Mesh_SolidAngleConversion` | with an `IAreaLightSampler` double: `pdf = r²/(|cos θl| A)`; grazing gives `NO_SAMPLE` | US1-5 |
| `LightKind_{Point,Spot,Distant,Rect,Sphere,Environment}_EmittedPower` | the power estimated from `sampleEmission` equals the closed form in light-abi.md; `pdfEmission` and `evalEmission` at the sample's own point and direction equal the sample's fields bit for bit | SC-005, US4-1, US4-2 |
| `LightService_Selection_{Uniform,Weights,AllZero,NeverAmbientOrCone}` | `pdfSelect` is its own field; uniform 1/m over sampleable lights; weighted CDF; all-zero weights give `NO_SAMPLE`; ambient and cone are never selected | US1-7, FR-008 |
| `LightService_Purity` | for the analytic and `mesh` kinds: the same inputs twice, and from four threads at once, give bit-identical answers, at any `time` (seam lights do not move); `classic` and `boundarea` are not checked by repetition (their answers depend on the call sequence within a shading call, light-service.md "Repeatability"): their thread identity is `LightService_ThreadIdentity_*` | SC-006 |
| `LightService_SamplingSites` | the four sites' values; no overlap with `0xFF11`, `0xFF12`, `0xFF20` to `0xFF2F`; the comment names the owners | SC-006, FR-007 |
| `LightService_SubpathKeys` | the subpath root changes with frame, seed and index, the position key with the light key; a pure function | FR-006 |
| `LightRegistry_{Builtins,NewerMinor,WrongMajor,SmallTable,Collision,AliasCollision}` | the ten built-ins; a newer MINOR loads with one warning; a wrong MAJOR or a short `structSize` is refused with a diagnostic and nothing is registered; a collision refuses the whole second table | SC-008, US8-1 to 3 |
| `LightRegistry_TestKind` | a kind defined in the test file registers through `OR_REGISTER_LIGHT` and `findLightKind` returns its table (registry level: the service does not exist in the phase that writes this test) | SC-008 |
| `LightRegistry_TestKindSampled` | the same kind, handed to the service as a seam light, is sampled through the service | SC-008 |
| `LightRegistry_Rsl2Refuses` | `create` returns null with the spec 047 diagnostic and nothing else is created in its place (registry level) | SC-008, US8-4, FR-013 |
| `LightRegistry_Rsl2ServiceNotWired` | its own source, executable and ctest name, inside the red guard until the service exists: the service answers `OR_LIGHT_STATUS_NOT_WIRED` for an `rsl2` seam light and substitutes nothing | SC-008, US8-4, FR-013 |
| `LightAbi_Layout` | `lightAbi.h` compiles as strict C17; the sizes and offsets of its records; the version constant and the version-history comment (added by the tasks stage: Constitution II) | FR-022 |
| `LightService_Eligibility_NoState` | on a hider-owned context after a `shade()` call (`currentAttributes` restored to null): the eligible set is the seam lights only; a `classic` direct query answers `UNAVAILABLE` | FR-008 |
| `LightService_Eligibility_{Category,CategoryInverted,CategoryZero,IlluminateOff}` | the eligible set under a positive, a negative and a zero category, and with a light switched off by `Illuminate`, equals the set `iterateLights` runs (compared with a render that calls the public `iterateLights` and reads the entries), through the one shared `lightMatchesCategory` | FR-008 |
| `LightVisibility_ExactNeverSilent` | every row of visibility.md with a light double and a tracer double (a blocking and a clear tracer, no tracer, max depth) | SC-007, US5 |
| `LightService_NoServicesStep` | `static_assert(kRendererServicesVersion == {2, 9, 0})` (a permanent test must not pin the headers' bytes; that `rendererServices.h`, `tracer.h` and `areaLightSampler.h` are untouched is a validation step of tasks.md Phase 14, a diff against the starting tree recorded in validation.md). Failure capability: the mutation changes `kRendererServicesVersion` itself in `rendererServices.h` (not the test's constant) and the build of the test must fail | FR-023 |

## In-process render tests (the harness: a closure-consumer double, `Bxdf "diffuse"`, `closuremode "closures"`)

`light_service;shading_parity` unless stated otherwise. The scenes are generated by `specs/041-light-service/tools/gen_scenes.py` into
`tests/lights/scenes/`. Each runs reyes, zbuffer and raytrace where it says "per hider", and `.rslo` and `.slo` where it says "per
format". A `-slo` entry is disabled in a JIT-less build (GitHub #281's rule).

| Test | Checks | SC/FR |
|---|---|---|
| `LightAdapter_Equals_<shader>-{rslo,slo}` (17 shaders x 2) | the recorder is mutex-guarded and keeps only the first `numRealVertices` points of each batch (derivative tail vertices are not points); the harness asserts that the number of compared (point, ordinal) entries is **greater than 0 and equal to the expected count** of the scene, so an empty map cannot pass; the adapter's `(L, Cl, Ol)` per (point key, ordinal) equal, bit for bit, a second render's `iterateLights` entries at the same points (R13). The `shadow*` lights read a shadow map: `gen_scenes.py` produces it with a `"shadow"` depth display pass and `MakeShadow` in the scene's own first frame, so the lookup is real and not a missing-map warning | SC-004, US2-1 |
| `LightAdapter_Culled` | `spotlight` with receivers outside the cone: `NO_SAMPLE`, zero, on the same points `illuminance` skips | US2-2 |
| `LightAdapter_CategoryAndScales` | `__category`, `__nondiffuse` and `__nonspecular` travel unchanged | US2-3 |
| `LightAdapter_MovingDefaults-{rslo,slo}` | a light whose `from` default is in a moving named space: the adapter's `L` at fraction t equals `iterateLights`' (#285) | US2-4 |
| `LightAdapter_ClosuresGate` | under `closuremode closures` the adapter's light runs; the surface step's gate is untouched | US2-5, FR-017 |
| `LightAdapter_StateRestored` | every field of `LightRunScope` byte-identical before and after a call; **the lighting cache is first populated by an `iterateLights` call, and the test compares the entries' CONTENTS** (`lightTags`, `savedState[0]`, `[1]`, `savedOl`, `distant`, `cone`, not only the list pointers), so a service run that recycled the cached nodes is caught; an atmosphere's `illuminance` after the call sees the same cache | R8 |
| `LightAdapter_ConeMarker` | after `iterateLights` the entries' `cone` is false for `illuminate` and `solar(axis, 0)`, true for bare `solar()` and `solar(axis, angle > 0)`, in `.rslo` and `.slo`; the thread arena is **poisoned** first (a prior shading call fills the memory the run will reuse with non-zero bytes) so an unwritten `cone` reads true and fails; ambient entries (`alights`) read false; the photon hook's entry is not observable without the photon pass, so a source scan (file API, no git) asserts `photon.cpp` writes `cone` beside `distant` (added by the tasks stage: research R8 risk 3) | R8 |
| `LightAdapter_Classes` | `ambientlight` and `defaultlight` are `AMBIENT`; `solar()` and `solar(axis, 0.1)` probes are `CONE`; a two-construct probe returns count 2 in execution order; a loop probe returns one per execution; a fully culled construct leaves none; a light that never sets `Cl` gives `Cl` 0 and `Ol` 1 | FR-016 |
| `LightAdapter_SelfShadowingClassification-{rslo,slo}` | the shipped set of lights with visibility evidence (classic-adapter.md), listed in the test; a test light that reads the global `time` **and** calls `shadow()` is in the class in both formats (the `.slo` module has the time-globals node) | FR-014, FR-021 |
| `LightAdapter_EmissionUnsupported` | every emission query on a classic light answers `UNSUPPORTED`, never a zero | US4-3 |
| `LightBound_Irradiance_{quad,disk}-{rslo,slo}` per hider | the service's estimate on spec 057's quad and disk probes converges to the closed form and to `iterateBoundAreaLight`'s; the error falls at 16, 64 and 256 samples | SC-003, US3-1 |
| `LightBound_Measure` | `measure AREA`, `pdf 1/totalArea`, `GEOMETRY_IN_CONTRIBUTION`, `pdfDirect` returns the same area density | US3-2, FR-020 |
| `LightBound_NoEmitter` | a bound light with no sampleable emitter is not eligible; spec 057's one-time report appears once, not per call | US3-3 |
| `LightBound_MixedScene` | a bound light and a classic point light: classes `AREA` and `DELTA_POSITION` | US3-4 |
| `LightBound_SelfSkip` | a receiver among the light's own emitters does not see it as eligible | Edge cases |
| `LightBound_Off` | `Attribute "arealight" "string mode" ["off"]` on the receiver: the bound light is not eligible | FR-020 |
| `LightKind_Mesh_DensityAgainstDraws` | the density against what the kind draws: E[1/pdf] over area-uniform draws equals the emitter's solid angle and E[(n.w)+/pdf] its Lambert irradiance (closed forms), mcCheck; a pdf that is wrong but draws the same points fails here and not in `AreaProportional` | US1-5, FR-011 |
| `LightKind_Mesh_PdfAgreement` | `pdfDirect` at the sample's own point and direction returns its pdf and measure bit for bit | light-abi.md rule 2 |
| `LightKind_Mesh_DensityOnScene` | on the mesh scene (non-uniform scale, a degenerate face): the point's normal is the transformed triangle's true normal, pdf = r^2 / (\|cos\| totalArea) from it, E[1/pdf] is the faces' summed solid angle | FR-011 |
| `LightService_EligibleLights_OtherBatch-{rslo,slo}` | an `EligibleLights` is valid only for the batch it was made for: a copy with equal values answers bit for bit the same; a batch of the same n with another P, Ns, cone cosine or shutter fraction answers UNAVAILABLE from `sampleLight` and `sampleDirect`; a list made for it answers it | light-service.md |
| `LightBound_EmitterMotion` | a bound light whose emitter translates in `MotionBegin`: the service's emitter point at shutter fraction t is the emitter's pose at t (closed form), as spec 057 A8 states for `iterateBoundAreaLight`; a seam light answers the same at every time (it has no transform motion; classic lights have none in this tree, gotcha 50) (spec edge case "Motion") | FR-019, Edge cases |
| `LightBound_MovingDefault294` | agreement at fraction 0; a difference at t > 0 equal to the space's motion; header: flips when #294 is fixed | FR-019 |
| `LightBound_EmittedPower` | `sampleEmission` on `arealight.sl`: power `π intensity totalArea`; `pdfEmission` and `evalEmission` at the sample's own point record equal it | SC-005 |
| `LightBound_EmissionOutsideShading-{rslo,slo}` | a test-double hider (the precedent is `tests/unit/registry/hider_double.cpp`) calls `sampleEmission` and `evalEmission` from its rendering loop, with no shading call, on a bound `arealight` and on a bound test light that calls `random()`: the answers are `OK` and equal, bit for bit, those the harness gets inside `consume` for the same `u`, `time` and keys; n above `maxGridSize()` is answered; after each call, and after a call that exits early (no area-light sampler), the current state pointer, its fields, `inShadow`, the draw cursor and the free list are what they were | FR-019, US4-4 |
| `LightKind_Mesh_AreaProportional` | the seam's `mesh` light on an `AreaLightSource` mesh of triangles of very different areas (the bound light switched off on the receiver): the triangle counts pass a chi-square at the project's bound | US1-5, FR-011 |
| `LightKind_{Point,Spot,Distant}_AgreesWithShipped` | the seam C++ kind against the adapter running the shipped shader with the same parameters, at the same points: equal within the measured float difference (printed); **asserts a nonzero number of compared points** | SC-002 (cross-check) |
| `LightVisibility_Exact_{occluder,clear}` per hider | an opaque flagged occluder blocks the C++ rect light's sample: `EXACT`, transmittance 0; the emitter of a `mesh`/`boundarea` light never blocks its own sample | US5-1 |
| `LightVisibility_SelfShadowing` | `shadowspot`: `APPROXIMATE`, `valid false` against `EXACT`, `valid true` against `APPROXIMATE`, no probe traced (`traceRequestObserver` counts 0); `pointlight`: probed, `EXACT`; with an occluder in front of `pointlight` and of `distantlight` the transmittance is 0 (`EXACT`); a control: a flagged emitter of a `mesh`/`boundarea` light blocks when nothing is excluded and does not when its own identity is excluded | US5-2, US5-3 |
| `LightVisibility_MaxDepth` | with a **real hider** (not a double): a context at the option's maximum ray depth, an occluder in front of the sample: `APPROXIMATE`, `valid false` against `EXACT`, never `EXACT` with transmittance 1; below the limit the same scene answers `EXACT`, transmittance 0 (visibility.md "The depth rule") | FR-021, US5 |
| `LightService_ThreadIdentity_{reyes,zbuffer,raytrace}` (`light_service;determinism`) | the harness's recorder is mutex-guarded and keeps the first `numRealVertices` points of each batch; the compared entry count is greater than 0 and equals the expected count; the full recorded map (direct, visibility and emission, every kind) at `-t:1` equals `-t:4`, byte for byte, as maps keyed by (point key, light key, ordinal, k). These three take the default determinism set from 169 tests to 172 | SC-006, US6 |
| `LightService_FrameLights_MultiFrame` | a two-frame RIB: each frame's emission set is exactly its own lights; a third case whose first frame is refused by the transport pair check (gotcha 38) and whose second frame renders: the second frame's set holds no light of the refused one | FR-008 |
| `LightService_FrameLights_SessionLight` | a two-frame RIB with a `LightSource` before the first `FrameBegin` and one light in each frame: frame 1's set holds the session light once (it is both bound since the start and active) and its own light; **frame 2's holds the session light once and its own light**, and not frame 1's; a second case switches the session light off with `Illuminate` before frame 2's `WorldBegin`: it is absent from frame 2's set | FR-008, US4-5 |
| `LightService_NoRibRoute` | no file of `src/` **except `src/libshader/lights/lightSeam.*`** (and the one core call site that asks the provider, named in the test) names `setSeamLightProvider`; the test **fails when its scan reads no file** (an empty scan is a failure); `LightSource "point"` still fails as `Failed to find shader` | FR-027 |

## Documentation and inertness

| Test | Checks |
|---|---|
| `LightService_DocPaths` (`light_service`) | `LIGHT_SERVICE.md` quotes `OR_LIGHT_ABI_VERSION`, the version-history table and the measure table of light-service.md; `RENDER_ARCHITECTURE_REFERENCES.md` §4.3 and §13 name the guide; `CLOSURES.md`'s 041/042 lines read as settled (C-2). It reads developer documents only, never `docs/site` |
| the byte oracle (`specs/041-light-service/tools/oracle.py`) | 1144 scenes; images, files and hashes equal the starting tree's record (macOS and Linux) |
| every pre-existing test | green with no reference re-captured and no threshold changed; `-L architecture` with no new allowlist line; the sweep's entry list and results unchanged |

**Mutation runs (verified once, recorded in validation.md).** Each mutation below must make the named tests fail:

| Mutation | Tests that must fail |
|---|---|
| the adapter skips `refreshMovingDefaults` | `LightAdapter_MovingDefaults` |
| `restoreLightRun` skips `lightsExecuted` | `LightAdapter_StateRestored` |
| `visibility` reports `EXACT` for a self-shadowing light | `LightVisibility_SelfShadowing` |
| the selection draw is keyed with the light | `LightService_SubpathKeys` or `ThreadIdentity` (whichever the key change breaks); if neither fails, a test is added |
| `pdfDirect` uses a second expression | `LightKind_Rect_PdfAgreement` |
| `beginLightRun(forService)` leaves `freeLights` untouched (the service recycles the caller's cached nodes) | `LightAdapter_StateRestored` (entry contents) |
| the emission guard does not restore the state on an early exit | `LightBound_EmissionOutsideShading` |
| the emission run takes its keys from the current state | `LightBound_EmissionOutsideShading` |
| `beginFrame()` takes no snapshot | `LightService_FrameLights_SessionLight` |

## Counts

The table above names about 70 ctest entries before expanding per hider and per format, about 140 after. The tasks stage fixes the
exact list.
