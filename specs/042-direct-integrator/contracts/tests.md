# Contract: tests, labels, oracle, references (FR-037 to FR-041; SC-001 to SC-011)

Every test is seen red before its change and green after (Principle III, FR-039); a test that proves behaviour built in an earlier phase may instead be green on arrival with a recorded mutation that makes it fail (FR-039, amended 2026-12-15). No pre-existing threshold is widened, no test disabled, no
pre-existing reference re-captured. Builds and runs go through `~/.claude/bin/cpujob` at `-j4` at most (`-j2` for the sweep).

## 1. Labels

| Label | Contents | When |
|---|---|---|
| `direct` | every test of this spec except the opt-in ones | everyday run |
| `direct_matrix` | the matrix suite (section 2) | everyday |
| `direct_d20` | the deferral tests (`visibility-samples.md` section 8) | everyday |
| `direct_mis` | the MIS contract and agreement tests | everyday |
| `direct_parity` | `Parity_direct-*`, `Direct_PlasticVsClassic`, `Direct_DiffuseVsMatte` | everyday |
| `determinism` (anchored `^determinism$`) | `Direct_ThreadIdentity_{reyes,zbuffer,raytrace}`, `Direct_NetIdentity_{reyes,zbuffer,raytrace}` (`-P:2`) | default determinism set |
| `determinism-sweep` | `DeterminismSweep_direct-*` (section 5) | opt-in sweep |
| `direct-cost` | `Direct_Cost_*` (SC-010, the Phase 5 gate): time and peak RSS recorded, never pass/fail | opt-in |

## 2. The matrix suite (FR-040, SC-002)

One table, `tests/direct/matrix/cells.txt`, one row per cell, read by one driver (`tests/direct/matrix/run_cell.cmake`), one ctest test per
row named `DirectMatrix_<hider>_<integrator>_<material>[_<extension>]`:

```
# hider    integrator  material  extension            scene                         expect
reyes      classic     Surface   -                    matrix/surface.rib            image:equal-classic
reyes      classic     Bxdf      -                    matrix/bxdf.rib               image:substitute warn:"Bxdf .* substitute"
reyes      direct      Surface   -                    matrix/surface.rib            image:equal-classic
reyes      direct      Bxdf      -                    matrix/bxdf.rib               image:lit
photon     direct      Bxdf      -                    matrix/bxdf.rib               refuse:CODE_LIMIT nofile
...        (16 base cells: 4 hiders x 2 integrators x 2 materials)
reyes      direct      Surface   fallback-error       matrix/surface-error.rib      image:default-surface error:"surfacefallback" exit:-1
raytrace   direct      Bxdf      arealight            matrix/bxdf-arealight.rib     image:lit-soft-shadow
raytrace   direct      Bxdf      atmosphere           matrix/bxdf-fog.rib           image:atmosphere
raytrace   direct      Bxdf      interior             matrix/bxdf-interior.rib      image:lit notice:"volume shaders"
reyes      direct      Surface   closuremode-closures matrix/surface-closures.rib   image:equal-classic
reyes      classic     Surface   closuremode-closures matrix/surface-closures.rib   image:ir018
...        (extension rows: AreaLightSource, Interior/Exterior/Atmosphere, closuremode x3, fallback x3, Bxdf under classic, emissive)
```

Expectations: `image:equal-classic` (byte-identical to the same scene with `Integrator "classic"`), `image:lit` (the plane's centre block within
the closed-form tolerance of section 4, never black), `image:substitute`, `image:default-surface`, `refuse:<code>` with `nofile`,
`warn:`/`error:`/`notice:<regex>` matched once in the log, `exit:<n>` (every row that expects only a `warn:` or `notice:` also expects
`exit:0`: a notice is a warning and never sets `RiLastError`). A row whose run is neither its image property nor its diagnostic fails;
a black image where `lit` is expected fails. Photon rows: `classic` is today's behaviour (the photon map file exists), `direct` is the refusal.

## 3. The byte oracle (FR-038, SC-004)

`specs/042-direct-integrator/tools/oracle.py` (041's copy of the tool, the same as 052's apart from the spec number, with this spec's scene list: every scene of the existing suites, the `-slo` variants,
the data files and hashes 052 covered), run on a build of the starting tree `3a332e31` and on the spec tree, macOS and Linux, after the
foundational phase and before the final validation. Result: zero differing outputs. Plus the everyday run
(`ctest -LE 'determinism-sweep|gi_determinism_long' -j4`), `-L '^determinism$'` and the sweep, each equal to the starting tree's.

