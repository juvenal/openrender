# Validation record: spec 060 (one traced shadow() for every shader type, GitHub #286)

Written during implementation; each phase adds to it. Phase 1 (baselines) fills the sections below up to "Baseline failing sets".

## Starting tree, baseline hash and overlap state

- Base: master `13f58c75263b26cb1ba917b68d1ef27fa0ab67f6` (`git rev-parse 13f58c75`), the baseline hash read by T162 and T164.
- Branch tip at Phase 1: `2361b6f7ad2d8a810509a95e9a1d4449eb972c3f`.
- `git merge-base --is-ancestor 13f58c75 HEAD`: succeeds. `git diff --stat 13f58c75 HEAD -- . ':(exclude)specs' ':(exclude).specify'`: empty.
- `git status --short` at the start: empty (clean). During Phase 1 only files under `specs/060-shadow-consistency/` change.
- Spec 058 overlap (read-only, T003): `058-camera-ray-type` is at `275b1103 docs: spec 058 re-baselined on master 13f58c75`;
  `git diff --stat master...058-camera-ray-type -- src/libshader/shading/shading.cpp src/libshader/shading/executeMisc.cpp` is empty (058 has changed
  neither file at this point), so the overlap named in plan.md is still only prospective.
- Build: Release, configured with `cmake -B build -S . -DCMAKE_BUILD_TYPE=Release` (vcpkg through `VCPKG_ROOT=/Users/juvenal/.vcpkg`,
  `VCPKG_INSTALLED_DIR=/Users/juvenal/.cache/vcpkg-installed/openrender`). One `cmake --build build --config Release -j4` through
  `cpujob s060-build0-all` (log `build/start-tree-build.log`): exit 0, no compiler error, no first-party compiler warning (23 `ld:` linker
  messages only: duplicate-library notes and the orender-wire Swift 13.3/13.0 deployment note, both present on master). The plan's per-target
  chunking was not needed: the incremental build finished inside one cpujob run (queue wait included), well under `CPUJOB_TIMEOUT`.

## T003 anchors (file and function, this tree)

| Anchor | Where |
|---|---|
| `SHADOWEXPR_PRE`, `SHADOWEXPR`, `SHADOWEXPR_POST` | `src/libshader/shading/shaderFunctions.h` (1984, 2002, 2068; empty definitions at 2089 to 2092 for the init variant) |
| `CShadingContext::jitEnvironment` | `src/libshader/shading/shading.cpp:3632` (decl `shading.h:850`; caller `rslOps.cpp:2110`) |
| `op_shadow_f_v3`, `op_shadow_c_v3` | `src/libshader/shading/rslOps.cpp:2151`, `:2156` (decl `rslOps.h:451-452`; emitted by `llvmEmitter.cpp:3027`) |
| `traceTransmission` | `src/libshader/shading/executeMisc.cpp:696` (callers `giFunctions.h:99`, `:111`; `shading.cpp:3771`) |
| `CShadedLight` | `src/libshader/shading/shading.h:112` |
| Five light-save sites (R2) | `saveLighting` in `execute.cpp:58`; `ILLUMINATEEND_PRE` `shaderOpcodes.h:309`; `SOLAREND_PRE` `shaderOpcodes.h:460`; `jitIlluminateEnd` `shading.cpp:2774`; `jitSolarEnd` `shading.cpp:2930`; the ambient sites in `shading.cpp` (`callAmbient` 2347, `prepareAmbient`) and `execute.cpp` (`runAmbientLights` 399); `photon.cpp` |
| `SOLAR1EXPR_PRE`, `SOLAR2EXPR_PRE` | `shaderOpcodes.h:367`, `:400` |
| `jitSolar0Begin`, `jitSolarBegin` | `shading.cpp:2899`, `:2849` |
| `CEnvironmentLookup`, `CTraceLookup` | `shaderPl.h:121`, `:108` (`shaderPl.cpp:270` ...) |
| `textureOptions()` | `shading.cpp:809` |
| `TextureOpt` | `src/ri/texture/textureSystem.h:70` |
| `noteObject` | `src/ri/render/rendererFrame.cpp:47` |
| `SShaderParameterHooks` | `src/ri/state/shaderParameterHooks.h:34` |
| `CTextureSystem::handle` | `src/ri/texture/textureSystem.cpp` (the re-entry assert at 89) |
| `CTiffImageInput::readImage` | `src/ri/texture/imageInputTiff.cpp:114` |
| `sourceFormat` | `src/ri/texture/imageInput.cpp:66` |
| `CIlluminationLoop::getCode` | `src/libshader/compiler/expression.cpp:2524` |
| `CBuiltinExpression::getCode` | `src/libshader/compiler/expression.cpp:1378` |
| `SLO_FORMAT_MINOR` | `src/common/sloFormat.h:45` = 1 (`SLO_FORMAT_MINOR_BASE` 0) |
| `kRendererServicesVersion` | `src/libshader/shading/rendererServices.h:188` = {2, 7, 0} (as expected) |
| Callers of `CHider::traceRayImpl` (R17) | `src/ri/hiders/trace.cpp`: the first-pass loop of the bundle trace (line 78), the continuation loop (249), `CHider::traceRay` (322, after `probeRefused`); `src/ri/hiders/photon.cpp:637` (the photon bounce). Exactly the bundle continuation rays, the gated single-ray probe and the photon bounce; `CRaytracer::probeDepth` reaches it through `CHider::traceRay`. |

All anchors found; none missing.

## Clang-format table (T004)

`git show HEAD:<file> | clang-format --assume-filename=<file> --dry-run -Werror` (clang-format 23.1.6, the repo's `.clang-format`).

Clean (may be formatted; they are edited by hand in their own style anyway if a hunk would disturb it): `src/libshader/compiler/rslo.cpp`,
`src/libshader/compiler/expression.cpp`, `src/libshader/compiler/builtinTables.cpp` (generated, never hand-edited), `src/common/sloFormat.h`,
`src/ri/state/shaderParameterHooks.h`.

Not clean (edited by hand, never reformatted): `shaderFunctions.h`, `shaderOpcodes.h`, `execute.cpp`, `shading.h`, `shading.cpp`, `shaderPl.h`,
`shaderPl.cpp`, `shader.h`, `shader.cpp`, `sloLoader.cpp`, `shaderParameters.cpp`, `rslOps.h`, `rslOps.cpp`, `executeMisc.cpp` (all
`src/libshader/shading/`), `src/libshader/compiler/rslo.h`, `llvmEmitter.cpp`, `src/ri/state/attributes.h`, `attributes.cpp`,
`src/ri/render/rendererFrame.cpp`, `src/ri/hiders/photon.cpp`, `src/ri/hiders/trace.cpp`, `src/ri/texture/textureSystem.h`, `texture.cpp`,
`textureSystem.cpp`, `imageInputTiff.cpp`, `imageInput.cpp`, `texmake.cpp`.

Not applicable: `rslo.y` and the generated parsers (noted, not formatted), `.sl` shaders and CMake files.

## T005 Linux tree check

Read-only, run by the coordinator at 22:25 host time (the host was unreachable from this Mac earlier in Phase 1): `ls -d /home/juvenal/Projects/Development/CLI/openrender-060`
returned `ls: cannot access '/home/juvenal/Projects/Development/CLI/openrender-060': No such file or directory`. The tree is absent, as predicted. Nothing on the host was created,
changed or deleted, and `openrender`, `openrender-029` and `openrender-038` were not touched.

## Starting-tree artifacts (T008) and the M9 "before" compile (T009) (taken on master 13f58c75)

`build/start-tree/` (untracked, under `build/`): the 59 `.slo` and 59 `.rslo` of `build/shaders/`, a copy of `build/src/oshader/oshader`
(the reference compiler for T092 and the compiler tests), `op_symbols.txt` (261 exported `op_*`/`rsl_*` symbols of `libRSLRuntime.dylib`, from
`nm -gU`) and `versions.txt`: `kRendererServicesVersion{2, 7, 0}` and `SLO_FORMAT_MINOR 1`.

`specs/060-shadow-consistency/tools/oshader_all.py` (standard library, `python3 -I`, no git) compiles every `.sl` under `shaders/` and `tests/` (431 sources)
to `.rslo` and `.slo` with `-I shaders/includes`, the shader's directory and `tests/shaders/probes`. Run with `build/start-tree/oshader`:
`specs/060-shadow-consistency/tools/m9-before.json`. Result: 862 compiles (431 x 2), 766 succeed, 96 fail, all in directories of deliberately
bad or environment-dependent fixtures: `tests/rslcompile/fixtures/{bad,pp,rsl2,diag}` and `tests/rslcompile/corpus` (negative-compile fixtures),
`tests/plugins/shadeop` (needs the shadeop module on the search path the test sets). No shipped shader (`shaders/`), probe
(`tests/shaders/probes/`) or other suite shader fails. Four compiles print a warning, all of them existing diagnostics of negative fixtures
(`tests/rslcompile/corpus/warn.sl`, `tests/rslcompile/fixtures/pp/warnings-only.sl`, both formats). T093 compares this file with the "after" run.

## FR-006 and FR-010 inventories (T014)

`specs/060-shadow-consistency/tools/inventory.py` (standard library, `python3 -I`, no git; run from the worktree root) output, verbatim:

```
tests/closures/shaders/cl_gate_probe.sl:79 (d) traced shadow() in a surface shader outside an illuminance block
tests/shaders/probes/jit_pl_envshadow_probe.sl:31 (d) of unknown name (could be traced) shadow() in a surface shader outside an illuminance block
tests/shaders/probes/solar0_light.sl:6 (c) solar() with no argument
tests/shading_contract/replay/shaders/replay_shadow.sl:14 (a) shadow() point argument is `Ps + vector(0.1, 0.2, -0.3)` (call: shadow("raytrace", Ps + vector(0.1, 0.2, -0.3), "samples", 4, "bias", 0.03, "samplecone", 0.05))
tests/shading_contract/shaders/cm_hook_solar0.sl:4 (c) solar() with no argument
tests/shading_contract/shaders/cm_hook_solar2.sl:4 (c) solar(axis, angle) with a non-zero angle
tests/visual/shaders/shadow_afterloop_surface.sl:8 (d) traced shadow() in a surface shader outside an illuminance block
tests/visual/shaders/shadow_afterloop_surface.sl:9 (d) traced shadow() in a surface shader outside an illuminance block
tests/visual/shaders/shadow_nolight_surface.sl:7 (d) traced shadow() in a surface shader outside an illuminance block
tests/visual/shaders/shadow_nolight_surface.sl:8 (d) traced shadow() in a surface shader outside an illuminance block
# plain shadow() calls: Ps=15 P=10
# findings: 10
```

Against plan.md's inventory:

- (a) The only `shadow()` that passes a point other than `Ps`/`P` is `replay_shadow.sl` shape 2, as the plan says. 15 calls pass `Ps` and 10 pass `P`.
- (b) No `solar` block reads `L` (as a length or otherwise), as research R4 says.
- (c) `solar()` with no argument: `solar0_light` (photon tests), `cm_hook_solar0` (hook only). `solar(axis, angle)` with a non-zero angle: `cm_hook_solar2` only (hook only).
  Every other `solar` on the camera path has angle 0. As the plan says.
- (d) A traced `shadow()` in a non-light shader outside `illuminance`: the four call sites of the two #236 exceptions (`shadow_afterloop_surface` lines 8 and 9,
  `shadow_nolight_surface` lines 7 and 8: the two-each of H2), plus `cl_gate_probe` line 79 (edited at T050, as H1 says) and `jit_pl_envshadow_probe`
  line 31 (its shadow name is a parameter, not a literal: a pinned probe of the optional parameter list, run with a texture name or "raytrace" by its scenes).
  Differences from the plan: none. `jit_pl_envshadow_probe` passes its map name as a parameter (research R9 already says so), and the new warning fires only for
  the string literals "raytrace" and "shadow", so it stays silent there; T093 confirms it.
  The shadow-map calls in surface shaders outside `illuminance` (`cl_shadow_after`, `cl_shadow_last`, `texture_substitute_shadow_f{,_pl}`) are not traced and not listed.

