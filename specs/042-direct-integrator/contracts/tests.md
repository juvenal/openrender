# Contract: tests, labels, oracle, references (FR-037 to FR-041; SC-001 to SC-011)

Every test is seen red before its change and green after (Principle III, FR-039). No pre-existing threshold is widened, no test disabled, no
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

`specs/042-direct-integrator/tools/oracle.py` (052's tool with this spec's scene list: every scene of the existing suites, the `-slo` variants,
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
| `Direct_Emission_*`, `Direct_Presence_*`, `Direct_Holdout_*` (cldbl vehicle, 035) | US6 hand-computed values | float rounding |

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

No image, data file or hash under `classic`. **One reference moves by construction**: `tests/unit/scene_interface/reference/declared_set.txt`
(`variables 126` -> `127`, one appended line `v 126 surfacefallback type=9 ...`), because FR-017's token is pre-declared, as spec 054's
`camerahits` and spec 035's `closuremode` moved it; it is re-captured once with the program `capture_scene_interface_declared_set`; pre-approved by
the maintainer on 2026-12-15 (M8), and the implementer records the re-capture in `validation.md`. **One test file moves by construction**: `tests/lights/check_doc_paths_mutation.cmake:160-163` mutates the
literal sentences "The light ABI version 1.0.0 is the current one" and "| 1.0.0 | Spec 041." of `LIGHT_SERVICE.md`; when the guide states 1.1.0
the first REPLACE no longer matches, so the mutation run's first literal moves to the 1.1.0 sentence (the second keeps checking the 1.0.0 row),
pre-approved with M8 (2026-12-15) and recorded in `validation.md` by the implementer. **Any other re-capture or test edit still stops for
the maintainer.** **`Shade_DocPaths`** (`tests/rslshade/check_doc_paths.cmake:363`, `:414`) requires `SHADING_LIBRARY.md`, `NEWS.md` and
`ChangeLog.md` to state the header's `kRendererServicesVersion`: with 2.10.0 the guide's sentence is updated and NEWS and ChangeLog gain the
042 entry that names 2.10.0 (documents only, no test edit). The documents whose quoted versions move (`LIGHT_SERVICE.md`, `SHADING_LIBRARY.md`, NEWS, `PLUGIN_ABI.md`, `CLOSURES.md`)
are edited in step with the headers; no test expectation changes for them. If any existing test is found to pin a value this spec moves (for
example an exact declared-set count), the implementer stops and asks before editing it, one by one.