## 4. Numeric checks and tolerances

| Test | Measures | Tolerance |
|---|---|---|
| `Direct_PointLightClosedForm_{reyes,zbuffer,raytrace}` | a `Bxdf "diffuse"` plane under a point light: `Kd * I cos / r^2` | float rounding, recorded at first measurement |
| `Direct_DiffuseVsMatte_{hider}` | `Bxdf "diffuse"` against `Surface "matte"` (Ka 0), same lights | equal within rounding for delta lights (FR-012) |
| `Direct_BoundQuadIrradiance_{hider}` | the 057 probe's closed form | 4 sigma over 30 seeds, recorded |
| `Parity_direct-diffuse-{reyes-zbuffer, reyes-raytrace, zbuffer-raytrace}` | `test_hider_parity`, 8 x 8 block average | from the measured run-to-run noise (039), recorded, never widened |
| `Direct_PlasticVsClassic_Diffuse` | `Ks 0`: equal to `plastic.sl` (Ka 0) | as `DiffuseVsMatte` |
| `Direct_PlasticVsClassic_Full` | the full material | recorded at its first measurement (Phase 3); that task stops for the maintainer's approval; never widened afterwards (decided 2026-12-15, M6 A) |
| `Direct_MisAgreement` | SC-008 | 4 sigma over 30 seeds; MIS variance lower |
| `Direct_Emission_*`, `Direct_Presence_*`, `Direct_Holdout_*` (test Bxdf tables registered with `registerBxdf`; not `cldbl`, which feeds no tree to `direct`) | US6 hand-computed values | float rounding |