## Baseline failing sets (T010 to T012), macOS, starting tree (taken on master 13f58c75)

All through `~/.claude/bin/cpujob s060-base-<x> ctest --test-dir build ... --output-on-failure`; logs in `build/baseline-logs/` (untracked).

| Guard | Command (after `ctest --test-dir build`) | Result |
|---|---|---|
| G1 architecture | `-L architecture -j4` | 47 of 47 pass |
| G2 pinned bytes | `-R 'Shaders_BytesUnchanged\|ShaderCompilerImmutability\|Compiler_Bytes137\|Sloinfo_Output137\|ShaderMetadata_Shipped' -j4` | 5 of 5 pass |
| G3 probe depth | `-L probe_depth -j4` | 8 of 8 pass |
| G3 shadow 236 | `-L shadow236 -j4` | 34 of 34 pass |
| smallscale (#291) | `-L smallscale -j4` | 10 of 10 pass |
| volume | `-L volume -j4` | 234 of 234 pass |
| light_globals | `-L light_globals -j4` | 68 of 68 pass |
| arealight | `-L arealight -j4` | 272 of 272 pass |
| cellshading | `-L cellshading -j4` | 103 of 103 pass |
| closuremode | `-L closuremode -j4` | 59 of 59 pass |
| shading_parity | `-L shading_parity -j4` | 749 of 749 pass |
| spec 026 replay (M5 baseline) | `-R 'ShadingContract_TraceReplay_' -j4` | 8 of 8 pass |

Failing set of every guard: empty.

Everyday run (T011): `-LE 'determinism-sweep|gi_determinism_long'` lists 2449 tests (`ctest -N`); run in five `-I` chunks of at most 500 positions at `-j4`
(`-I 1,500`, `501,1000`, `1001,1500`, `1501,2000`, `2001,2500`; the chunks `2501,3000` and `3001,3500` hold no test): 501, 500, 500, 500 and 449 tests
(2450 test runs against 2449 listed: ctest's `-I` range includes both ends, so one boundary test ran in two chunks), **all 2450 passed, 0 failed**. Chunk times
126 s, 376 s, 113 s, 53 s, 660 s. The known failures did not occur on this run: `TextureTile_RenderByteIdentical` (#45) passed on macOS, and the intermittent
`ShadingContract_RealAnswersInterp_Messages`/`_MessageRequests` crashes did not recur. The failing set is empty; this is the starting tree's reference for SC-009.

Determinism sweep (T012): `-L '^determinism-sweep$'` lists 915 entries (the expected count), run as `-I 1,320`, `321,640`, `641,960` at `-j2` (320, 320 and 275 entries,
397 s, 170 s and 100 s): **915 of 915 pass**. The failing set is empty.

## Spec 054's oracle on the starting tree (T013, case A, M3) (taken on master 13f58c75)

Records live under `specs/060-shadow-consistency/oracle/`, not `tools/oracle-before/`: `oracle/before-macos.json` (the record), `oracle/excluded-scenes.txt` (a copy of spec 054's).
The tool is `tools/oracle.py`, a copy of spec 054's (nothing under `specs/054-shading-rate-all-hiders/` is edited).

**Deviation from the T013 copy instruction, approved by the maintainer through the coordinator.** The copy is not byte-identical to spec 054's tool apart from its
spec-directory constant: besides `SPEC` (now spec 060) and the scratch prefix (`060-oracle-`), `env_for_render()` adds four directories to `SHADERS`, each
behind the existing `os.path.isdir` filter: `build/tests/visual/lightglobals/{rslo,slo,mix-rslolight,mix-slolight}`. Spec 054's tool predates spec 059's
`lg_*` shaders: without them all 68 `examples/rib/tests/lightglobals-*` scenes exit 255 and the oracle compares only the error path. This is the same change
the maintainer approved for spec 058's copy (`diff` of the two `tools/oracle.py` copies: spec name, `SPEC` and scratch prefix only). Before recording, one
scene (`examples/rib/tests/lightglobals-atmosphere-lit-raytrace-slo.rib`) was rendered with that environment through the tool (`--record lgproof --scenes <one scene>`):
`exit 0` and its `.tif` written, so the shader is found (the proof record was deleted afterwards).

Record: `~/.claude/bin/cpujob s060-oracle-before python3 -I specs/060-shadow-consistency/tools/oracle.py --record before --jobs 2 --resume specs/060-shadow-consistency/oracle/before.resume`
(one job, 223 s of rendering, exit 0; the resume checkpoint was deleted afterwards).
**1038 scenes** recorded (reyes 475, raytrace 390, zbuffer 156, photon 17), not 925: 925 was spec 054's count; spec 057's, 035's, 059's and later scenes
joined. All 68 `lightglobals-*` scenes render (`exit 0`). **14 scenes exit 255**, exactly the 14 that also fail in every spec 054 macOS record (`base`, `sync2`, `sync3`, `sync4`):
`examples/rib/{bowl,bunny,gumbo,killeroo,teapot,vasegallery,woodpot}.rib` (the models' archives), `examples/rib/tests/csg-malformed-bogus-operation.rib`,
`csg-malformed-nested-in-primitive.rib`, `csg-malformed-unmatched-solidend.rib`, `csg-procedural-missing-archive.rib` (deliberately malformed), `tests/gi_determinism/scenes/miss-probe{,-slo}.rib`
and `tests/shading_contract/scenes/sit_row5_shadow_implicit_primitive.rib`. No timeout. No Linux record exists yet (T164).

## Site page images, before (T015)

The page images are not in this tree (they and their scenes live on the unmerged branch `docs/hugo-viewport`: `docs/site/static/images/scenes/`). The two scene
sources and `softdistant.sl` were read from that branch (`git show docs/hugo-viewport:...`, nothing checked out or edited there) into
`specs/060-shadow-consistency/tools/page-scenes/`: `raytraced-shadows.rib` (frames: `raytraced-shadow-opaque`, `raytraced-shadow-opacity`, the shipped `shadowdistant`
with `shadowname "raytrace"`) and `soft-raytraced-shadows.rib` (`soft-shadow-1-sample`, `soft-shadow-64-samples`, `softdistant.sl` compiled with `oshader`).
`tools/page_images.sh <label>` (run through `cpujob s060-page-before sh specs/060-shadow-consistency/tools/page_images.sh before`) renders both scenes with the
README of those scenes' environment (`SHADERS=".:build/shaders"`, `DISPLAYS=build/src/display/file`) and writes the SHA-256 of each tif
(the page image is its PNG conversion) to `tools/page-images-before.sha256`:

```
40fcdf1f14d248017f4fd8192190e9332af892f06a11d1cabab4af52bcee6d28  raytraced-shadow-opaque.tif
9d4d3e8f1f0a1e1021219e8a1c8c8495f532af750879ded3f154077220e03ac1  raytraced-shadow-opacity.tif
967d302f89205e7c23d1b0cd6521f7423c91fdab2b9165f01e67742ec0779e14  soft-shadow-1-sample.tif
960cbc6d62411c324b465a6a0cf4c025579aec4642cbb47c736019ae52326760  soft-shadow-64-samples.tif
```

Both renders ended with empty logs (no warning). The run-to-run stability of these hashes has not been checked a second time yet (T146 compares "after" with them;
a moved hash there is re-rendered once on this tree before it is reported).

## Debug JIT-off tree for #148 (T016)

`~/.claude/bin/cpujob s060-dbg-config cmake -B build-debug -S . -DCMAKE_BUILD_TYPE=Debug -DOPENRENDER_ENABLE_JIT=OFF`, then one
`~/.claude/bin/cpujob s060-dbg-build cmake --build build-debug -j4` (log `build-debug/build.log`, 816 compile and link steps): exit 0, no compiler error, no first-party
compiler warning (19 `ld:` linker messages only, as in the Release tree). `build-debug/` is gitignored. Built on the starting tree; no test has been run in it yet
(M7 runs in Phase 2).

## Architecture check at the end of Phase 1

`~/.claude/bin/cpujob s060-p1-arch ctest --test-dir build -L architecture -j4 --output-on-failure`: see "Phase 1 gate" below.

## Red evidence per phase

### Phase 2: the red-tests convention (T020)

`OPENRENDER_060_RED_TESTS` (default OFF, `tests/CMakeLists.txt`, next to the other specs' options, before `add_subdirectory(shadow)`; maintainer decision D1, M4 of the analyze stage).
A test that is red on the production code of its phase is registered behind it: a family of generated probes by listing it in `SHADOW_GUARDED_FAMILIES` in `tests/shadow/CMakeLists.txt`
(now `surface trans solarlen`; the phase that makes a family green removes its name, T061 for the last), or, for a test that cannot compile until its production header or member exists
(the unit tests of T034, T054 and T105), in its own executable inside `if(OPENRENDER_060_RED_TESTS)`, where "red" means "not built yet" and is recorded as such, so a red-evidence build never
fails for the other tests. The option is ON only in a phase's red-evidence configure (and by hand) and OFF for its green run; it and the list are deleted at T138. With the option OFF
the committed tree registers none of the 144 `Shadow276_*` probes (`ctest -N -L shadow276`: 0 tests).

### Phase 2, M1: the `Shadow276_*` probes on the starting production code (T024)

`~/.claude/bin/cpujob s060-m1-config cmake -B build -S . -DOPENRENDER_060_RED_TESTS=ON`, `~/.claude/bin/cpujob s060-m1-build cmake --build build -j4` (exit 0), `~/.claude/bin/cpujob s060-m1 ctest --test-dir build -L shadow276 -j4 --output-on-failure`:
**144 tests, 48 pass, 96 fail** (log `build/m1.log`). The 144 are the 18 cases of `tools/gen_scenes.py` x four hider tags (`raytrace` with `camerahits` "cells", `raytracehits`, `reyes`, `zbuffer`) x `rslo`/`slo`;
the 40 fix/276 probes are the unit-less `surface_*`, `trans_*` and `solarlen_*` cases with the tags `raytrace` and `reyes`, the other 104 are 060's (the `hits` and `zbuffer` variants and the
`_u05`, `_u15`, `_u10` distances of SC-001). Every case gives the same result on all eight (tag, format) variants (12 red and 6 green cases, 8 tests each). Test name = `Shadow276_<case>_<tag>_<format>`.

| Case (x 8 variants) | Result on the starting tree | Failure line (all variants) | Approval |
|---|---|---|---|
| `surface_pt_tow`, `surface_pt_tow_u05`, `surface_pt_tow_u10` | red | `channel 0: got 0.000000, want 1.000000`, channel 1 the same | approved: as predicted (the ray runs to `Ps - L`, the mirror of the light) |
| `surface_sol_tow`, `surface_sol_tow_u15`, `surface_sol_tow_u10` | red | `channel 0: got 0.000000, want 1.000000`, channel 1 the same | approved: as predicted |
| `solarlen_small`, `solarlen_short` | red | `channel 0..2: got 1.000000, want 0.000000` | approved: as predicted |
| `surface_pt_away`, `surface_pt_away_u05`, `surface_pt_away_u10` | red | `channel 0: got 1.000000, want 0.000000`, channel 1 the same | approved: as predicted (maintainer); Phase 3 turns them green with the rest |
| `surface_sol_away` (0.5 units) | red | `channel 0: got 1.000000, want 0.000000`, channel 1 the same | approved: as predicted (maintainer); Phase 3 turns them green with the rest |
| `surface_sol_away_u15`, `surface_sol_away_u10` | green | | the far-side controls (the mirror ray of a distant light is 1 unit long and misses them) |
| `trans_pt_tow`, `trans_pt_away` | green | | as predicted |
| `solarlen_large`, `solarlen_smallaway` | green | | as predicted (the repro scene's long ray, the far-side control) |

Channel 2 (the number of lights over 4) is right in every case: the `illuminance` loop ran.

**Note (for the pause): the away cases whose occluder lies within reach of the mirrored ray are red too.** tasks.md T024 names the toward-the-light `surface_*` cases and the short `solarlen_*` cases as red and
`trans_*` and the far-side controls as green; it does not say what the `surface_*` away cases do. On the starting tree a surface's traced `shadow()` runs to `Ps - L`, the mirror point of the light
(spec.md, "Surface, inside illuminance", and #276: "objects behind the surface cast shadows"), so an occluder on the far side that the mirrored ray reaches shadows the point: answer 1, expected 0 under
decision 1. That is the half of the defect that made 16 of the original 40 probes fail on the master of 2026-11-22 (their away cases expected 0 as well). The pattern is exactly the mirror's reach:
a point light's `|L|` is 3 (or 12 for the 10-unit case), so every away occluder is reached and the three `surface_pt_away*` are red; a distant light's saved `L` is one unit long, so only the 0.5 occluder is
reached (`surface_sol_away` red) and 1.5 and 10 units are not (green). Reported as a difference from the literal list; no case is red or green for a reason other than the mirror. The maintainer accepted it: these reds are the documented half of #276 (spec.md line 64) and Phase 3 must turn them green with the rest.

### Phase 2, M7: #148 on the starting tree (T025, T026): see "#148 record"

### Phase 3, T029 to T035: the red evidence of user story 1 (starting production code)

The tests were written first (T029 to T034). The production edits of T036 to T041 were set aside for the red run (saved as a patch, `git checkout -- src`, re-applied afterwards), so
the red build is the starting production code with only the new tests and test shaders: `~/.claude/bin/cpujob s060-p3-red-config cmake -B build -S . -DOPENRENDER_060_RED_TESTS=ON`,
`~/.claude/bin/cpujob s060-p3-red-build cmake --build build -j4 -- -k` (`-k` keeps going past the one target that cannot compile, which is its red evidence):

- `LibShader_ShadowEndpoints` (`src/libshader/tests/test_shadow_endpoints.cpp`, T034): **not built yet**: `test_libshader_shadow_endpoints.dir/test_shadow_endpoints.cpp.o` fails with
  `fatal error: 'shadowRay.h' file not found`; every other target built. Approved: as predicted.

`~/.claude/bin/cpujob s060-p3-red ctest --test-dir build -R 'Shadow060_(offset|volume|area|distant|footprint|maxdepth|mix)|Shadow276_(surface|trans)' -j4 --output-on-failure` (log `build/p3-red.log`):
**184 tests, 52 pass, 132 fail.** Test name = `Shadow060_<case>_<tag>_<format>` (tag `raytrace` or `reyes`, format `rslo` or `slo`; the `mix_*` cases have the directory `mix-slolight` or `mix-rslolight`
in the place of the format). One case = four tests (eight for `Shadow276_*`), all with the same result.

| Case | Result on the starting tree | Cause | Approval |
|---|---|---|---|
| `Shadow060_offset_far` | red (4 of 4) | the far end is `D - L` = the light's position moved by the offset (-2.5), so an occluder at -2.75 is missed: lit, expected shadowed | approved: as predicted |
| `Shadow060_offset_origin`, `_offset_mid` | green | the origin is the argument point already; a mid occluder is crossed either way | approved: as predicted (controls) |
| `Shadow060_volume_ext_tow`, `_ext_away` | red (4 of 4 each) | the Exterior step's traced ray runs to the mirror of the light (`P - L`): the occluder toward the light is missed, one behind the point is hit | approved: as predicted |
| `Shadow060_volume_side` | red (4 of 4) | the shadow ray leaves into the mirrored side: the Exterior fog (distance 0.5) attenuates it, not the Interior's (`channel 0: got 0.9975, want 0.6320` on the starting tree, see the second red run below) | approved: as predicted |
| `Shadow060_area_half` | red (4 of 4) | see the second red run below: in the first scene version the emitter was camera-visible and filled the frame, so the pixel was the emitter's (1, 1, 1): red for that wrong reason | approved: as predicted, after the scene fix |
| `Shadow060_distant_small_tow`, `_small_away`, `_big_tow` | red (4 of 4 each) | the saved `L` of a distant light is one unit long: the mirror ray reaches +-1 unit only (toward occluders missed, the away occluder at 0.2 hit) | approved: as predicted |
| `Shadow060_distant_big_away` | green | the mirror ray (1 unit) does not reach 150 units | approved: as predicted (far-side control) |
| `Shadow060_footprint_edge` | red (4 of 4) | `channel 0: got 0.977677, want 0.000000` (|surface - light|): the two sides disagree by almost the whole range | approved: as predicted |
| `Shadow060_maxdepth_surface`, `_maxdepth_light` | green | a refused bundle answers 0 already (#288's gate) | approved: as predicted (the contract the phase must keep) |
| `Shadow060_mix_surface_{pt,sol}_{tow,away}` (16 tests: two mix directories, two hiders) | red | the same mirror as the single-format `surface_*` cases | approved: as predicted |
| `Shadow276_surface_*`, `Shadow276_trans_*` (144 tests of Phase 2) | as recorded at T024: 12 red cases and 6 green | | approved (maintainer, Phase 2) |

**Second red run (area and volume side, after two scene corrections found at the green run).** The green run showed `Shadow060_area_half` failing with the new code too, with 1.000000 on every channel: the
emitter polygon (z = -3, 2 x 2) was camera-visible and filled the frame between the camera and the receiver, so pixel (4, 4) was the emitter's own colour, not the receiver's (the first red run was red for that reason).
The emitter is now `Attribute "visibility" "int camera" [0]`. `Shadow060_volume_side` failed on the two raytrace variants by 0.0033 (got 0.6342, want 0.6309, tolerance 0.001): the shading point under pixel (4, 4) is
not on the axis, so the segment to the light is a little longer than 3 units; the expected value now uses the length from the pixel's own point, sqrt(3^2 + px^2 + py^2) = 3.0117, and the tolerance is 0.005 (the gap
between the old and the new direction is 0.997 against 0.632). Both are corrections of my hand computation of the scene, not of a result the code gave; the red result of each was re-taken on the starting behaviour of the
two behaviour files (HEAD's `shading.cpp` and `shaderFunctions.h`, `shading.h` with the old declaration; everything else as now; the files were restored and rebuilt afterwards, `s060-p3-areared`, log `build/p3-areared.log`):
`Shadow060_area_half_*` 4 of 4 red (`channel 0: got 0.000000, want 0.583734`: no pass is shadowed, the mirrored ray runs away from the emitter and the occluder) and `Shadow060_volume_side_*` 4 of 4 red
(`got 0.9975, want 0.6320`). Approved: as predicted.

Two facts about the scenes found while writing them, both worth keeping: a light shader's `point from = point(0, 0, -3)` default is a point of the shader's CURRENT space, which is camera space while it
runs, so z = -3 there is world z = -8 (the camera is at world z = -5); and a Disk's `N` is (0, 0, +2 pi) in the receiver's and in a light's `N`. The Phase 3 scenes name the light's world position in the RIB
(`"point from" [0 0 -3]`); the 144 Phase 2 scenes keep the default (their expectations hold for either distance, and their recorded red/green set is unchanged).


## Moved-image and moved-reference lists

(none: Phases 1 and 2 change no source file and no reference.)

## New sweep entries and counts

Starting tree: 915 entries. (Phase 2 adds none: the 144 `Shadow276_*` probes are `shadow276`-labelled tests, not sweep entries.)

## M1 to M10 results

(Later phases.)

## #148 record

(Phase 9 writes the final record; Phase 2 measured the starting tree.)

Tests written at T025: `ShadingContract_NestedTransmission` and `ShadingContract_NestedShadow` (`tests/shading_contract/case_nested_shadow.cpp`, `nested_shadow_main.cpp`, program
`test_shading_contract_nested_shadow`; scenes `sit_nested_transmission.rib` and `sit_nested_shadow.rib`; the shader `sit_traced_shadow.sl`, the twin of `sit_transmit` whose hit shader calls a traced
`shadow()` inside `illuminance`). Each renders its scene in a child process on a shadow hit with `transmissionhitmode` "shader" and requires: the child exits 0 (an assert aborts it), at least one report at ray depth >= 1,
every report at depth >= 1 in a shadow, and for the traced shadow that `sit_traced_shadow` ran on a hit.

Release `build`, starting production code (`~/.claude/bin/cpujob s060-m7r ctest --test-dir build -R 'ShadingContract_Situations|ShadingContract_NestedTransmission|ShadingContract_NestedShadow'`): 3 of 3 pass.
`sit_nested_transmission`: 14 reports, 12 at depth >= 1, 0 of them outside a shadow, 26 markers at depth >= 1, exit 0. `sit_nested_shadow`: 18 reports, 16 at depth >= 1, 0 outside a shadow, 20 markers at depth >= 1, exit 0.

**Debug JIT-off tree `build-debug` (T026): not as predicted, stopped here.** `~/.claude/bin/cpujob s060-m7 ctest --test-dir build-debug -R 'ShadingContract_Situations|ShadingContract_NestedTransmission|ShadingContract_NestedShadow' --output-on-failure`:
all three fail, every child exits by `Assertion failed: (numXforms == 0), function check, file stats.cpp, line 278.` (`CStats::check()`, run at the end of `RiEnd`), a Debug-only leak check that has nothing to do with `inShadow`.
The renders themselves complete identically to the Release run (the same 14/12/26 and 18/16/20 counts, no `inShadow` assert, every deep report in a shadow); the abort comes after, at the shutdown accounting.
It is not caused by the new tests: `ShadingContract_Situations`, an existing test, fails the same way on every one of its scenes, and a Debug run of the whole `shading_contract` label (`s060-m7-diag`, log `build-debug/m7-diag.log`)
fails 15 of 59 (the 8 `ShadingContract_TraceReplay_*`, `TraceReplayRecord`, `Situations`, the two nested tests, `HiderTracer_PerContext`, `ProducerSituations`, `VolumeSegmentsInterp`: every in-process `RiBegin`/`RiEnd` test), 48
occurrences of the same `numXforms == 0` assert. So a Debug JIT-off build cannot give #148's evidence as a clean pass on the starting tree; this is a pre-existing Debug failure (a leaked transformation count), outside spec 060's scope.
tasks.md T026 says to stop and report if either test fails; the maintainer decided: **accepted**. #148 counts as verified fixed on the starting tree, on the evidence of the Release pass
(`s060-m7r`, 3 of 3) and of Debug renders that complete with identical counts and no `inShadow` assert (the commit that fixed it is named at T134). The Debug abort
`Assertion failed: (numXforms == 0)` (`CStats::check`, `src/common/stats.cpp:278`) is pre-existing and unrelated to #148; the 15 of 59 `shading_contract` tests that fail on it in Debug are listed above.
It is filed as a new issue, GitHub #295, a sibling of #17. No task for the leak is added to this spec. T026 is closed.

## #279 shadow-ray share (M8)

(Later phases.)

## Linux results

(Nothing yet: the T005 check found `openrender-060` absent; T164 runs the Linux baseline.)

## Findings reported

- Phase 1, T005: the Linux host was unreachable from this Mac at first ("Network is unreachable"); the coordinator made the check later and the tree is absent (see T005).
- Phase 1, T013: the oracle copy carries the maintainer-approved lightglobals shader-directory fix (see the T013 section).
- Phase 1, T010: `-L arealight` has 272 tests (CLAUDE.md says 200); recorded as measured.

## SC-001 to SC-010 table

(Phase 11.)

## Phase 1 gate

`~/.claude/bin/cpujob s060-p1-arch ctest --test-dir build -L architecture -j4 --output-on-failure` at the end of Phase 1: 47 of 47 pass (no production file or test changed).
Staged: `validation.md`, `tools/` (the scripts, the oracle copy, `m9-before.json`, `page-scenes/`, `page-images-before.sha256`), `oracle/` (`before-macos.json`, `excluded-scenes.txt`) and `tasks.md`.
T005 is closed (see its section). T018: the coordinator reviewed the Phase 1 baselines: they match the plan and the `oracle.py` deviation (the four lightglobals shader directories) is approved, under the maintainer's round-4 implement autonomy.

## Phase 2: the suite `tests/shadow/`, the ported fix/276 material, the generator

- `tests/shadow/CMakeLists.txt` (added to `tests/CMakeLists.txt` as `add_subdirectory(shadow)` after the option `OPENRENDER_060_RED_TESTS`): `shadow_compile(<dir> <shader> <rslo|slo>)` into
  `${CMAKE_BINARY_DIR}/tests/shadow/shaders/{rslo,slo,mix-slolight,mix-rslolight}` (one format per directory name; the mixed directories hold the lights in one format and the receivers in the
  other), target `shadow060_shaders`; each test's `SHADERS` is its directory, then `${OPENRENDER_TEST_SHADERPATH}`; the environment is the visual suite's (its hermetic `ORENDERHOME`);
  labels `visual;regression;shading_parity;shadow276` (and `shadow060` for the later families). Nothing was added to `shaders/` or `tests/shaders/probes/`: the 137-shader set and its references do not change
  (the pinned-byte checks below are unchanged). The receiver `shadow_sumcl_surface.sl` is spec 059's (GitHub #236) from `tests/visual/shaders/`, compiled here from there, not copied.
- Ported read-only from `../fix-276-surface-shadow-direction` (D7; nothing there was edited). SHA-256 of every source file as found (unstaged in that worktree):

```
7a850da3896f1644a5d16310c2b18f3cb03501a689228ffcf49fe04652230fa7  tests/visual/shaders/shadow_flat_point.sl
47e10341b0c9c39b8c8487bd47ba9410c9d7bd92c4040c258d9fb5e84d381c2d  tests/visual/shaders/shadow_flat_solar.sl
355885b671aec000a61fd82d31306031adcef24f5a110a25e66e0f5e8918ed68  tests/visual/shaders/shadow_solar_light.sl
8e0c7bd357933caa1f892b5edfeef5d730a5f593bf52601a47469aafedc091f8  tests/visual/shaders/shadow_surface_probe.sl
6fcde1956ad51182b002c3aa32f4d77670fa7715fac3c172d3a8c6ed3696fb49  tests/visual/shaders/shadow_surface_trans_probe.sl
63b2afcc0401156c9035e182e953035512c64ec3b1b2bf80ce3bd84d7266b2cf  tests/visual/shadow-surface-scenes.cmake
a7ba8c35e974aeb4fec647821996dea49b552755f524028280cd7d2d88fd64fd  git diff tests/visual/CMakeLists.txt (the one include line; not applied: the suite replaces it)
```

  The five shaders were copied byte for byte into `tests/shadow/shaders/` (the same five hashes); then the header comment of `shadow_surface_probe.sl` alone was rewritten for decision 1 (its code is unchanged).
  `shadow-surface-scenes.cmake` (which generated its RIBs at configure time) is replaced by `tools/gen_scenes.py`, which writes the scenes into `tests/shadow/scenes/` and the probe registrations into
  `tests/shadow/shadow276-probes.cmake`; both are checked in (`gen_scenes.py --check` for a diff).
- `tools/gen_scenes.py` (standard library, `python3 -I`): 18 cases x 4 hider tags x 2 formats = **144 probes** (the 40 fix/276 ones plus 104), 144 scenes and the one cmake file. Each probe's expected pixel is computed from
  the scene's geometry (a segment from the probed surface point against the occluder disk; the point is the one under pixel (4, 4)), never from a render. The `surface_*` expectations are re-derived under decision 1
  (1 toward the light, 0 away from it, 0.5, 1.5 and 10 units, point and distant light, `.rslo` and `.slo`, raytrace `cells` and `hits`, reyes, zbuffer); `trans_*` and `solarlen_*` carry over.
  A point light stands at -3, or at -(units + 2) when the occluder is farther than that. The generator gets one function per later scene family, added by the phase that needs it.
- Where the probes are registered: all 144 sit behind `OPENRENDER_060_RED_TESTS` for now (`surface` and `trans` until Phase 3, `solarlen` until Phase 4), as T023 says; `trans_*` is green on the starting tree.

## Phase 2 gate (T027)

With `OPENRENDER_060_RED_TESTS` back OFF (`~/.claude/bin/cpujob s060-p2-config cmake -B build -S . -DOPENRENDER_060_RED_TESTS=OFF`): G1 `-L architecture` 47 of 47; G2 the pinned-byte checks 5 of 5; G3 `-L 'probe_depth|shadow236'`
42 of 42 (8 + 34), every result equal to T010's. `ctest -N -L shadow276` lists 0 tests. Only tests, test shaders and tooling changed; no production file.

## Phase 3 (US1): implementation, green runs and audits (in progress)

Implementation (T036 to T041, Release `build`, `OPENRENDER_060_RED_TESTS=ON` for the green runs): `src/libshader/shading/shadowRay.{h,cpp}` (`decideShadowSide`, `shadowSide`, `worldDiagonal`, `shadowFarEnds`,
`shadowEndpoints`; `libRSLRuntime`'s source list), `CShadedLight::distant` written at every save site (the interpreter's `saveLighting` with a second argument, `ILLUMINATEEND_PRE` false and `SOLAREND_PRE` true, the
ambient entry of `execute.cpp`; `jitIlluminateEnd` false, `jitSolarEnd` true, the two ambient entries of `shading.cpp`; `photon.cpp`), `SHADOWEXPR_PRE`/`SHADOWEXPR`/`SHADOWEXPR_UPDATE` and `jitEnvironment`'s
`shadow == true` path taking the far end from the helper (`shadowLightState()` removed from `shading.h` and `shading.cpp`; its #236 answer, warning text and once-per-process flag now live in `shadowRay.cpp`).
The interpreter's macro cannot hold a brace-initialised callback (a comma outside parentheses would split a macro argument), so it calls `shadowSide`, `shadowFarEnds` and `duVector`/`dvVector` itself, and the JIT calls
`shadowEndpoints` with the same two steps; both end in `traceTransmission`. `shaderFunctions.h` is included inside a function body by `scriptFunctions.h`, so `shadowRay.h` is included from `shading.h`.

Green run (T042): `~/.claude/bin/cpujob s060-p3-green2 ctest --test-dir build -R 'Shadow060_|Shadow276_(surface|trans)|ShadowEndpoints|test_shadow_endpoints' -j4 --output-on-failure`, option ON: 185 tests (112 `Shadow276_*`
surface and trans, 72 `Shadow060_*`, `LibShader_ShadowEndpoints`). The first green run (`s060-p3-green`) had 6 failures, all explained by two corrections of the scenes, not by the code (see "Second red run" above): the
camera-visible emitter of `area_half` (4) and the length of the fog segment of `volume_side` (2, raytrace). After the corrections: **185 of 185 pass** (`.rslo` and `.slo`, raytrace `cells`, raytrace `hits` for the
`Shadow276_*` set, reyes, zbuffer for the `Shadow276_*` set). `LibShader_ShadowEndpoints` passes.

T043: the families of Phase 3 left `SHADOW_GUARDED_FAMILIES` (only `solarlen` stays) and the unit test left its red-option guard; `~/.claude/bin/cpujob s060-p3-t043` reconfigured with `-DOPENRENDER_060_RED_TESTS=OFF`, built
(exit 0) and re-ran the selection: **185 of 185 pass with the option OFF**; `ctest -N -L shadow276` lists 112 tests (the 144 less the 32 `solarlen_*` of Phase 4) and `-L shadow060` 72.

T044, R17 audit: the working diff of the phase (`git diff HEAD -- src tests`) contains no `traceRayImpl`, and no ray built outside `traceTransmission`'s bundles: the one `CTraceLocation` allocation it shows
(`jitEnvironment`) is the existing one, moved after the side decision; the only mention of the words is the header comment of `shadowRay.h` ("traces nothing"). The callers of `CHider::traceRayImpl` in the tree are unchanged:
`trace.cpp` (the bundle's first pass line 78, the continuation line 249, `CHider::traceRay` after its `probeRefused` gate line 322), `raytracer.cpp:708` (`CRaytracer`'s depth probe) and `photon.cpp:638` (the photon bounce).
(The Phase 1 anchor note says `CRaytracer::probeDepth` reaches it through `CHider::traceRay`; it calls `traceRayImpl` itself at `raytracer.cpp:708`, as it did before spec 060: not 060's, not changed.) `-L probe_depth` is re-run at
the phase gate (T052).
One-off check (not a registered test): `build/start-tree/oshader --jit` (the starting compiler, T008) compiled `tests/shadow/shaders/shadow_surface_probe.sl` into a scratch directory (`build/t044/`) and the `surface_pt_tow`,
`surface_sol_tow`, `surface_pt_away` and `surface_sol_away` scenes (`.slo`, raytrace and reyes) were rendered with that `.slo` first on the shader path: the pixels are (1, 1, 0.25), (1, 1, 0.25), (0, 0, 0.25) and (0, 0, 0.25)
in every case. A `.slo` compiled before spec 060 gets the new far end under the new runtime (`op_shadow_*_v3` keep their signature).

T045: the block `# BEGIN spec 060` / `# END spec 060` was added to `tests/visual/determinism-scenes.cmake`: `surface_pt_tow`, `surface_sol_tow` and `surface_sol_tow_u10` x raytrace, reyes, zbuffer x rslo, slo =
**N = 18** new entries (`DeterminismSweep_shadow060-<scene>-<hider>-<format>`; the macro's name prefix is `DeterminismSweep_`); the sweep is 915 + 18 = 933 entries. Running them (`-R DeterminismSweep_shadow060 -j2`) waits on the swap gate.

## Phase 3: T049 and T050 (the `cl_gate_probe` redefinition, FR-030, US7)

T049, approved by the maintainer (through the coordinator) as proposed, all three parts: (1) `tests/closures/shaders/cl_gate_probe.sl`: `r_shadow` sums the traced `shadow("raytrace", P)` inside `illuminance(P, Nf, PI / 2)`;
(2) `tests/closures/mode_support.h`: `SScene::shadowLight`, a second counting light at z = 0.25 (the first, at z = 0.5, lies in the occluder's plane; the second is beyond it, so the ray from the object at z = 1 crosses the occluder);
(3) `tests/closures/test_mode_gate.cpp`: the base scene sets `shadowLight`, and `r_shadow` moves from the `open[]` list (closed equals color) to `gated[]` (0 under `closures`, positive control under color), test names kept.
**Deviation from T050's "keep their checks", approved by the maintainer:** part (3) changes one check: with the call inside `illuminance` the closed gate keeps the loop from running, so `r_shadow` is a gated read, not an equal one.
Prediction: color `r_shadow` mean 1.0, `closures` 0.0 with `lightRuns == 0`, every other check unchanged, in the interpreter and under the JIT. (The test also prints the two means; T051 below.)

## Phase 2 review (T028)

The coordinator reviewed Phase 2 (the red set of T024, #148's result of T026, the shape of the suite) and the maintainer approved it, with the two decisions recorded above (T024 away-case reds; T026 accepted).

## Phase 3 status at the swap stop

`-L architecture` after the Phase 3 changes so far: 47 of 47 (`s060-p3-arch`). The swap gate stopped the heavy jobs that remain: from about 02:07 to 02:33 `vm.swapusage` showed 769 to 1018 MB free (the host's swap total
is now 8192 MB and other sessions' jobs hold about 7.2 GB of it), never the 1 GiB the gate needs, so the waiting command was cancelled instead of running. Not yet run: T045's run of the 18 sweep entries, T046 to T048
(the trace replay and its re-record), T051 (`ClosureMode_Gate_`, `-L closuremode`, `-L closures`) and T052 (the gate: G1, G2, G3, `-L volume`, `-L light_globals`, `-L arealight`, `-L closuremode`, `-L closures`, `-L shadow276`,
`-L shadow060`, and the oracle `--check after-p3`/`--diff before after-p3`). T049 (the `cl_gate_probe` redefinition) waits for the coordinator's reply.

## Phase 3: T051 (the gate probe), after the swap cleared

`~/.claude/bin/cpujob s060-p3-build cmake --build build -j4` (exit 0), `~/.claude/bin/cpujob s060-p3-gate ctest --test-dir build -R ClosureMode_Gate_ -V`: `ClosureMode_Gate_interp` and `ClosureMode_Gate_jit` pass.
The prediction held exactly, in both backends: `rslo: r_shadow mean 1 under color, 0 under closures (the light ran 8 times under color, 0 under closures)` and the same line for `slo`; every other check unchanged.
`-L closuremode`: 59 of 59 pass; `-L closures`: 125 of 125 pass. The traced shadow channel engages in the interpreter and under the JIT (non-zero where the occluder stands between the object and the second light,
and gated to 0 under `closures`). T051 is closed.

## Phase 3: T045 (sweep entries) and T046 to T048 (the trace replay, M5)

T045: `~/.claude/bin/cpujob s060-p3-det ctest --test-dir build -R DeterminismSweep_shadow060 -j2 --output-on-failure`: **18 of 18 pass**; the sweep is 915 + **N = 18** = 933 entries
(`surface_pt_tow`, `surface_sol_tow`, `surface_sol_tow_u10` x raytrace, reyes, zbuffer x rslo, slo).

T046: `~/.claude/bin/cpujob s060-p3-replay ctest --test-dir build -R 'ShadingContract_TraceReplay_' --output-on-failure`: 7 of 8 pass; `ShadingContract_TraceReplay_shadow` fails, as predicted. `ShadingContract_TraceReplayRecord`
(`s060-p3-replayrec`) wrote `build/tests/shading_contract/replay-fresh.txt` (a copy: `/tmp`, not kept). Diff against `tests/shading_contract/replay/macos.txt`, line by line:

- 32 of 789 lines differ, 16 in each backend's section: `@@ section scene=shadow backend=rslo` line 356 to 371 and `backend=slo` line 380 to 395, the 16 rays of the request on line 355 and 379 (`replay_shadow` shape 2: `Ps + vector(0.1, 0.2, -0.3)`,
  `"samples" 4`, `"bias" 0.03`, `"samplecone" 0.05`, four points of four rays).
- Shape 1 (`shadow("raytrace", Ps)`, the 4-ray requests on lines 350 and 374) is byte for byte unchanged, and so is every other builtin's section.
- In the moved rays only `dir`, `t` and `da` differ: `from` (the origin, still the argument point), `tmin`, `time`, `flags`, `db`, `key` and `depth` are equal. The far end moved from `D - L` (the light's position plus the argument offset) to `Ps - L`
  (the light's position): for the first ray `t` goes from 0x1.c9014ep+2 (7.14) to 0x1.b1b55cp+2 (6.89), and `da` (the footprint of the far end) changes in the sixth digit.
- Cause: FR-006 (the origin is the argument point, the far end is the light's position, not moved by an argument offset) and FR-005 (the far end's footprint comes from the corrected end point). Exactly what T046 predicts.

T047, the approval pause: the diff matches the prediction exactly (shape 2 moves in both backends in `dir`, `t` and `da` only; shape 1 and every other record stay), so under the standing authorization of this round I proceeded without stopping.
T048: `tests/shading_contract/replay/macos.txt` was re-recorded on macOS by copying the fresh record (D2, the first of the two approved re-records; the Linux record is T167); the file's own two-line header
("Recorded on the starting tree ... Never re-recorded from a changed tree") is written by the recorder and is left as it generates it. Re-run: `~/.claude/bin/cpujob s060-p3-replay2 ctest --test-dir build -R 'ShadingContract_TraceReplay_'`: **8 of 8 pass**.



T050's edits are made and staged (`cl_gate_probe.sl`, `mode_support.h`, `test_mode_gate.cpp`); the build and run of T051 (`ClosureMode_Gate_`, `-L closuremode`, `-L closures`) are not run: from 03:12 to 04:18 the free swap
stayed between 536 and 1018 MB (the host's swap total is 8192 MB, about 7.2 to 7.5 GB in use by other sessions' jobs), so the gate never opened and the waiting driver was cancelled at the one-hour limit the
coordinator set. Nothing heavy ran on the Mac after the Phase 3 swap stop at 02:33 other than the 15-second architecture check (47 of 47).

## Phase 3 gate (T052): what ran before the swap gate shut again (05:13)

`~/.claude/bin/cpujob s060-p3-<label> ctest --test-dir build ...`, release build, red option OFF (driver `build/t052.log`, logs `build/t052-*.log`):

| Gate | Command (after `ctest --test-dir build`) | Result |
|---|---|---|
| G1 architecture | `-L architecture -j4` | 47 of 47 pass |
| G2 pinned bytes | `-R 'Shaders_BytesUnchanged\|ShaderCompilerImmutability\|Compiler_Bytes137\|Sloinfo_Output137\|ShaderMetadata_Shipped' -j4` | 5 of 5 pass (no compiler change: no byte moved) |
| G3 | `-L 'probe_depth\|shadow236\|smallscale' -j4` | 52 of 52 pass (8 + 34 + 10, each equal to T010) |

Earlier in the phase, with the same tree: `-L closuremode` 59 of 59 and `-L closures` 125 of 125 (T051), `Shadow276_*` surface/trans and `Shadow060_*` 185 of 185 (T043), the 8 `ShadingContract_TraceReplay_` (T048) and the 18 new sweep entries (T045).

The driver stopped at `SWAPSHUT before volume` at 05:13 (free swap below 1 GiB). It was re-run at 05:15 once the gate opened (`build/t052b.log`, `--wait 180` before each step); the rest of the gate:

| Gate | Command (after `ctest --test-dir build`) | Result |
|---|---|---|
| volume | `-L volume -j4` | 234 of 234 pass |
| light_globals | `-L light_globals -j4` | 68 of 68 pass |
| arealight | `-L arealight -j4` | 272 of 272 pass |
| closuremode | `-L closuremode -j4` | 59 of 59 pass |
| closures | `-L closures -j4` | 125 of 125 pass |
| shadow276 and shadow060 | `-L 'shadow276\|shadow060' -j4` | 184 of 184 pass (112 + 72), option OFF |
| cellshading | `-L cellshading -j4` | 103 of 103 pass |
| shading_parity | `-L shading_parity -j4` | 933 of 933 pass (749 + the 184 above, which carry the label) |
| shading contract | `-R 'ShadingContract_' -j4` | 93 of 93 pass (the trace replay on the re-recorded macOS file, the two nested tests included) |

G4, the oracle (T052): `~/.claude/bin/cpujob s060-p3-oracle python3 -I specs/060-shadow-consistency/tools/oracle.py --record after-p3 --jobs 2 --resume ...` (300 s, case A, every output file hashed; the same 14 scenes exit 255 as in `before`)
and `python3 -I specs/060-shadow-consistency/tools/oracle.py --diff before after-p3`: **no scene moved.** The only two differences are **additions**: `tests/shading_contract/scenes/sit_nested_shadow.rib` and
`sit_nested_transmission.rib` (the #148 scenes of Phase 2 sit in the directory the oracle scans, 1038 to 1040 scenes: raytrace 390 to 392). Records: `oracle/after-p3-macos.json` (committed with `before-macos.json`).
Both records were taken on the tree of master `13f58c75` plus 060 (the `before` without 060's edits, the `after-p3` with them), the comparison the coordinator wants before master `e1d623b0` is merged.
Moved images: none. Moved references: `tests/shading_contract/replay/macos.txt` only (T048, approved above).

Phase 3 changed no pinned shader, no compiler file and no `.rslo`/`.slo` format: G2 is unchanged, as the plan says (the compiler is untouched).

- T053 (pause): reviewed by the coordinator on 2026-12-05 under the maintainer's round-4 implement autonomy. Every result matched its prediction; no image moved; the one re-captured reference (tests/shading_contract/replay/macos.txt, T048) moved exactly as T046 predicted. Approved.

## Re-baseline on e1d623b0 (the master sync, merge commit ef5b0723; services 2.8.0)

Every earlier baseline row of this file ("Baseline failing sets", the oracle `before`, the M9 `before` compile, the page-image and sweep counts of Phases 1 to 3) was taken on master `13f58c75` (services 2.7.0).
Master `e1d623b0` (#285, `kRendererServicesVersion` 2.8.0, `MatrixRequest`/`CSpaceCursor` shutter keys, `groupRefreshMovingDefaults` in `shade()` and `light->refreshMovingDefaults` in `iterateLights`) was merged into the branch
after Phase 3 was committed (5aa679a9) and the oracle diff of Phase 3 (`before` against `after-p3`, both on `13f58c75`, no scene moved) had run; the merge is `ef5b0723`. The tree now measured is that merge.

**Swap gate.** The maintainer lowered the Mac swap gate to 512 MB free for every job until the end of round 4. The drivers of this re-baseline used 1 GiB until 06:10, when the gate shut (free swap 515 to 796 MB), and 512 MB afterwards
(a driver that reads `vm.swapusage` itself, since `swapcheck.sh` does not go below 1 GiB). The sync gate of Step A and the first four everyday chunks ran at 1 GiB.

**Step A (the merge tree, uncommitted at the time; all through `cpujob`):** Release build exit 0, no compiler error, no first-party warning; `-L architecture` 47/47; `-R ShutterSpace` 40/40; `-L 'shadow276|shadow060'` 184/184;
`-R ShadingContract_` 93/93; `-L light_globals` 68/68; `-L closuremode` 59/59. The merged `shading.cpp` carries both sets of edits: the four `distant` writes of Phase 3 and #285's `groupRefreshMovingDefaults` calls in `shade()` and
`light->refreshMovingDefaults` in `iterateLights`; `shadowLightState` is gone from `src`.

**Step B (the merge commit `ef5b0723`):**

| Baseline | Command | Result |
|---|---|---|
| Everyday run | `-LE 'determinism-sweep\|gi_determinism_long'`, `-I` chunks of 500 at `-j4` | 2660 tests listed (13f58c75: 2449; +112 `Shadow276_*`, +72 `Shadow060_*`, +3 (the unit test and the two nested tests), +24 of #285), run in six chunks (501, 500, 500, 500, 500, 160 runs: one boundary test is counted twice, as in Phase 1), **all pass, failing set empty** (the #45 and `ShadingContract_RealAnswers*` failures did not recur) |
| Determinism sweep | `-L '^determinism-sweep$'`, `-I 1,320`, `321,640`, `641,960` at `-j2` | **933 entries** (915 + 18 of Phase 3: 320, 320, 293), **all pass**, failing set empty |
| M9 compile | `specs/060-shadow-consistency/tools/oshader_all.py` with the merged `build/src/oshader/oshader`, `tools/m9-after-merge.json` | 892 compiles (446 sources; the 862 of `13f58c75` plus the 30 of the 15 new test shaders: Phase 2 and 3's `tests/shadow` and `sit_traced_shadow`, #285's three `cell_space_*`), 96 fail (the same 96 keys as `m9-before.json`: the negative fixtures and the shadeop probes), the same 4 compiles with output; **no shader present in both files changed its status or its output** |
| Oracle | `oracle.py --record after-merge --jobs 2` (224 s), then `oracle.py --diff after-p3 after-merge` | 1040 scenes recorded (reyes 475, raytrace 392, zbuffer 156, photon 17), **0 scenes moved** against `after-p3`; the same 14 scenes exit 255 as in `before` and `after-p3` (`oracle/after-merge-macos.json`) |

The oracle `before` (on `13f58c75` without 060's edits) is no longer reproducible on this branch; it stays the base of the Phase 3 comparison above and `after-merge` is the base of the later phases (`--check`/`--diff` of Phases 4 to 10 compare against it).
#285 changed no reference or example scene, which the oracle confirms. The `-L architecture` result (47/47) is the one of Step A, on the same tree. No Linux run belongs to this re-baseline (T164 is after Phase 10's last code change).


## Phase 4 (US2): the length of `L` inside `solar` and the `solar` cone (T054 to T066)

Worktree HEAD c5470b74 (Phases 1 to 3 committed, master e1d623b0 merged); the oracle base is `oracle/after-merge-macos.json`. The swap gate was 512 MB free (inline `vm.swapusage`, 20-minute wait); it never shut.
Release `build`, `OPENRENDER_060_RED_TESTS` ON for the red and the first green run, OFF for the final green run.

**Red evidence (T057), on the starting production code** (`s060-p4-redbuild`, `cmake --build build -j4 -- -k`, then `s060-p4-red ctest -R 'Shadow060_(mix_)?solarcone|Shadow276_solarlen' -j4`; logs `build/p4-red-build.log`, `build/p4-red.log`):

- `Solar_PowerOfTwoBitIdentity` and `Solar_ConePrecedence`: not built yet, as predicted: `test_solar_pow2.cpp:22:10: fatal error: 'solarCone.h' file not found` and the same for `test_solar_cone.cpp:13:10`
  (approved: as predicted, tasks.md T054 "expected red until `solarCone.h` exists").
- 208 probes registered (176 new `Shadow060_*solarcone*` and the 32 `Shadow276_solarlen_*`): **126 fail, 82 pass**. Per case (red variants of the variants run: 6 = three hiders x two formats, 4 = raytrace and reyes x two formats or mix directories, 8 = the four
  `Shadow276_` tags x two formats):

| Case | Red | Failure (all variants unless noted) | Approval |
|---|---|---|---|
| `Shadow276_solarlen_small`, `_short` | 8/8 each | `channel 0..2: got 1.000000, want 0.000000` (the old `L` falls short of the occluder) | approved: as predicted (tasks.md T057, the `solarlen_*` cases) |
| `solarcone_perp_pi`, `_perp_mid60`, `_perp_mid30`, `_inside_mid`, `_behind_pi` (and `mix_solarcone_` of `perp_pi`, `perp_mid60`, `perp_mid30`, `behind_pi`) | 6/6 (mix 4/4) | the angle is ignored: `got 0.000000, want 1.000000` (`perp_pi`, `inside_mid`, `behind_pi`), `want 0.866025` (`perp_mid60`), `want 0.500000` (`perp_mid30`) | approved: as predicted (the cone, #274) |
| `solarcone_noargs_tow`, `solarcone_zeroaxis`, `solarcone_pi_behind_away`, `solarcone_wsphere_pi_away`, `solarcone_wsphere_pi_tow` (and `mix_solarcone_wsphere_pi_tow`) | 6/6 (mix 4/4) | the traced end of `solar()` is `Ps - Ps` and a zero axis gives `L = 0` (saved direction NaN, weight 0); `solar(axis, PI)` takes the axis, not the head-on direction | approved: as predicted |
| `solarcone_noargs`, `solarcone_noargs_away` | 2/6 (raytrace, both formats; reyes and zbuffer pass) | `got 0.998426, want 1.000000`: `L = Ps` weights the diffuse term by `Nf . normalize(-Ps)`, which is 0.9984 at this pixel on the raytrace hider | approved: as predicted (a defined head-on direction, FR-009; it is hider-dependent today, which is part of the defect) |
| `solarcone_twoloop` (and mix) | 6/6 (mix 4/4) | `channel 2: got 0.000000, want 0.250000` (loop A, cone PI/4, does not see the light), loops A and B otherwise (0, 1) | approved: as predicted (the cone direction) |
| `solarcone_vol_p_{tow,away}`, `solarcone_vol_pi_{tow,away}` | 4/4 each | the traced ray runs toward -z (`Ps - L`, `L` along the axis, or `L = Ps`), the expected ray runs toward +z | approved: as predicted |
| green already on the starting code (controls): `perp_0`, `inside_0`, `behind_0`, `behind_mid`, `pi_tow`, `pi_away`, `pi_behind_tow`, `zeroaxis_tow`, `wsphere_mid` (and mix `wsphere_mid`), `Shadow276_solarlen_large`, `_smallaway` | 0 | | expected: angle-0 controls, far-side controls and cases whose answer the old direction happens to give; `pi_*_tow`/`away`, `pi_behind_tow` and `zeroaxis_tow` are green by the `Nf . L` weight (0 for a light behind or NaN) rather than by the traced shadow, which the green run then measures properly |

**Open item raised to the coordinator, resolved 2026-12-05 (see "Phase 4 re-capture and the cone-form volume case" below) (T055 volume case).** tasks.md T055 says that in an `Exterior` step `illuminance(P)` gives `Ns` exactly zero, so `solar()` and `solar(axis, PI)` take the axis (rule 2). The code says otherwise: the axis-less
form passes `N = (0, 0, 1)` and `costheta = -1` (interpreter `ILLUMINATION1EXPR_PRE`; JIT `llvmEmitter.cpp` short form `illum_N` = (0, 0, 1), angle `3.14159265358979`) in a volume step as everywhere, so `Ns = (0, 0, 1)` and `solar()` / `solar(axis, PI)` land on rule 4 (`u = t = (0, 0, -1)`),
as contracts/solar.md's own rule 4 line says ("under the axis-less `illuminance(P)` that is `(0, 0, -1)`"). Only the cone forms (`illuminance(P, N, PI/2)`) read the volume step's global `N`, which is 0 (gotcha 48), and are the only way to reach rule 2 there. The
registered `solarcone_vol_p_*` and `solarcone_vol_pi_*` cases therefore test rule 4 (`illuminance(P)`); the rule 2 volume case (a cone-form volume receiver, `illuminance(P, N, PI/2)`) is **not registered**: swapping the form is the coordinator's decision. The helper implements rule 2 and
`Solar_ConePrecedence` tests it (`Ns` = 0 gives the axis for every angle).

**Implementation (T058, T059).** New `src/libshader/shading/solarCone.h` (header-only; included from `shading.h` after `shadowRay.h`): `solarWorld` (`d2 = dot(R, R)` by the old expression and `D_w` from `worldDiagonal`; both 1 for an absent, empty or non-finite bound), `solarAxisVector` (`L = axis * (d2 * 2^k)`,
the doubling capped at k = 126 and skipped for a zero, NaN or infinite length), `solarVector` (the five rules; a zero-length, NaN or infinite axis is `solar()`; `angle >= (float)PI` is compared in float; the whole-sphere test is `costheta <= -1 + 1e-6`; `Ns` and `L` per point), and the two save expressions
`solarSaveInterpreter` (`mulvf(Lsave, L, -1); normalizev(Lsave)`, SOLAREND_PRE's statements, double `1 / sqrt`, no guard) and `solarSaveJit` (jitSolarEnd's float `1.f / sqrtf` behind `lenSq > 0`), each with its own statement shape (gotcha 26; D9 helper extraction). Call sites:
`SOLAR1EXPR_PRE`, `SOLAR2EXPR_PRE` and `SOLAREND_PRE` in `shaderOpcodes.h` (`SOLAR2` reads the angle per point and steps `thetaf` by `stepTheta`; `SOLAR1` changes `L` only: no cone gate, no count change; both illumination-hook branches untouched), `jitSolarBegin`, `jitSolar0Begin` and `jitSolarEnd` in `shading.cpp` (the JIT's old
`bmin && bmax` guard became `solarWorld`'s absent-bound case). `shaderOpcodes.h` and `shading.cpp` are not clang-format clean (T004): edited by hand in their own style, not reformatted. No services, `.rslo`/`.slo` format or `op_*` step.

**Green (T060, T061).** With the option ON (`s060-p4-green`): **394 of 394** (`Solar_PowerOfTwoBitIdentity`, `Solar_ConePrecedence`, the 248 `Shadow060_*`, the 144 `Shadow276_*`). `Solar_PowerOfTwoBitIdentity` passes: 3600 axes (nine world extents 1e-3 to 1e4, 400 random oblique boxes and axes of length 1e-3 to 1e3 each), 1718 of them needing k > 0 (largest k 23), the saved
`normalize(-L)` bit for bit the old one on both save paths, `L` bit for bit the old vector where k = 0. So the fallback of research R3 is not needed and no oblique-light image can move through the length rule. The #273 two-loop case (`solarcone_twoloop`, `mix_solarcone_twoloop`) is **green** in both formats and every hider: each loop sees the light its own cone makes
(expected (loop A, loop B) = (0, 1) with loop A's light counted: the traced ray follows the cone's direction for A and the axis for the whole-sphere B); this case does not reproduce #273 as red, which stays open and untouched.
T061: the guard left (`SHADOW_GUARDED_FAMILIES` is empty, the two unit tests are registered unconditionally); reconfigured with the option OFF (`s060-p4-cfgoff`), rebuilt (`s060-p4-buildoff`, exit 0), `s060-p4-greenoff ctest -R 'Solar_|Shadow060_|Shadow276_|DeterminismSweep_shadow060' -j4`: **436 of 436 pass** with the option OFF.
`ctest -N -L shadow276`: 144 tests; `-L shadow060`: 248.

**T062, sweep entries.** `solarlen_small`, `solarlen_short`, `solarcone_perp_mid60`, `solarcone_noargs_tow` x raytrace, reyes, zbuffer x rslo, slo added to the spec 060 block of `tests/visual/determinism-scenes.cmake`: **24 new entries**, 18 + 24 = **42** `DeterminismSweep_shadow060-*` (the sweep is 915 + 42 = **957** entries), all 42 pass.

**Inventory (T064).** `inventory.py --summary` after the change: no `solar` block reads `L` (b); `solar()` with no argument (c): `solar0_light` (photon tests and `Visual_solar0`, see below), `cm_hook_solar0` (hook), and the new `shadow_cone_light`; non-zero angle: `cm_hook_solar2` (hook) and `shadow_cone_light`. Every shipped light and every test light on the camera path other than `solar0_light` has angle 0 and reads no `L`: no
image effect through the length rule. (d): the four #236 call sites and `jit_pl_envshadow_probe`; `cl_gate_probe` is gone from the list (Phase 3).

**Unpredicted moved reference (T063, T065): `Visual_solar0` and `Visual_solar0-slo`.** Both fail after the change (`s060-p4-solar`: `FAIL: 180 block(s) exceed threshold 20. Worst avg diff=168.66 on channel B at block (0,11)`, 300 blocks, identical in both formats). They render
`examples/rib/tests/solar0.rib` and `solar0-slo.rib`, a **camera-path** raytrace scene lit only by `tests/shaders/probes/solar0_light.sl` (`solar()` with no arguments), compared with `tests/visual/references/solar0.tif` (a spec 024 JIT/interpreter parity scene). The inventory (research R4, T014: "`solar0_light` is
used by the photon tests only") missed it: its `Visual_` tests run on the camera path, where `solar()`'s `L = Ps` (a light direction from the camera origin, today) is replaced by contracts/solar.md's defined direction (a cone of PI: the receiver's head-on direction, `u = -normalize(Ns)`, `D_w` long). The oracle shows exactly
these two scenes moved and no other (below); `PhotonSolar0_*`, `Visual_photon-solar0-*` and `DeterminismSweep_solar0*` (the hook path and the same scene under the sweep's own comparison) are unchanged and green. **No reference was re-captured and no threshold was touched**; T065 is the approval pause for these two (one scene at a time, cause: FR-009, `solar()` is now a cone of PI).

**Phase 4 gate (T066), tree = the working tree on top of c5470b74, option OFF** (driver `build/p4-gate.sh`, each step `cpujob s060-p4-<label>`, swap gate 512 MB inline, logs `build/p4-<label>.log`):

| Gate | Command (after `ctest --test-dir build`) | Result |
|---|---|---|
| G1 | `-L architecture -j4` | 47 of 47 pass |
| G2 | `-R 'Shaders_BytesUnchanged\|ShaderCompilerImmutability\|Compiler_Bytes137\|Sloinfo_Output137\|ShaderMetadata_Shipped'` | 5 of 5 (no compiler or shader change) |
| G3 | `-L 'probe_depth\|shadow236\|smallscale'` | 52 of 52 |
| solar tests | `-R 'Visual_solar0\|PhotonSolar0\|Visual_photon-solar0\|VisualSetup_photon-solar0\|DeterminismSweep_solar0'` | 12 of 14: `Visual_solar0`, `Visual_solar0-slo` fail (above); `PhotonSolar0_{rslo,slo}`, `Visual_photon-solar0-{alone,after-distant}{,-slo}`, `DeterminismSweep_solar0{,-slo}` and the `VisualSetup_` clean steps pass |
| volume | `-L volume` | 234 of 234 |
| light_globals | `-L light_globals` | 68 of 68 |
| arealight | `-L arealight` | 272 of 272 |
| closuremode, closures | `-L closuremode`, `-L closures` | 59 of 59, 125 of 125 |
| shading contract | `-R ShadingContract_` | 93 of 93 |
| cellshading | `-L cellshading` | 127 of 127 |
| shadow276, shadow060 | `-L 'shadow276\|shadow060'` | 392 of 392 (144 + 248) |
| libshader | `-L libshader` | 36 of 36 (the two new unit tests included) |

G4, the oracle: `s060-p4-oracle python3 -I specs/060-shadow-consistency/tools/oracle.py --record after-p4 --jobs 2 --resume build/p4-oracle.ckpt` (1040 scenes, exit 0, the same 14 scenes exit 255 as in `before`, `after-p3` and `after-merge`), then `oracle.py --diff after-merge after-p4`:
**2 scenes moved**: `examples/rib/tests/solar0.rib` (`solar0.tif`) and `examples/rib/tests/solar0-slo.rib` (`solar0-slo.tif`), the two scenes above. Every other scene and every other output file (the photon `solar0` scenes, `shading_contract/scenes`, the GI scenes) is byte-identical to `after-merge`. Record: `oracle/after-p4-macos.json`.
The length rule moved nothing (`Solar_PowerOfTwoBitIdentity`, and no scene with an angle-0 `solar` moved); the cone moved only `solar()`'s two scenes.

**R17 audit (T044's rule).** `git diff --cached | grep traceRayImpl`: no match. Phase 4 adds no ray: the light's own traced `shadow()` of the new scenes goes through the existing `traceTransmission` bundles.

**Resolved 2026-12-05:** T065, T066, T067 and the rule 2 volume case of T055, below. The Linux run is T167.

## Phase 4 re-capture and the cone-form volume case (T055, T065 to T067; maintainer decisions of 2026-12-05)

**T065, the two references (approved by the maintainer, 2026-12-05, through the coordinator).** `Visual_solar0` and `Visual_solar0-slo` read one shared reference, `examples/rib/tests/references/solar0.tif`. Procedure (the visual suite's own render path, as spec 054's `rerender.py`):
`s060-p4c-solar0 ctest -R '^Visual_solar0$' -V` rendered `build/tests/visual/solar0/solar0.tif` and failed against the old reference, `MaxBlockAvgDiff: 168.66 (threshold: 20)  FailBlocks: 180` (the same for `-slo`, measured earlier in the solar step); that image was copied over the reference (sha256 of the old reference
`fdd25519...`, of the new `169807e3...`), and `Visual_solar0` was re-run: **pass, 0.00**; then `Visual_solar0-slo` against the same file: **pass, 0.00** (the interpreter's and the JIT's images are identical, as the scene's spec 024 purpose requires). Cause: no-argument `solar()` is now a cone of PI (FR-009: the receiver's head-on direction at the world diagonal's length, not `L = Ps`).
No threshold was touched. Recorded in `rerendered-references.md` (new, this spec). The inventory had listed `solar0_light` as photon-only; it is also the light of these two camera-path scenes.

**T055, the cone-form volume case (maintainer decision, 2026-12-05).** `tests/shadow/shaders/shadow_cone_volume_n.sl` (an Exterior volume whose `illuminance(P, N, PI / 2)` reads the step's global `N`, exactly zero: gotcha 48) and the generated cases `solarcone_vol_n_{tow,away}` (a traced `solar(axis, PI)`) and `solarcone_vol_n0_{tow,away}`
(a traced `solar()`, the placeholder axis; `tow` puts the occluder 8 units toward the light, behind the camera), 4 cases x raytrace `cells`, reyes, zbuffer x rslo, slo = **24 tests** (`Shadow060_solarcone_vol_n*`; `gen_scenes.py` computes the expectation with its rule 2: `u = a`). The `illuminance(P)` volume cases (`solarcone_vol_p*`, `solarcone_vol_pi*`) stay and test rule 4.
Measured on the final code: **24 of 24 pass**. Measured on the starting solar code (HEAD's `shaderOpcodes.h` and `shading.cpp` swapped in for one build, then restored byte for byte from copies; `s060-p4b-oldcode`): **6 of 24 fail, as the table predicted**: `solarcone_vol_n0_tow` in every hider and format
(`solar()` ended at `Ps - Ps`, i.e. at the camera origin 5 units behind the receiver plane, short of the occluder 8 units out), and 18 pass: `vol_n_tow`, `vol_n_away` and `vol_n0_away` (`solar(axis, PI)` already took the axis at the old length, and `solar()`'s old end point is on the correct side for the far-side occluder).
Approved: as predicted. After restoring the final files `s060-p4b-restored` ran `Shadow060_solarcone_vol_n` and `Solar_`: 26 of 26. The working tree equals the staged `src/` (`git diff -- src` empty).

**tasks.md corrections (dated 2026-12-05):** T055's text carries the `illuminance(P)` versus cone-form note; every `Determinism_shadow060` selector now reads `DeterminismSweep_shadow060` (7 places) with a note in the conventions list.

**T066, the Phase 4 gate on the final tree** (option OFF; `build/p4-gate.sh`, `s060-p4-<label>`; swap gate 512 MB inline): G1 `-L architecture` **47 of 47**; G2 the pinned bytes **5 of 5**; G3 `-L 'probe_depth|shadow236|smallscale'` **52 of 52**; solar tests (`Visual_solar0`, `Visual_solar0-slo`, `PhotonSolar0_*`, `Visual_photon-solar0-*`, `DeterminismSweep_solar0*`, setups) **14 of 14**;
`-L volume` 234; `-L light_globals` 68; `-L arealight` 272; `-L closuremode` 59; `-L closures` 125; `ShadingContract_` 93; `-L cellshading` 127; **`-L 'shadow276|shadow060'` 416 of 416** (144 + 272: the 248 of before and the 24 new); `-L libshader` 36. Everything passes. The 42 `DeterminismSweep_shadow060-*` entries were run at T062 on the same production code (the sweep list did not change in this round).
G4: the oracle was re-recorded on the final tree (`s060-p4-oracle2`, 1040 scenes, exit 0, the same 14 exit-255 scenes) and `oracle.py --diff after-merge after-p4`: **2 scenes moved, exactly the two re-captured ones**: `examples/rib/tests/solar0.rib` (`solar0.tif`) and `solar0-slo.rib` (`solar0-slo.tif`). The oracle scans `examples/rib`, `examples/rib/tests`, `tests/gi_determinism/scenes` and `tests/shading_contract/scenes`, so the new
generated scenes of `tests/shadow/scenes` (200 new files in Phase 4: 176 + 24) are not in its set and show as neither moved nor added. R17: no `traceRayImpl` in the staged diff. The final sweep count is 915 + 42 = 957.