Scenes avoid implicit surfaces (#144), depth of field (#166), `gather()` with a category (#202).

## 5. Determinism

`Direct_ThreadIdentity_<hider>`: `-t:1` against `-t:4`, byte for byte, one scene per hider with a classic point light, a bound quad light, a
transparent `Bxdf` layer and motion (reyes strata). `Direct_NetIdentity_<hider>`: the same scenes local against `-P:2`. Sweep entries
`DeterminismSweep_direct-<scene>-<hider>-<format>`: 6 scenes (diffuse, plastic, arealight, emissive, transparent, motion) x 3 camera hiders x 2
light-shader formats (`.rslo`, `.slo`) = 36 new entries (the sweep goes from 1028 to 1064); generated by
`specs/042-direct-integrator/tools/gen_scenes.py`.

## 6. Documents (FR-041, SC-011)

`Direct_DocPaths` (`tests/direct/check_doc_paths.cmake`) reads `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md` and compares: the integrator version and
history table with `integratorAbi.h`; the cell-rule table with `estimator-and-cells.md` section 2; the measure table with `mis-pdf.md` section 1
and `misContract.h`'s names; the sample sites with `sampling.h`; every repository path quoted. A mutation run (`Direct_DocPaths_Mutation`)
breaks each compared item in a scratch copy and must fail. `LightService_DocPaths` (light ABI 1.1.0 row), `Shade_DocPaths`
(`kRendererServicesVersion`), `PluginAbi_DocPaths` and `Closure_DocPaths` keep passing with their documents updated in step.

## 7. Existing tests whose expectations move

No image, data file or hash under `classic`. **Nine existing files move by construction**, each pre-approved by the maintainer on 2026-12-15 and
recorded by the implementer in `validation.md`: two by decision M8 (the rest of this paragraph), three pin edits that M2 and M3 cause (tasks T054a,
T054b, T056a) and four more that the 1.1.0 and 2.1.0 steps cause (analyze Q1 A: tasks T043a, T054c, T054d, T058a); the last two paragraphs of this section list them. **One reference moves by construction**: `tests/unit/scene_interface/reference/declared_set.txt`
(`variables 126` -> `127`, one appended line `v 126 surfacefallback type=9 ...`), because FR-017's token is pre-declared, as spec 054's
`camerahits` and spec 035's `closuremode` moved it; it is re-captured once with the program `capture_scene_interface_declared_set`; pre-approved by
the maintainer on 2026-12-15 (M8), and the implementer records the re-capture in `validation.md`. **One test file moves by construction**: `tests/lights/check_doc_paths_mutation.cmake:160-163` mutates the
literal sentences "The light ABI version 1.0.0 is the current one" and "| 1.0.0 | Spec 041." of `LIGHT_SERVICE.md`; when the guide states 1.1.0
the first REPLACE no longer matches, so the mutation run's first literal moves to the 1.1.0 sentence (the second keeps checking the 1.0.0 row),
pre-approved with M8 (2026-12-15) and recorded in `validation.md` by the implementer. **Any other re-capture or test edit still stops for
the maintainer.** **`Shade_DocPaths`** (`tests/rslshade/check_doc_paths.cmake:363`, `:414`) requires `SHADING_LIBRARY.md`, `NEWS.md` and
`ChangeLog.md` to state the header's `kRendererServicesVersion`: with 2.10.0 the guide's sentence is updated and NEWS and ChangeLog gain the
042 entry that names 2.10.0 (documents only, no test edit). The documents whose quoted versions move (`LIGHT_SERVICE.md`, `SHADING_LIBRARY.md`, NEWS, `PLUGIN_ABI.md`, `CLOSURES.md`)
are edited in step with the headers; no test expectation changes for them. **Three pin edits follow by construction from M2 and M3** (pre-approved
2026-12-15, tasks-stage Q1 a; the same recording rule; each edit changes only the pinned version or size and adds a dated comment naming the decision):

| Test file | Pins | Moves because | Task |
|---|---|---|---|
| `tests/lights/light_layout_c17.c` | `OR_LIGHT_ABI_VERSION == 1.0.0` (line 11) and `sizeof(OrLightKindTable) == 104` (line 29) | light ABI 1.1.0 appends `evalDirect` (M3): 1.1.0 and 112 on LP64 (104 plus one pointer; confirmed from the header when edited) | T054a |
| `tests/lights/test_light_abi_layout.cpp` (`LightAbi_Layout`) | the version and its minor (lines 41 to 45), the pinned sizes and offsets after them | the same step | T054b |
| `tests/lights/test_light_no_services_step.cpp` (`LightService_NoServicesStep`) | `kRendererServicesVersion` 2.9.0 (the `static_assert` and three runtime checks) | services 2.10.0 (M2) | T056a |

**Four more edits follow by construction from the 1.1.0 and 2.1.0 steps** (pre-approved 2026-12-15, analyze Q1 A; the same recording rule; each changes
only what the step moves and adds a dated comment naming the decision):

| Test file | Pins | Moves because | Task |
|---|---|---|---|
| `tests/lights/check_doc_paths_mutation.cmake`, mutations `version` and `history_row` (lines 122 to 127) | the header at 1.0.0 and 1.1.0 as "the next version" | with the header and the guide at 1.1.0 the first is a no-op (`FATAL_ERROR`) and the second passes the check it must fail: both retarget to 1.2.0 and their expected text follows | T058a |
| `tests/lights/test_light_registry.cpp` (`newerMinor`, line 106) | `OR_ABI_VERSION(1, 1, 0)` as "a newer MINOR", expecting one warning | at 1.1.0 it is the host's own version and loads without a word: it becomes `OR_ABI_VERSION(1, 2, 0)` | T054d |
| `tests/unit/registry/integrator_doubles.cpp` (`tableK`, lines 126 to 137) | a positional `OrIntegratorTable` initialiser ending at `finish` | the new trailing `render` member: `-Wmissing-field-initializers` under `-Wall -Wextra -Werror`; one trailing `nullptr` (edited only if the build reports it) | T043a |
| `tests/lights/light_registry_testkind.cpp` (lines 65 to 78), `tests/lights/test_service_selection.cpp` (lines 76 to 78) | positional `OrLightKindTable` initialisers ending at `evalEmission` | the new trailing `evalDirect` member: the same warning; one trailing `nullptr` each (edited only if the build reports it) | T054c |

If any other existing test is found to pin a value this spec moves (for example an exact declared-set count), the implementer stops and asks
before editing it, one by one (tasks T042 and T016).

## 8. Converge amendments (2026-12-17): what the tests are and are called, as built

The contract above was written before the code; these are the places where the tests differ from its text, each recorded in `validation.md` when it happened. Nothing here changes behaviour.

1. **Names carry the hider.** A row the contract names once exists per camera hider where the property is per hider, so its ctest name ends `_<hider>` (`Direct_MisAgreement_{reyes,zbuffer,raytrace}`, `Direct_Mis_{hider}`, `Direct_Mis_DeltaLobe_{hider}`, `Direct_Mis_NoEvalDirectNotice_{hider}`, `Direct_Emission_{hider}`, `Direct_Holdout_Full_{hider}`, ...). A row that only exists on the raytrace hider carries `_raytrace` (`Direct_Hits_{CameraHitsHits,SecondaryHit,PointHit,CellFallbackHit,VolumeNotice}_raytrace`, `Direct_Holdout_Full_raytrace_hits`, `Direct_Holdout_Full_CellFallback_raytrace`), and the sub-case of the option follows it (`_hits`).
2. **The matrix expectation vocabulary** is what `tests/direct/matrix/run_cell.cmake` implements (its header is the one description): the section 2 words except `image:ir018` and `refuse:CODE_LIMIT`, plus `image:as-plain`, `image:lit-soft-shadow`, `image:atmosphere`, `file:<name>`, `centre:`, `tol:` and `shadow:`. IR-018 has no matrix row (it needs a closure-capable Surface, which `orender` cannot load: its cell is `Cell_Classic_Surface_Closures_<hider>`), `image:ir017` is `image:as-plain` plus the stated warnings, `refuse:CODE_LIMIT` is checked as the refusal text (`orender` prints it without the code and exits 255; the code itself is checked in process by `Direct_PairRefused_*`), `exit:-1` is 255, IR-026's warning reads `Bxdf "<name>" is bound and no closure consumer is installed` (it does not contain the word "substitute"), and a scene with no `LightSource` carries the default ambient light, which `direct` skips with one warning (exit 0).
3. **Tests that were not added as named.** `test_thread_identity_grids.cpp` does not exist: `Direct_{ThreadIdentity,NetIdentity}_{reyes,zbuffer}` run the hider-agnostic `test_thread_identity_raytrace` checker over the grid scenes. `-L raster` is not a label of this tree. `Direct_DiffuseVsMatte_{reyes,zbuffer}` are sections of the existing `test_closed_forms`, with the label `direct_parity`. Added beyond the contract: `Plan_Classic_BxdfNoConsumer`, `DirectMatrix_Driver_FailsOnAbsent`, `specs/042-direct-integrator/tools/measure_parity_noise.py`.
4. **The thresholds file** `tests/direct/parity/thresholds.txt` holds the `Parity_direct-diffuse-*` rows and the diffuse-only `PlasticDiffuse-<hider>` rows, rule `max(1.0, ceil_0.05(mean + 4 sigma))` over the pooled noise of the pair's two hiders (29 seed pairs each), written before the measurement; `Direct_PlasticVsClassic_Full_*` reads `plastic_full_tolerance.txt` (20.0), never `thresholds.txt`. The soft-shadow property of FR-022 is a ratio of the centre block with the flagged plate to the scene without it, 0.45 to 0.85 (measured 0.685 on all three hiders).
5. **zbuffer.** It does not read `CRenderer::flags` for the deep-shadow test (`directBucket = integratorRenders()`; the hider provides no `deep-shadow-output`, so a deep-shadow frame never reaches it), it refuses arbitrary output variables at the base (the zbuffer row of `Direct_AovChannels` asks for the colour display only), its matte branch keeps the depth and writes colour (0, 0, 0) since GitHub #364 (alpha stays 1: #367), and `Direct_PairRefused_{reyes,zbuffer}` render for every hider but `photon`.
6. **The secondary-hit rows** (`Direct_Hits_SecondaryHit_raytrace`) compare with the closed form of the plane, as the primary rows do, at the primary rows' bound (1.5e-4 relative). They compared with a classic render of the same scene from 2026-12-16 until the classic `trace()` ray's per-pixel shift (GitHub #362) was fixed; the `dr-secondary-*-classic.rib` scenes are gone. The `environment()` row takes `PixelSamples 64 64` (its ray is jittered: the worst pixel falls with the samples).
7. **Implicit surfaces** are no longer excluded from the scenes (section 4 listed #144): `Direct_Holdout_Full_CellFallback_raytrace` uses spec 037's implicit fixture module for a surface that has no cell, so its camera hit takes the per-hit fallback under the default `camerahits` `cells`, with a full-holdout Bxdf, and equals the `Matte 1` frame bit for bit (pins `CHider::shadeCameraHits` on the cell fallback path; its mutant, `CCellShader::shadeHits` calling `object->shade` in its place, turns it red and leaves `Direct_Holdout_Full_raytrace_hits` green).
8. **Cost runs** (`Direct_Cost_*`, label `direct-cost`): `tests/direct/cost/` and `run_cost.cmake`, configured only with `-DOPENRENDER_042_COST_TESTS=ON`; they record the median wall time and the largest peak resident set size of three runs and never pass or fail on them.
