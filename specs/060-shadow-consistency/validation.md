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

Final, from the oracle (`before` against `final`: 4 differences, listed) and from `git diff 13f58c75 HEAD` of every reference (T162). Each row was approved one at a time by the maintainer before it was written.

| What moved | Cause | Approval |
|---|---|---|
| `examples/rib/tests/references/solar0.tif` (`solar0.rib`, `solar0-slo.rib` in the oracle) | #274, FR-009: `solar(axis, angle)` lights by the cone (the one image of the oracle that moves) | Phase 4, 2026-12-05 (`rerendered-references.md`) |
| `tests/shading_contract/replay/macos.txt` (32 lines, `replay_shadow` shape 2) | FR-006, FR-005: the far end is the light's position, not displaced by the argument offset | T046 to T048 (first record), T087 (second record: the traced bias and the parameter binder), 2026-12-05 |
| `tests/shading_contract/replay/linux.txt` (the same 32 lines) | the same | T167, 2026-12-05 |
| `tests/shaders/references/jit_pl_envshadow_probe.rslo` and its two lines of `src/libshader/tests/reference/macos/shaders.sha256` | FR-030, decision 7: the probe calls `shadow()` inside `illuminance(P)` | T135, 2026-12-05 |
| the same shader's two lines of `src/libshader/tests/reference/linux/shaders.sha256` | the same | T167, 2026-12-05 |
| `tests/shaderformat/reference/{macos,linux}/precedence.txt` (two lines each) | the loader prints its supported `.slo` format: `SLO_FORMAT_MINOR` 1 to 2 (Q3) | 2026-12-05 |
| `src/libshader/compiler/builtinTables.cpp` (two `shadow` rows, two names: not a reference but a generated, drift-tested file) | the four-point form (T076, T077) | 2026-12-05 |
| test expectations: `ShadingParity_JitPLDiagnostics` (`"maxerror"`), `ShadingParity_IlluminationHook` case `solar0` (the cone of PI), `ClosureMode_Gate_*` (`r_shadow` is gated) | the parameter binder accepts `samplebase`; `solar()` has a defined direction; the traced call is in the light loop | 2026-12-05 and Phase 3 (T049 to T051) |

No image moved because a frame became static (T114's list is empty: the oracle was 0 moved after Phase 7), no `.slo` of a shipped shader gained a byte (the five pinned-byte tests pass), no threshold was widened and no test disabled (T162).

## New sweep entries and counts

Starting tree: 915 entries. (Phase 2 adds none: the 144 `Shadow276_*` probes are `shadow276`-labelled tests, not sweep entries.) Spec 060 adds **80**, so the sweep is **995**:
Phase 3 (T045) 18 (`surface_pt_tow`, `surface_sol_tow`, `surface_sol_tow_u10` x raytrace, reyes, zbuffer x rslo, slo), Phase 4 (T062) 24 (`solarlen_small`, `solarlen_short`, `solarcone_perp_mid60`, `solarcone_noargs_tow`),
Phase 5 (T088) 24 (six parameter and four-point families x raytrace, reyes x rslo, slo), Phase 6 0, Phase 7 (T115) 8 (`still_surface`, `still_light`), Phase 8 (T127) 6 (`samename_ab` x three hiders x two formats), Phase 9 0 (the envshadow scenes are not sweep entries, maintainer, 2026-12-05).
`DeterminismSweep_shadow060` is 80 tests. All 995 pass on macOS and on Linux.

## M1 to M10 results

- **M1** (the `Shadow276_*` probes on the starting tree, `cells` and `hits`): Phase 2, "Red evidence per phase": 144 probes, `trans_*` green on the starting tree, the `surface_*` and `solarlen_*` families red; all green from Phase 3 (T042: 185 of 185 with the 72 `Shadow060_*`) and 144 of 144 at the end, on both platforms.
- **M2** (static-frame candidates): Phase 7: a plain surface 4 grids, static, 1 time; the four builtins in a surface and in a light 68 grids, 17 times before the change and 4 grids, 1 time after; an explicit `time`, `dtime` or `dPdtime` read, a moving object, a moving transformation and camera motion stay 17 times (`ShadingTime_ShadowStill_{rslo,slo}`, both hiders).
- **M3** (every image that moves): the oracle on the starting tree and after every phase (`oracle/after-p3` to `after-p9`, `final`), 1038 scenes then 1040: one scene pair moves in total (`solar0`, Phase 4), see "Moved-image and moved-reference lists"; the final diff is 4 differences, 2 of them new scenes.
- **M4** (determinism): 995 of 995 on macOS and on Linux, `-L volume` 234 of 234 on both.
- **M5** (the trace replay): two macOS re-records (T046 to T048, T087) and the Linux record (T167), 32 lines each, all in `replay_shadow` shape 2, shape 1 unchanged.
- **M6** (#256's map): the map `MakeShadow` writes from the baked tiled file equals the map from its strip copy, byte for byte, for raytrace, reyes and zbuffer (T126, `Shadow060_makeshadow_256_*`).
- **M7** (#148): "#148 record" below.
- **M8** (#279's shadow-ray share): T161, in "Phase 11 (validation and closing): macOS": 2.7 times the transmission rays with `cells` for a surface's traced `shadow()`, 2.3 times for a light's; measured, not fixed.
- **M9** (new warnings): `oshader` over 920 shaders before and after: 4 compiles differ, exactly the two named #236 shaders in both formats (Phase 6, T099); every other compile is identical.
- **M10** (pinned bytes): the five pinned-byte tests pass after every phase but Phase 9's first run (the one shader, red until its re-capture at T136), and at the end on both platforms.

## #148 record

**Final record (T134, Phase 9).** #148 was verified fixed on the starting tree (T026, Release pass; the Debug JIT-off tree aborts at `RiEnd` on the unrelated `numXforms == 0` check, GitHub #295) by the save and restore of `inShadow` that came with commit `ba7a51ca` (spec 056): `git cat-file -t ba7a51ca` is `commit` and `git merge-base --is-ancestor ba7a51ca HEAD` is true. The spec does not claim the fix. On the final production code the nested tests report the same counts (nested transmission 14 reports, 12 at depth >= 1, 0 not in a shadow, 26 markers; nested shadow 18, 16, 0, 20) in Release (pass) and Debug (the #295 abort after the render). No conditional task was added.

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

Measured at T161 (`orender -x 3`, 64 x 64, raytrace hider, `camerahits` `cells` against `hits`): a surface's traced `shadow()` 22240 transmission rays against 8192 (2.7 times), a light's 17424 against 7536 (2.3 times); the cell path shades every vertex of the surface's grids (88 grids), including vertices no camera ray sees and back-facing ones. #279 stays open and is not fixed. The workarounds are `Option "shadingrate" "string camerahits" ["hits"]` and `Attribute "visibility" "int transmission" [0]` on non-casters.

## Linux results

Ubuntu 24.04, GCC 13.3 `-Werror`, libtiff 4.5.1, cmake 3.28, `openrender-060` only, `-j2` through the remote `cpujob` (details: "Phase 11: Linux"). **Baseline** (starting tree): 2450 everyday tests and 915 sweep entries; failing set `TextureTile_RenderByteIdentical` (#45), `DeterminismSweep_sphere-texture3d-bake3d-reyes` (#122, passes alone 3 of 3) and `ImageIO_AmendmentAgree` (the export has no `.specify/`). **Final tree:** build clean; 3062 everyday tests, sweep 995 of 995, `shadow276` 144, `shadow060` 421, `volume` 234, `light_globals` 68, `arealight` 272, `cellshading` 129, `architecture` 47, `probe_depth` 8, `shadow236` 34; failing set of the first run `TextureTile_RenderByteIdentical` (#45, the baseline's) plus the three references and the two test defects of "Phase 11: Linux"; after the approved references and fixes (T168), `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`, `ShaderFormat_Precedence`, `ShadingContract_TraceReplay_*` (8) and the two fixed tests pass (14 of 14, remote `s060-t168-tests`). The failing set equals the baseline's (#45), SC-009.

## Findings reported

- Phase 1, T005: the Linux host was unreachable from this Mac at first ("Network is unreachable"); the coordinator made the check later and the tree is absent (see T005).
- Phase 1, T013: the oracle copy carries the maintainer-approved lightglobals shader-directory fix (see the T013 section).
- Phase 1, T010: `-L arealight` has 272 tests (CLAUDE.md says 200); recorded as measured.
- Phase 2, T026: the Debug JIT-off tree aborts at `RiEnd` (`numXforms == 0`): GitHub #295, pre-existing, accepted.
- Phase 3 to 5: the Phase 4 miss of `ShadingParity_IlluminationHook` (the `solar0` expectation) and the `maxerror` fixture of `ShadingParity_JitPLDiagnostics`, found by `-L shading_parity`, approved; `-L shading_parity` joined every later gate.
- Phase 6 to 11: the JitPL flake (GitHub #297, a one-channel texture over-read of `lookupPixel`, filed by the bug session; seen again once on macOS at the final run, passes alone).
- Phase 9, found at Phase 11: the template comment of `jit-texture-probe.rib.in` pasted the occluder RIB into every envshadow scene's header (a RIB parse message nobody read); fixed, T132 and T133 re-run.
- Phase 11 (Linux only): `ImageInput_TiledTiffRead` (libtiff 4.5.1 predictor encodes in place) and `Shadow060_makeshadow_265_refused` (CMP0012 under cmake 3.28), both defects of the spec's own tests, fixed and re-run.
- Phase 10: the docs-tools gate is bound to the `docs-hugo-viewport` worktree and cannot check this branch's pages; an equivalent read-only check was run instead (accepted by the coordinator).
- Open and named, not closed by this spec: #271 (the `L`, `Cl` and `Ol` half), #279 (measured), #174 and #172 (`otexmake`'s exit status), #295 (the Debug `numXforms` abort), #297 (the texture over-read).

## SC-001 to SC-010 table

| SC | Closed by | Result |
|---|---|---|
| SC-001 | `Shadow276_*` (144) and the `surface_*`, `trans_*`, `distant_*`, `area_*`, `volume_*` families of `Shadow060_*` (Phase 3, T042, T043) | all green, `.rslo` and `.slo`, raytrace `cells` and `hits`, reyes, zbuffer, point and solar light, toward and away, 0.5, 1.5 and 10 units; macOS and Linux |
| SC-002 | `solarlen_*`, `solarcone_*`, `Solar_*` (Phase 4, T061) | green in a 0.35-wide scene, a 0.1-long axis, the repro scene; `solar(D, 0)` against `solar(D, PI)` differs as the cone predicts |
| SC-003 | `Shadow060_params_*`, `_sblur_*`, `_four_*`, `_tracebias_*`, `Compiler_ShadowFourPoint*` (Phase 5, T089) | zero refusals over the parameter matrix, map and traced, float and colour; each parameter's effect or "ignored" is in `contracts/shadow-builtin.md` and `sl-functions.md` |
| SC-004 | `Shadow060_deprecated_*`, `Compiler_ShadowOutsideIlluminance`, `Compiler_NoNewShadowWarnings`, the pinned-byte tests (Phase 6, T099, T102) | one warning per shader, an image equal to the replacement's; 4 `oshader` compiles differ (the two named #236 shaders); the 59 shipped and 78 probe shaders' bytes unchanged but the one probe of FR-030; 10 `.slo` gained the node (Phase 7, T112) |
| SC-005 | `ShadingTime_ShadowStill_{rslo,slo}` (Phase 7, T111) | 4 grids and 1 time for a still frame with a `shadow()` light, against 68 and 17 before; an explicit `time` read and a moving object stay 17 |
| SC-006 | the oracle (4 differences, all approved), the 995-entry sweep and `-L volume`, macOS and Linux (T158, T160, T166) | no unlisted image changes; every approved reference in "Moved-image and moved-reference lists" |
| SC-007 | `Shadow060_makeshadow_256_*`, `_265_*`, `Shadow060_samename_*` (Phase 8, T125) | no message, a map written; both orders, both formats, three hiders, no crash |
| SC-008 | the mutation runs (Phase 9 T133, repeated at Phase 11 on the corrected scenes); `ShadingContract_NestedTransmission` and `_NestedShadow` (T134) | both probes fail under the mutation; the nested tests pass in Release and render the same counts in Debug (the #295 abort aside) |
| SC-009 | `-L architecture` 47 of 47 and the everyday runs, macOS (3061 tests) and Linux (3062) | the failing sets equal the starting tree's by name: macOS none (three transient, each passing alone), Linux `TextureTile_RenderByteIdentical` (#45) |
| SC-010 | Phase 10: the pages, `claude-md-draft.md`, `docs-handoff.md`, the grep audit | the stale statements are gone (one hit before the edit, none after); the form, parameters, end point, result and deprecations are on `sl-functions.md` and the traced-shadow pages |

**Merge-message notes for the maintainer** (no closing keyword here; the maintainer writes the keywords): this spec is the work of #286 and covers #276 (the surface-side traced shadow and the distant light), #274 (`solar`'s `L` and cone), #104 (one texture family per kind), #256 and #265 (`MakeShadow` and tiled TIFF by content), and verifies #148 (fixed earlier by `ba7a51ca`, spec 056); it names #271 for its traced-`shadow()` warning only (the `L`/`Cl`/`Ol` half is open), #279 (measured, open), #174 and #172 (`otexmake`'s status, open), #295 and #297 (open). Services stay 2.8.0; the `.slo` format is 2.2.0 for a module that names `time`, `dtime` or `dPdtime`; the sweep is 995 entries; the determinism sweep and the architecture check pass on both platforms.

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


## Phase 5 (US3): every standard parameter and every form is accepted (T068 to T090)

Worktree HEAD 60e151fe (Phases 1 to 4 committed, master e1d623b0 merged); the oracle base is `oracle/after-p4-macos.json`. Release `build`; the swap gate was 512 MB free (inline `vm.swapusage`). Not run on the Mac before this section: nothing of Phase 5.

**No existing test makes a shadow map at test time.** The grep of `tests/` and `examples/rib/` for `MakeShadow`/`"shadow"` displays found only the depth-file fixtures of spec 015 and the deep-shadow fixture of the texture tile tests, so
the `Shadow060_*` probes that need a map build their own, the shape of #256's reproduction in one RIB: frame 1 renders a `"shadow"` display (`<scene>_map.tif`, 64 x 64, a 90 degree view from the point light at world (0, 0, -3)) and
`MakeShadow` writes `<scene>_map.sm`, frame 2 is the probe. The depth file is named `.tif` (not `.z`: GitHub #265) and every scene's map has the scene's own name (the scratch directory is shared at `-j4`). MakeShadow's reading of the
tiled file prints #256's scanline messages until Phase 8: the tests that check stderr fail on the text "Unknown parameter" only.

**Predictions, written before the red run (T073).** `Shadow060_params_*` use one call that names every parameter at once (`shadow_params_probe.sl`): blur, width, swidth, twidth, samples, bias, filter, fill, samplecone, sampleBase and maxdist
and label already bind today (`CEnvironmentLookup`/`CTraceLookup::bind`); `sblur`, `tblur`, `samplebase`, `minsamples`, `subset`, `hitmode` and `hitsides` do not. So **every** `Shadow060_params_*` test is red on the starting code, by the
text "Unknown parameter" on stderr (the pixel itself is as expected: the refused names are ignored and the rest of the list works), and no `params` test is a green control; the effects of `maxdist`, `samplebase`, `samplecone` hold
already and are re-pinned when the names are accepted. `Shadow060_tracebias_*`: the traced call with a `"bias"` of 100 and the default attribute is red (the call's bias reaches the ray: 0, expected 1), the call with 0 and `Attribute "trace" "bias"` 2
is red (the call's bias wins: 1, expected 0); the call with 0 and the default attribute and the call with 100 and attribute 2 are green controls (both answer what the new rule answers); the two map-call cases (`tracebias_map_c001`, `_c100`)
are green controls (the map's depth bias works today). `Shadow060_sblur_*`: `eq`, `zero` and `base` are red by "Unknown parameter" (and, for `zero`, by the image: the ignored `sblur` 0 leaves the blur on), `ctl` (blur has an effect at the probed edge) is a green control.
`Shadow060_four_*` and `Compiler_ShadowFourPoint*`: red because the four-point call does not compile (`oshader`: no overload, in `.rslo` and `.slo`), or, for the unit tests, because the emitter calls the one-point entry and the table has two rows.

**Correction of the predictions (found by the first red run).** orender exits with -1 (`orender failed with exit code 65280`) for any `error()`: "Unknown parameter" is one, and so are #256's TIFF scanline messages. A map made with a `"shadow"` display and
read by `MakeShadow` therefore fails every test that uses it until Phase 8 (the first red run showed `tracebias_map_*` failing for that reason, not the predicted one: a test bug). The scenes use `Display "<scene>_map.tif" "zfile" "z"`:
the zfile driver writes a strip TIFF, `MakeShadow` reads it with no message and writes the map. (`.z` as the file name is #265's refusal, measured: `Unsupported or unrecognized source image format`.) The fixes of the generator after that run:
`sblur_ctl` is a pair of the new control shader `shadow_blur_ctl` (no `sblur`/`tblur` in its call), because a pair with the refused names cannot render on the starting tree; the `base` probe reads that shader's scene; the effects of `samplebase`
and `samplecone` are `differ` pairs and not probes (the pixel of a footprint at an edge is interpolated from the grid's vertices, so no single point's geometry gives its value: the first green run showed 0.71 and 0 where a point analysis said 1); the
four-point traced scenes put their points in world space, independent of the shading point, for the same reason.

**Red evidence (T073), on the starting production code** (`s060-p5-redbuild2`: `cmake --build build -j4 -- -k`, option ON; then `s060-p5-red2`/`s060-p5-redv`: `ctest -R 'Shadow060_(params|tracebias|sblur|four)|Compiler_ShadowFourPoint' -j4`; logs `build/p5-red-build2.log`, `build/p5-red2.log`, `build/p5-red-v.log`).
The build failed only on the four-point shaders (`shadow_four_probe`, `shadow_four_light`, `shadow_four_map_probe`, `.rslo` and `.slo`: `Error: Function "shadow" is not found`), as predicted. 98 tests registered (96 probes and pairs, the 2 unit tests), later 99 with the control family: **20 pass, the rest fail**.

| Group | Result on the starting code | Failure | Approval |
|---|---|---|---|
| `Shadow060_params_*` (28: accept trace, accept map, maxdist, the samplebase and samplecone pairs, x 4 variants) | red | `Unknown parameter: "sblur"`, `"tblur"`, `"samplebase"`, `"minsamples"`, `"subset"`, `"hitmode"`, `"hitsides"` (seven errors, once per call site and format) and orender's exit -1 | approved: as predicted (the seven refused names) |
| `Shadow060_tracebias_c100_adef_*`, `_c0_a2_*` (8) | red | `channel 0: got 0.000000, want 1.000000` (the call's bias 100 reaches the ray) and `got 1.000000, want 0.000000` (a call's bias 0 beats the attribute 2) | approved: as predicted |
| `Shadow060_tracebias_c0_adef_*`, `_c100_a2_*` (8) | green | | expected controls |
| `Shadow060_tracebias_map_c001_*`, `_c100_*` (8) | green | | expected controls (the map's depth bias works today; the first red run had them red for the exit-code reason above, a test bug fixed before this run) |
| `Shadow060_sblur_eq_*`, `_zero_*` (8) | red | `Unknown parameter: "sblur"` / `"tblur"` | approved: as predicted |
| `Shadow060_sblur_ctl_*` (4), `_base_*` (4) | green (base after its value was recorded) | | expected controls; the base value is the starting tree's pixel (4, 4): 0.481578 raytrace and 0.199349 reyes, identical in `.rslo` and `.slo` (red run `s060-p5-base`) |
| `Shadow060_four_*` (28) | red | `Failed to find shader "shadow_four_probe"` (and `_light`, `_map_probe`): the shader does not compile | approved: as predicted |
| `Compiler_ShadowFourPointEmitter` | red | the emitter marshals a four-point call as a one-point call with a parameter list: `the parameter list of 'shadow' ends in a name with no value` | approved: as predicted. (The positive controls took point variables only after this run, with a check that the operands are points; the file was refined before T079, not re-run red.) |
| `Compiler_ShadowFourPointBits` | red | `the compiler's table must hold four 'shadow' rows ... it holds 2` | approved: as predicted |

**Implementation (T074 to T075, T078 to T083).** `rslo.cpp`: `shadow` gains `f=SFpppp!` and `c=SFpppp!`. `shaderFunctions.h`: `ENVIRONMENTEXPR_PRE` takes the lookup class (`CEnvironmentLookup` for `environment()`, `CShadowLookup` for `shadow()`),
and the rows `ShadowFloat4`/`ShadowColor4` (`SHADOWEXPR4_*`: `plBegin(CShadowLookup, 7)`, the four points as the map's corners, the centroid and the extent for a traced call, the side, the far end and its footprint from `shadowSide`/`shadowFarEnds`,
so a call outside every light still answers 0, and `traceTransmission` for the rays) with the one-point rows' bits. `shaderPl.{h,cpp}`: `CShadowLookup`; `CTraceLookup::bind` accepts `samplebase` (and keeps `sampleBase`) and accepts and ignores
`minsamples`, `subset`, `hitmode`, `hitsides`; every texture-family init sets `textureParams.bias`, `sblur`, `tblur`. `shading.{h,cpp}`: `jitShadow4`, `jitEnvironment` takes `CShadowLookup` for `shadow`, `textureOptions()` fills `bias`, `sblur`, `tblur`.
`rslOps.{h,cpp}`: `op_shadow4_f`, `op_shadow4_c`. `llvmEmitter.cpp`: the `shadow` branch takes the form from the prototype (a run of `p` after `SF`, as `texture()` does, not from the operand count): one point as before, exactly four with four point-typed operands
(`itemBytes` 12) to `op_shadow4_{f,c}`, anything else (two, three or five points, a short operand list, a non-point operand) fails the compile naming `'shadow'`. `textureSystem.h`: `TextureOpt::sblur`, `tblur`; `texture.cpp`: the shadow-map and deep-shadow lookups jitter `s` by `sblur` and `t` by `tblur`
(the draws `r[2]`, `r[3]` are taken as before: no extra draw).
**Design notes.** (1) "not given" is encoded in the scratch, not by the attribute's value: `textureParams.bias` is NaN and `sblur`/`tblur` are -1 after every init, and `textureOptions()` resolves them (`bias`: the trace bias, `sblur`/`tblur`: `blur`). data-model section 4
makes the default the attribute's value; the effect for `shadow()` is the same, and `environment()` (whose `"bias"` binds `traceParams.bias`, unchanged and out of scope) keeps handing its map lookup that value, which a default equal to the attribute would have changed
for an `environment()` that names a shadow map with a `"bias"`. (2) The emitter's dispatch is by prototype, as the emitter's own comment on the texture forms says, and checks the operands too.

**Green (T084), on the working tree** (Release `build`; `s060-p5-build`, `s060-p5-build2`). With the option ON, `-R 'Shadow060_(params|tracebias|sblur|four)|Compiler_ShadowFourPoint|LibShader_CompilerTableDrift'`: 89 of 91 pass; the two that do not are
`LibShader_CompilerTableDrift` and `Compiler_ShadowFourPointBits`, both waiting for the regenerated `builtinTables.cpp` (T077). (`LibShader_UsedParametersTable` compares the same two tables and fails for the same reason: `row 305: compiler 'filterstep' != expected 'shadow'`;
it is not named in tasks.md, and the regenerated table makes it green.) The first green run had 12 probe failures, all of my expectations and not of the code (a point analysis of a footprint at a half plane's edge, see the correction above); fixed in the generator, then 89 of 91.
Guards removed: `SHADOW_GUARDED_FAMILIES` is empty; the four-point shaders compile unconditionally; `Compiler_ShadowFourPointEmitter` is registered unconditionally (LLVM builds); `Compiler_ShadowFourPointBits` stays inside the red-option guard until T077.
Reconfigured OFF (`s060-p5-cfgoff`), rebuilt (exit 0, no compiler warning of first-party code), `-R 'Shadow060_|Shadow276_|Compiler_ShadowFourPoint|LibShader_CompilerTableDrift|ShadowEndpoints|Solar_' -j4`: **508 of 509 pass**; the one failure is `LibShader_CompilerTableDrift`.
`ctest -N -L shadow060`: 360 tests (272 + 88 new); `-L shadow276`: 144. The 88: params 20, tracebias 24, sblur 16, four 28.
The eight sblur results hold byte for byte in `.rslo` and `.slo`, raytrace and reyes: `sblur_eq` (A = B), `sblur_zero` (C = D), the control differs (E, F), the base pixel is the starting tree's.

**T085.** `-R 'Visual_.*(shadow|environ|tsm)|Parity_.*(shadow|environ)|JitPL|Shadow236|Texmake|ImageInput'`: 135 of 136 pass. The one failure is **not predicted** and is reported, not changed:
`ShadingParity_JitPLDiagnostics` (`tests/shading_parity/test_jit_paramlist_diagnostics.cpp`) pins that `trace(..., "samplebase", 2)` prints `Unknown parameter: "samplebase"` ("trace() rejects the occlusion() spelling"). Research R7 and the contract make `samplebase` a name of
`CTraceLookup` (`trace()`, `transmission()`, `environment()`), so `trace()` accepts it now: `0 time(s) -- WRONG, expected 1`, in both formats. A pinned expectation has to change (PAUSE): the proposed change keeps the test's meaning, "trace() rejects a parameter that is
only occlusion()'s": `"samplebase", 2` becomes `"maxerror", 2` in the fixture shader and `Unknown parameter: "maxerror"` in the check (the label "trace() rejects the occlusion() spelling" stays). Not made. The map images of every other existing shadow, environment and texture test are unchanged
(`ShadingParity_JitPL_envshadow_*` included, with `environment()`'s `"bias"` unchanged).

**T086, T087.** `ctest -R ShadingContract_TraceReplay_`: 7 of 8; `ShadingContract_TraceReplay_shadow` fails, as predicted. `ShadingContract_TraceReplayRecord` (`s060-p5-replayrec`) wrote `build/tests/shading_contract/replay-fresh.txt`; against `tests/shading_contract/replay/macos.txt`: 32 of 789 lines differ (the 16 rays of
`replay_shadow` shape 2 in each backend's section, lines 356 to 371 and 380 to 395), and only in `t` and `tmin`: `tmin` 0x1.eb851ep-6 (0.03, the call's `"bias"`) becomes 0x1.47ae14p-7 (0.01, the attribute's) and `t` grows by 0.02 (the first ray 0x1.b1b55cp+2 to 0x1.b2fd0ap+2). `from`, `dir`, `da`, `db`, `time`, `flags`, `key`, `depth`
are byte for byte equal, shape 1 and every other builtin's section too. Cause: decision 2 (a traced call's `"bias"` never reaches the ray). Exactly what T086 predicts. **The re-record was not made**: the copy of `replay-fresh.txt` over the reference was denied by the permission classifier of this session
(an overwrite of a recorded reference), so `tests/shading_contract/replay/macos.txt` is unchanged and `ShadingContract_TraceReplay_shadow` is red until the coordinator copies the fresh record (`cp build/tests/shading_contract/replay-fresh.txt tests/shading_contract/replay/macos.txt`, the D2 re-record; the Linux record is T167).

**T088.** `tests/visual/determinism-scenes.cmake`, spec 060 block: `params_accept_trace`, `params_samplebase1`, `params_samplecone1`, `four_extent`, `four_light_extent` and `four_map` x raytrace, reyes x rslo, slo = **24 new entries** (the scenes of these families have no zbuffer variant); the sweep is 957 + 24 = **981** entries,
`DeterminismSweep_shadow060-*` 66. `ctest -R 'DeterminismSweep_shadow060-(params|four)' -j2`: **24 of 24 pass** (`four_map` included: its own map frame runs in the sweep entry's working directory).

**Gate (T089), working tree, option OFF, before the table is regenerated** (`s060-p5-<label>`; swap gate 512 MB inline): G1 `-L architecture` **47 of 47**; G2 the five pinned-byte tests **5 of 5**; G3 `-L 'probe_depth|shadow236|smallscale'` **52 of 52**; `-L rslcompile` **38 of 38**; `-L 'shadow276|shadow060'` **504 of 504**
(144 + 360); `-L libshader` 35 of 37 (the two table tests, above; one skipped as before). G4: `oracle.py --record after-p5 --jobs 2` (`s060-p5-oracle`; 1040 scenes; the same 14 scenes exit 255 as in every earlier record) and `oracle.py --diff after-p4 after-p5`: **0 scenes moved**; no output file of any scene changed.
Record: `oracle/after-p5-macos.json`. G2 and the oracle are to be repeated after the table is regenerated (the compiler is rebuilt then: `builtinTables.cpp` adds two rows with the one-point rows' bits, so no stored mask should move).
**R17 audit.** `git diff --cached -- src tests | grep -c traceRayImpl`: 0. Every ray of the four-point path goes to `traceTransmission`'s bundles (`SHADOWEXPR_POST`, `jitShadow4`); no single-ray probe was added.

**Left for T076 and after.** T076 (the maintainer's confirmation to run `test_libshader_compiler_table_drift --emit`) is the stop of this report. Its request: the binary is
`/Volumes/Projects/Development/CLI/openrender-worktrees/060-shadow-consistency/build/src/libshader/tests/test_libshader_compiler_table_drift` (rebuilt after T075, so it carries the four engine rows); `~/.claude/bin/cpujob` writes nothing to stdout, so
`~/.claude/bin/cpujob s060-table-emit <binary> --emit > build/builtinTables.emit.cpp` is safe; diff it against `src/libshader/compiler/builtinTables.cpp` (expected: two more `shadow` rows in each table, `{"shadow", PARAMETER_DU | PARAMETER_DV | PARAMETER_TIME | PARAMETER_DERIVATIVE}`, `"shadow"`), and only then copy it over.
After T077: `LibShader_CompilerTableDrift`, `LibShader_UsedParametersTable` and `Compiler_ShadowFourPointBits` (remove its guard) green; G2 and the oracle again; T087 (the replay), the decision on `ShadingParity_JitPLDiagnostics`, `git add`, T090.

**Wider run (T089, `s060-p5-wide`):** `-L 'shading_parity|texture_tile|texture_only|volume|light_globals|closuremode|cellshading'`, 1631 tests: **1629 pass, 2 fail**: `ShadingParity_JitPLDiagnostics` (above, Phase 5's `samplebase`) and
`ShadingParity_IlluminationHook`, which is **not Phase 5's**: its `solar0` case asserts that `solar()` with no arguments sets `L = Ps` at every active point (`tests/shading_parity/test_illumination_hook.cpp:369-370`, `rsloOk`/`sloOk`, `.rslo` and `.slo`), which is the rule Phase 4 replaced (FR-009: a cone of PI, `L` the receiver's head-on direction at the world diagonal's length).
The Phase 4 gate did not run this label (its list was `-L 'shadow276|shadow060'`, `-L closures`, `-R ShadingContract_` and the others above), so the failure was not seen; it is reported for the same kind of decision (a pinned expectation changes, PAUSE) and not changed: the proposed change makes the `solar0` check read the new
direction (`-normalize(Ns) * D_w` for the probe's points, in the helper's own words: `libshader::solarVector`) and keeps the hook-on and hook-off structure of the test. Every other test of the label passes.

## Phase 5 closing (maintainer decisions of 2026-12-05, through the coordinator)

**T076, T077 (approved).** `~/.claude/bin/cpujob s060-table-emit build/src/libshader/tests/test_libshader_compiler_table_drift --emit > build/builtinTables.emit.cpp` (the binary rebuilt after T075), exit 0, 770 lines.
`diff src/libshader/compiler/builtinTables.cpp build/builtinTables.emit.cpp` was exactly the predicted one: two more `{"shadow", PARAMETER_DU | PARAMETER_DV | PARAMETER_TIME | PARAMETER_DERIVATIVE}` rows after line 327 and two more `"shadow"` names after line 749, nothing else.
Copied over (the `Compiler_ShadowFourPointBits` guard left with it). `LibShader_CompilerTableDrift`, `LibShader_UsedParametersTable` and `Compiler_ShadowFourPointBits` are green.

**T087 (approved).** `cp build/tests/shading_contract/replay-fresh.txt tests/shading_contract/replay/macos.txt` (the 32 lines of the diff recorded above: `tmin` and `t` of the 16 rays of `replay_shadow` shape 2 per backend), then `-R ShadingContract_TraceReplay_`: 8 of 8 pass. (The Linux record is T167.)

**Test expectations changed (maintainer-approved, 2026-12-05).**
- `ShadingParity_JitPLDiagnostics` (`tests/shading_parity/test_jit_paramlist_diagnostics.cpp`): the fixture's `trace(P, R, "bogus55", 1, "samplebase", 2)` is `"maxerror", 2` and the check expects `Unknown parameter: "maxerror"`; the test's meaning (trace() rejects a parameter that is only occlusion()'s) is kept. Cause: `CTraceLookup` accepts `samplebase` (research R7).
- `ShadingParity_IlluminationHook`, case `solar0` (`tests/shading_parity/test_illumination_hook.cpp`): the hook-off check expected `L = Ps` at every point; it now expects the cone of PI of FR-009 (contracts/solar.md rule 4): `L = -normalize(Ns) * D_w` = (0, 0, -1) at every point (`Ns` = (0, 0, 1), an empty world bound: D_w 1), in `.rslo` and `.slo`. A Phase 4 miss: the Phase 4 gate did not run `-L shading_parity`.
- From now on **`-L shading_parity` is part of every remaining phase gate** (Phases 6 to 11 and T162).

**T068 (coverage accepted).** The effects asserted for the parameters: `maxdist` (a probe), `samplebase` and `samplecone` (`differ` pairs of images). `label` has no pixel effect and is tested as accepted only (no `Unknown parameter`, both formats, both hiders); `samples` is exercised by the 1024-sample cases
(`four_extent`, `four_light_extent`, the sblur and footprint scenes), with no analytic expectation of its own. tasks.md T068 carries a dated note.

**Final gate (T089), option OFF, tree = the working tree, `s060-p5f-<label>`, swap gate 512 MB inline:**

| Gate | Command (after `ctest --test-dir build`) | Result |
|---|---|---|
| G1 | `-L architecture -j4` | 47 of 47 |
| G2 | `-R 'Shaders_BytesUnchanged\|ShaderCompilerImmutability\|Compiler_Bytes137\|Sloinfo_Output137\|ShaderMetadata_Shipped'` (after the table was regenerated) | 5 of 5: no stored mask or byte moved |
| G3 | `-L 'probe_depth\|shadow236\|smallscale'` | 52 of 52 |
| rslcompile | `-L rslcompile` | 38 of 38 |
| libshader | `-L libshader` | 38 of 38 (the two table tests and the bits test included) |
| shadow | `-L 'shadow276\|shadow060'` | 504 of 504 (144 + 360) |
| shading_parity | `-L shading_parity` | 1277 of 1277 |
| wider | `-R 'Shadow060_\|Shadow276_\|Compiler_ShadowFourPoint\|LibShader_\|ShadingContract_\|ShadingParity_JitPLDiagnostics\|ShadingParity_IlluminationHook\|Solar_\|ShadowEndpoints'` | 638 of 638 (one skipped as before) |

Earlier in the phase (same code, before the table): the label run `shading_parity|texture_tile|texture_only|volume|light_globals|closuremode|cellshading` passed 1629 of 1631 (the two failures are the two tests above), and the 24 new sweep entries passed.
The sweep is 981 entries. R17: no `traceRayImpl` in the staged diff of `src` and `tests`.

**G4 (final tree, after the table and the replay):** `s060-p5f-oracle` `oracle.py --record after-p5 --jobs 2` (1040 scenes, exit 0; the same 14 scenes exit 255 as in every earlier record) and `oracle.py --diff after-p4 after-p5`: **0 scenes moved**. Record: `oracle/after-p5-macos.json` (re-recorded on the final tree).
Moved images: none. Moved references: `tests/shading_contract/replay/macos.txt` (T087, approved), and the two test expectations above. T090: this section is the US3 report.


## Phase 6 (US4): deprecated spellings and the compiler warning (T091 to T103)

Worktree HEAD 120f4fec (Phase 5 committed); the oracle base is `oracle/after-p5-macos.json`. Release `build`; swap gate 512 MB inline. The option `OPENRENDER_060_RED_TESTS` was ON for the red run and OFF for the final runs.

**Tests (T091 to T093).**
- `Shadow060_deprecated_{warn,none,same,dep}_{raytrace,reyes}_{rslo,slo}` (16): `shadow_deprecated_probe.sl` calls `shadow(name, P, "samples", 4, "sampleBase", 1)` twice (float and colour) inside `illuminance` with the name parameter "shadow"; its twin `shadow_deprecated_twin.sl` says "raytrace" and "samplebase". `warn` counts the two messages in orender's output (exactly once each), `none` counts the word "deprecated" in the twin's (0), `same` compares the two images byte for byte, `dep` reads the probe's pixel. New driver mode `test_pixel_pair count` (stdout and stderr of one render, each needle exactly n times).
- `Compiler_ShadowOutsideIlluminance` (`test_shadow_outside_illuminance.cpp`, 13 fixtures in `src/libshader/tests/fixtures/shadow_outside/`): the warning on a literal "raytrace" or "shadow" outside `illuminance` in a surface, volume, displacement and imager shader (message, file and line, exit 0, the object written, `--diagnostics=json` severity warning), on the four-point form, on a function called inside and outside (one warning, at the call's own line) and on two calls of one shader (two, at their lines); none inside `illuminance`, in a light, with a variable or a map name for the name, for a function called only inside or never called. `.rslo` and `.slo`.
- `Compiler_NoNewShadowWarnings` (`test_no_new_shadow_warnings.cpp`): compiles every `.sl` of `shaders/` and `tests/` (920 compiles in a JIT build) with `oshader_all.py`'s include paths, requires exit 0 for every shader that compiled on the starting tree (the 96 that did not are the named skip list `reference/oshader_all_skip.txt`, generated from `tools/m9-before.json`) and the warning exactly twice on `shadow_nolight_surface.sl` and `shadow_afterloop_surface.sl` per format (H2), nowhere else.
- The message says "in a surface shader" / "in an imager shader": contracts/compiler-diagnostics.md wrote "a <type>", which is "a imager"; the article agrees with the word (`shaderTypeWithArticle`), the contract file was corrected.

**Test infrastructure found on the way (not a Phase 6 prediction).** The first red run had pair, count and probe tests of one scene fail with `TIFFReadScanline failed` because they ran at `-j4` over the same output file in the shared scratch directory (the three kinds of test of one scene); a latent race of Phase 5's pairs too. Every test of `tests/shadow` now holds a `RESOURCE_LOCK` named for its scene(s). Phase 5's results were not changed by it.

**Red evidence (T094), on the starting production code** (option ON, `s060-p6-redbuild`, `s060-p6-red2`; 18 tests): predicted and found.

| Test | Result | Failure |
|---|---|---|
| `Shadow060_deprecated_warn_*` (4) | red | `"shadow(\"shadow\", ...) is deprecated ..." 0 time(s), want 1` and the same for `"sampleBase"` |
| `Shadow060_deprecated_{none,same,dep}_*` (12) | green | expected controls: the two spellings already work and print nothing |
| `Compiler_ShadowOutsideIlluminance` | red | no warning on any warning fixture (`expected 1 warning(s) ...`); the quiet fixtures pass |
| `Compiler_NoNewShadowWarnings` | red | 824 compiles (the 4 failing checks are exactly the two named shaders in both formats: `expected 2 warning(s), found 0`); no shader failed to compile |
Approved: as predicted.

**Implementation (T095 to T098).**
- `shader.h`: `CShader::deprecationWarned` (`mutable std::atomic<unsigned>`) and `firstDeprecation(bit)` (`fetch_or`: once per shader description across threads, call sites and points).
- `shaderPl.cpp`: `CTraceLookup::bind` warns on `"sampleBase"` once per shader (`"sampleBase" is deprecated: use "samplebase" (shader <name>)`); it serves `trace()`, `transmission()`, `environment()`, `shadow()` and `shadow()`'s four-point form; `occlusion()`, `indirectdiffuse()` and `gather()` spell `samplebase` only and are unchanged. `shadowRay.{h,cpp}`: `warnDeprecatedShadowName`, called from `SHADOWEXPR_PRE`, `SHADOWEXPR4_PRE`, `jitEnvironment` and `jitShadow4` when the traced name is "shadow" (`shadow("shadow", ...) is deprecated: use "raytrace" (shader <name>)`); behaviour unchanged.
- Compiler: `CScriptContext::illuminanceDepth`, `warningAt` (as `errorAt`, a warning at a recorded position), `CIlluminationLoop::getCode` counts its body, `CBuiltinExpression::getCode` warns in the collecting traversal (literal name, not a light, depth 0, once per call node). No byte of any object moves.

**Green and M9 (T099).** Option ON: the 18 tests pass (the first run had one test-table error of mine, the missing article of one fixture's row; fixed). Guards removed (`SHADOW_GUARDED_FAMILIES` empty, the two compiler tests unconditional), reconfigured OFF, rebuilt, 18 of 18 pass.
`oshader_all.py` with the new `oshader` (`tools/m9-after.json`): 920 compiles, the same 96 fail; against `m9-before.json` **4 compiles differ**, exactly the two named shaders in both formats (`shadow_nolight_surface.sl` lines 7 and 8, `shadow_afterloop_surface.sl` lines 8 and 9, the new warning on each), the 58 compiles of shaders added since all succeed with no output, nothing else changed.
One-off byte guard: `surface_outside.sl` and `surface_two_calls.sl` compiled by `build/start-tree/oshader` and by the new `oshader`, `.rslo` and `.slo`: `cmp` identical (4 of 4).

**T100, T101.** The probes that spell `sampleBase` (`jit_pl_trace_probe`, `convergence_arealight`) now print the warning once per shader. `-L shading_parity` (1293) and `-R Convergence` (9) were run: no test checks a stderr for emptiness, none failed because of the warning. No expectation changed (T101: none found).
**Known flake seen in the shading_parity runs (not caused by Phase 6).** In 4 of 10 runs of `-R JitPL` at `-j4` (and in the first full `-L shading_parity` run) one `ShadingParity_JitPL*` test failed, a different one each time (`JitPL_envshadow_bias`; `JitPLEngaged_envshadow_samples_slo`, `orender failed with exit code 10` on `jittex-envshadow-base-slo.rib`); 4 of 4 runs at `-j1`, 12 of 12 runs of `-R JitPL_envshadow` and the next full `-L shading_parity` run (1293 of 1293) pass. These tests render scenes that Phase 6 does not touch (no `shadow("shadow")`, no `sampleBase`; they share their output tifs, `remove()`d by each test, across concurrent cases). Raised to the coordinator, not changed.

**Phase 6 gate (T102), option OFF, working tree** (`s060-p6f-<label>`; swap gate 512 MB inline): G1 `-L architecture` **47 of 47**; G2 the five pinned-byte tests **5 of 5** (no compiled byte moved because of the warning; `Compiler_Bytes137` and `Sloinfo_Output137` included); G3 `-L 'probe_depth|shadow236|smallscale'` **52 of 52**;
`-L rslcompile` **38 of 38**; `-L libshader` **40 of 40** (one skipped as before; the two new compiler tests included); `-L 'shadow276|shadow060'` **520 of 520** (144 + 376); `-L shading_parity` **1293 of 1293** (second run; see the flake note above); `-R Convergence` 9 of 9.
G4: `oracle.py --record after-p6 --jobs 2` (1040 scenes, the same 14 exit-255 scenes) and `oracle.py --diff after-p5 after-p6`: **0 scenes moved**. Record `oracle/after-p6-macos.json`. No reference or threshold moved. R17: `git diff --cached -- src tests | grep -c traceRayImpl`: 0 (Phase 6 adds no ray). The sweep is unchanged at 981 entries. T103: this section is the US4 report.

## Phase 7 (US5): a frame that only calls `shadow()` is still (T104 to T117)

Worktree HEAD b3333753 (Phase 6 committed); the oracle base is `oracle/after-p6-macos.json`. Release `build`; swap gate 512 MB inline. `OPENRENDER_060_RED_TESTS` ON for the red run, OFF for the final runs.

**Tests (T104 to T106).**
- `ShadingTime_ShadowStill_{rslo,slo}` (`tests/cellshading/test_shadow_still.cpp`, nine new shaders `cell_{shadow,env,transmission,visibility}_surface`, `cell_{dtime,dpdtime}_surface`, `cell_{shadow,transmission,visibility}_light`): the grid-shade observer on reyes and on the raytrace hider with `camerahits` `cells`. Still (static, 1 time, the plain frame's grid count): each of the four builtins in a surface and in a light, and a closed shutter with a moving object. Not still (17 times): `time`, `dtime`, `dPdtime` read by a surface, `time` by a light, and a builtin shader with a moving object, a moving transformation or camera motion.
- `State_TimeGlobalsHook` (`tests/unit/state/test_state_time_globals.cpp`): `CAttributes::timeGlobals` is 0 with no hook, is recomputed on `bindSurface`, `bindDisplacement`, `addLight`, `removeLight`, and a copy keeps it.
- `Shading_TimeGlobalsLoaders` (`tests/shading_system/test_time_globals_loaders.cpp`, nine `tg_*` shaders, `.rslo` and `.slo`): `CShader::timeGlobals` is 0 for a shader with only a builtin (whose `usedParameters` still has `PARAMETER_TIME`) and the exact bit for a reader; the pure compatibility function `libshader::sloTimeGlobals`.
- `Compiler_TimeGlobalsNode` (`src/libshader/tests/test_time_globals_node.cpp`, ten fixtures in `fixtures/time_globals/`): `oshader --jit` writes `openrender.shader.timeglobals` only for a global read (decimal "64", "128", "32768", "192") with the format record 2.2.0, none and 2.0.0 for the builtin-only shaders, and no pinned `.slo` of `build/shaders` and the probe directory carries the node.

**Red predictions (written before the run, T107).**

| Test | Predicted |
|---|---|
| `ShadingTime_ShadowStill_{rslo,slo}` | builds; fails at run time: the four builtin surfaces and the three lights make the still frame not static (17 times) |
| `State_TimeGlobalsHook` | does not build (`CAttributes::timeGlobals`, the hook member) |
| `Shading_TimeGlobalsLoaders` | does not build (`libshader/shading/timeGlobals.h`, `CShader::timeGlobals`) |
| `Compiler_TimeGlobalsNode` | builds; fails at run time: no node, format 2.0.0 for the readers |

**Red evidence (T107), on the starting production code** (option ON, `s060-p7-redbuild` with `-k`, `s060-p7-red`; 5 tests): predicted and found.

| Test | Result | Failure |
|---|---|---|
| `ShadingTime_ShadowStill_rslo`, `_slo` | red (run time) | 119 checks passed, 28 failed in each format: the seven builtin cases (four surfaces, three lights) x two hiders x two checks |
| `State_TimeGlobalsHook` | Not Run | build error: `no member named 'timeGlobals' in 'CAttributes'` |
| `Shading_TimeGlobalsLoaders` | red (build) | build error: `libshader/shading/timeGlobals.h` not found (both modes: no such file) |
| `Compiler_TimeGlobalsNode` | red (run time) | for `reads_time`, `reads_dtime`, `reads_dpdtime`, `reads_all`, `light_reads_time`: no node, record 2.0.0 (the three checks each) |

Grid counts of the starting code (the grid-shade observer, a four-grid test scene): a plain surface 4 grids, static, 1 time; each of `cell_shadow_surface`, `cell_env_surface`, `cell_transmission_surface`, `cell_visibility_surface` and the three lights **68 grids, not static, 17 times** on reyes and on the raytrace hider; the readers of `time`, `dtime`, `dPdtime` (surface) and `time` (light) 68 grids, 17 times (correct); shadow surface or light with a moving object 85 grids on reyes, 75 on raytrace; shadow surface with camera motion 68; with a moving transformation 85 and 75; a closed shutter with a moving object 4 grids, static.
Approved: as predicted.

**Implementation (T108 to T110).**
- `shader.h`/`shader.cpp`: `CShader::timeGlobals` (0 by default) and `CShaderInstance::timeGlobals()` (virtual, default 0; `CProgrammableShaderInstance` answers its parent's). The accessor is not marked `override` (the class marks none of its members, and a lone `override` is a `-Winconsistent-missing-override` error under `-Werror`).
- `.rslo` loader (`rslo.y`): `currentData.timeGlobals |= var->usageMarker & (TIME | DTIME | DPDTIME)` next to the used-parameters OR of a global operand; never from a builtin's row (`opcodes[i]`, `functions[i]`).
- `.slo`: `computeTimeGlobals(ir)` (`llvmEmitter.cpp/.h`: the name half of `computeUsedParameters`, no table row) writes `openrender.shader.timeglobals` (a decimal string) only when non-zero. `sloFormat.h`: `SLO_FORMAT_MINOR` 2, `SLO_FORMAT_MINOR_DSO` 1, `SLO_FORMAT_MINOR_TIMEGLOBALS` 2, a history line; the record is 2.2.0 for a module with the node, 2.1.0 for a DSO-only module, 2.0.0 otherwise (`test_format_versions` unchanged and green). Loader: `extractMetadataFromModule` reads the node, or, with no node, scans the module's declared functions for `op_shadow*`, `op_environment*`, `op_transmission*`, `op_visibility*` (`rfind`, LLVM 15 has no `starts_with`); `sloLoader.cpp` applies `libshader::sloTimeGlobals()` (new header `timeGlobals.h`).
- Graphics State: `SShaderParameterHooks::timeGlobals` (third member, may be null), `CAttributes::timeGlobals` (0 at construction, recomputed in `checkParameters()` beside `usedParameters`, copied with the attributes), Shading's `shaderTimeGlobals()` (`shaderParameters.cpp`, installed by `shaderParameterHooks()`, never from `rendererDeclarations.cpp`; the same walk as `usedShaderParameters`, a governing Bxdf's substitute surface included), and `noteObject` in `rendererFrame.cpp` reads `attributes->timeGlobals`.

**Two test-side corrections found at the first green run (neither moves a prediction).**
- `Shading_TimeGlobalsLoaders`, `.rslo` mode: the contract double's table of globals has no usage markers (`CVariable v = {}`), so a reader's time bit never reached the loader. The test now gives `time`, `dtime`, `dPdtime` the markers `declarations.cpp` gives them. Production is unchanged.
- `State_TimeGlobalsHook`: the test used the implicit copy of `CAttributes` (it double-freed the light list: SIGTRAP); it now uses the pointer copy constructor the renderer uses.

**Green (T111), option ON then OFF** (`s060-p7-green2`, `s060-p7-off`; the guards of the four registrations removed, reconfigured with `OPENRENDER_060_RED_TESTS=OFF`, rebuilt): `ShadingTime_ShadowStill_{rslo,slo}`, `State_TimeGlobalsHook`, `Shading_TimeGlobalsLoaders` (rslo and slo), `Compiler_TimeGlobalsNode` pass, and `ShadingTime_StaticDecision` is unchanged and green.
Grid counts after (a four-grid scene): each of the four builtin surfaces and the three lights now **4 grids, static, 1 time** on reyes and on the raytrace hider (before: 68 grids, 17 times); the readers of `time`, `dtime`, `dPdtime` and a light that reads `time` stay 68 and 17; a builtin shader with a moving object (85 and 75), camera motion (68) or a moving transformation (85 and 75) stays 17 times; a closed shutter with a moving object 4.

**G2 and `-L shading_system`/`-L shaderformat` (T112, in progress): one UNPREDICTED reference move, waiting for the maintainer.** `-L cellshading` 129 of 129, `-L state` 28 of 28, the five pinned-byte tests 5 of 5 (no pinned shader gained the node, and the `.slo` bytes of the 137 are unchanged), `-L 'shading_system|shaderformat'` 10 of 11: `ShaderFormat_Precedence` differs from `tests/shaderformat/reference/macos/precedence.txt` at lines 258 and 269 and nowhere else: `(v1.0.0, .slo format 2.1.0)` became `... format 2.2.0)`. The text is the loader's own SUPPORTED version (`sloLoader.cpp` prints `SLO_FORMAT_MINOR`) in the "Failed to locate DSO function probe_add" warning; the approved Q3 step of `SLO_FORMAT_MINOR` from 1 to 2 moves it. No image, no threshold. Proposed: the same two-line text substitution in `reference/macos/precedence.txt` and `reference/linux/precedence.txt` (the Linux lines 258 and 269 carry the same text), the Linux file confirmed by the Linux validation. Not applied: no reference is re-captured without approval; the test is red until then.

**`ShaderFormat_Precedence` reference (maintainer-approved 2026-12-05).** Cause: the approved Q3 stepped `SLO_FORMAT_MINOR` from 1 to 2, and the loader's "Failed to locate DSO function probe_add" warning prints the loader's own supported version. The two-line text substitution `.slo format 2.1.0` to `2.2.0` (lines 258 and 269) was made in `tests/shaderformat/reference/macos/precedence.txt` and `reference/linux/precedence.txt`, nothing else changed in either. The Linux file is to be confirmed at the Linux validation.

**T112 closed.** After the approved two-line reference substitution above: `ShaderFormat_Precedence` green; `-L 'shading_system|shaderformat'` 11 of 11; the five pinned-byte tests 5 of 5. Of the 1745 `.slo` in the build tree (read with `llvm-dis`), exactly **10** carry `openrender.shader.timeglobals` and record format 2.2.0, none of them pinned (none is in `build/shaders` or the probe directory; `Compiler_TimeGlobalsNode` scans both):
- the four unpinned shaders that read a time global and existed before: `tests/cellshading/shaders/cell_time_surface`, `cell_time_light`, `tests/visual/implicithit/implicit_hit_time`, `tests/shading_contract/shaders/cv_globals`;
- the six this phase writes: `cell_dtime_surface`, `cell_dpdtime_surface`, and `tg_reads_time`, `tg_reads_dtime`, `tg_reads_dpdtime`, `tg_reads_time_and_shadow` (`tests/shading_system/shaders`).
No other `.slo` (`cell_space_surface`, `sit_marker`, `probe_init`, the `cm_bind_*` and the others one might expect) names a time global, so none gained the node; `.rslo` bytes are not touched by the phase at all.

**T113, T114: nothing moved.** `oracle.py --record after-p7 --jobs 2` (`s060-p7-oracle`; 1040 scenes, the same 14 exit-255 scenes) and `oracle.py --diff after-p6 after-p7`: **0 scenes moved** (record `oracle/after-p7-macos.json`). The default determinism set `-L '^determinism$'` (169, which holds the open-shutter scenes with shadow/environment/transmission/visibility callers) 169 of 169. The grid-shade observer covers the scenes built in C++ (`ShadingTime_ShadowStill_*`, the table of Grid counts above). No reference or image moved because a frame became static, so T114 has no scene to approve: it is empty and the phase continues. The only reference change is the approved `precedence.txt` text.

**T115: sweep entries.** Two new families in `gen_scenes.py` (`still`: `still_surface`, a surface's traced `shadow()`, and `still_light`, a light's, each with `Shutter 0 1` and nothing moving; raytrace and reyes, `.rslo` and `.slo`): 8 scenes, 8 `Shadow060_still_*` probes (the pixel equals the closed-shutter value, tolerance 1e-6) and 8 sweep entries in the `spec 060` block of `tests/visual/determinism-scenes.cmake`. The sweep is now **989 entries** (981 + 8; 74 `DeterminismSweep_shadow060`, which pass 74 of 74 at `-j2`).

**Phase 7 gate (T116), option OFF, working tree** (`s060-p7g-*`; swap gate inline, 1.2 GB free or more): G1 `-L architecture` **47 of 47**; G2 the five pinned-byte tests **5 of 5**; G3 `-L 'probe_depth|shadow236|smallscale'` **52 of 52**; G4 the oracle **0 moved**; `-L cellshading` **129 of 129**; `-L state` **28 of 28**; `-L 'shadow276|shadow060'` **528 of 528** (520 + the 8 `still` probes); `-R DeterminismSweep_shadow060` **74 of 74**; `-L shading_parity` **1301 of 1301**; `-L libshader` **42 of 42**; `-L rslcompile` **38 of 38**; `-L '^determinism$'` **169 of 169**. No JitPL test failed in any run of the phase (#297 did not recur). R17: `git diff --cached -- src tests | grep -c traceRayImpl`: 0 (Phase 7 adds no ray). T117: this section is the US5 report.

## Phase 8 (US6): a shadow map name reaches a shadow map, and MakeShadow reads what the renderer writes (T118 to T129)

Worktree HEAD 4d554864 (Phase 7 committed); the oracle base is `oracle/after-p7-macos.json`. Release `build`; swap gate 512 MB inline. `OPENRENDER_060_RED_TESTS` ON for the red run, OFF for the final runs. T148 (the CLAUDE.md task) is not in this phase.

**What the reproductions show** (read-only `gh issue view`, and the code). A `"shadow"` display writes the depth with the `file` driver (strips); at the end of the frame the renderer calls `RiMakeShadowV(file, file)` on it, in place (`rendererDisplay.cpp:243`), so the file the user finds is the *tiled* baked map (32 x 32 tiles, float, LZW, the two Pixar matrices), and a later `MakeShadow` of it reads a tiled TIFF with `TIFFReadScanline` (`CTiffImageInput::readImage`), fails at scanline 0 and, because the callers of `readImage` in `texmake.cpp` ignore its result, bakes whatever the buffer held. Under a name that is not `.tif`/`.tiff` (a `.z`), `createImageInput` refuses the suffix, at the display's own in-place bake and at the user's `MakeShadow`, and writes no map.

**Tests (T118, T119).**
- `ImageInput_TiledTiffRead` (`tests/unit/image_input/test_image_input_tiled.cpp`): eight sample layouts (8, 16, 32-bit unsigned, 32-bit float; one, three and four samples) x five sizes (partial edge tiles on both axes, one exact tile, one row, one column) x LZW and raw x tiles 16 and 32 = 160 cases; each file is written by the test with libtiff as strips and as tiles from the same pattern; the strip read, the tiled read and the data must agree byte for byte.
- `ImageInput_TiffMagicByContent` (`test_image_input_magic.cpp`): the four TIFF headers (classic and BigTIFF, both byte orders) under `.z`, `.dat`, no suffix and two more unknown suffixes are a TIFF input; a whole TIFF under `.z` opens and reads; a PNG under `.tif` is still the TIFF input and an ordinary read error, a TIFF under `.png` the PNG input and an ordinary read error; JPEG, TGA, BMP, WebP, text, an empty file, a three-byte file, `II` + `*` + a wrong fourth byte and a missing file keep the refusal (`nullptr`).
- `Texmake_FailedReadWritesNothing` (`test_texmake_failed_read.cpp`): a TIFF whose one strip offset points past the end of the file opens and cannot be read; `otexmake` on it (a texture, `-shadow`, `-envlatl`) writes no output and says `Failed to read the source image` once; the same data intact is the control that bakes. The exit status is not asserted (GitHub #174 stays open, decision D6).
- `TextureSystem_FamiliesByKind` (`tests/unit/texture_tile/test_texture_system_families.cpp`): a shadow map made by the test from a depth image is the name that gives both kinds; texture then environment, and environment then texture, are two objects with no report, the environment is the shadow map (`textureinfo` type `"shadow"`), both are cached, `Info` answers the environment; a texture file asked for as an environment is the existing `Failed open environment` error once with a substitute that is not the texture; `Info` inserts into the family of what it loaded.
- `Shadow060_makeshadow_256_{raytrace,reyes,zbuffer}` (`run_makeshadow.cmake` mode `tiled`, `tiff_strip_copy.cpp`, new): the scene renders a `"shadow"` display and calls `MakeShadow` on the file the renderer baked; the render says nothing about a scanline or a read, exits 0 and writes the map; `tiff_strip_copy` (libtiff only) writes directory 0 of that file as an uncompressed strip TIFF with the same samples and matrices; `MakeShadow` of the copy is a second map; the two maps are equal under `cmake -E compare_files` (Q4, M6).
- `Shadow060_makeshadow_265_{raytrace,reyes,zbuffer}` (mode `suffix`): the display file is `...-depth.z`: the render (its in-place bake and the `MakeShadow`) and `otexmake -shadow` say nothing about an unsupported format and write their maps. `Shadow060_makeshadow_265_refused` (mode `refused`): a text file under a `.z` name is refused by `MakeShadow` and by `otexmake`, once each, and writes no map.
- `Shadow060_samename_*` (`shadow_samename_{ab,ba,shd,tex}.sl`, 24 scenes: three hiders x two formats x four variants, each making its own map in frame 1 and using it in frame 2 with `texture(map, s, t)` and `shadow(map, P)`): `Shadow060_samename_order_*` (6): the image with texture first equals the image with shadow first; `Shadow060_samename_shadow_{ab,ba}_*` and `..._texture_{ab,ba}_*` (24): the shadow channel of either order equals the shadow-only control's and the texture channel the texture-only control's. New `test_pixel_pair chaneq` mode.

**Red predictions (written before the run, T120).**

| Test | Predicted |
|---|---|
| `ImageInput_TiledTiffRead` | red at run time: every tiled case fails its read; every strip case passes |
| `ImageInput_TiffMagicByContent` | red at run time: the 20 unknown-suffix headers and the whole TIFF under `.z` are `nullptr`; the known-suffix and refusal checks pass |
| `Texmake_FailedReadWritesNothing` | red at run time: each of the three bakes of the unreadable source writes an output file and reports no failed read; the controls pass |
| `TextureSystem_FamiliesByKind` | red at run time: the two kinds of one name are one object |
| `Shadow060_makeshadow_256_*` (3) | red: the render prints `Can not read scanlines` / `Failed to read scanline` (and exits non-zero) |
| `Shadow060_makeshadow_265_{raytrace,reyes,zbuffer}` (3) | red: `Unsupported or unrecognized source image format` and no map |
| `Shadow060_makeshadow_265_refused` | green (the refusal is today's behaviour; the control) |
| `Shadow060_samename_*` (30) | red where a name's second kind is the first kind's object (a crash or a different image); some may pass by chance, that is recorded |

**Red evidence (T120), on the starting production code** (option ON; `s060-p8-redbuild*`, `s060-p8-red*`; 41 tests): predicted and found.

| Test | Result | Failure |
|---|---|---|
| `ImageInput_TiledTiffRead` | red (run time) | 160 cases, 480 failed checks: in every case the tiled file does not read, does not equal the data and does not equal the strip read; the strip checks all pass |
| `ImageInput_TiffMagicByContent` | red (run time) | 23 failed checks: the 20 headers under unknown suffixes and the whole TIFF under `.z` (`createImageInput` is `nullptr`, so it does not open or read); the known-suffix and refusal checks pass |
| `Texmake_FailedReadWritesNothing` | red (run time) | 6 failed checks: in each of the three bakes the output file exists and `Failed to read the source image` appears 0 times (the reader's own `TIFF: Read error on strip 0` and `Failed to read scanline 0` are printed); the three readable controls pass |
| `TextureSystem_FamiliesByKind` | red (run time) | 7 failed checks: the texture and the environment of one name are one object, in both orders; the texture file asked for as an environment answers the texture with no `Failed open environment` error; `Info` and a later `shadow()` do not get their own family |
| `Shadow060_makeshadow_256_{raytrace,reyes,zbuffer}` | red | `TIFF: Can not read scanlines from a tiled image` and `Failed to read scanline 0` at the `MakeShadow` line, orender exits 255 |
| `Shadow060_makeshadow_265_{raytrace,reyes,zbuffer}` | red | `Unsupported or unrecognized source image format "./...-depth.z"` at `WorldEnd` (the display's own bake) and at the `MakeShadow` line, orender exits 255, no map |
| `Shadow060_makeshadow_265_refused` | green | the control: today's refusal, once from `MakeShadow` and once from `otexmake`, no map |
| `Shadow060_samename_*` (30: 6 order, 24 channel) | red, all 30 | `orender failed with exit code 10` or `11` (SIGBUS, SIGSEGV): a texture object used as an environment, or the reverse; none passed by chance |
Approved: as predicted.

**Four corrections of my own test files, found at the first red runs (none moves a prediction; production unchanged).** (1) `test_texture_system_families.cpp` had an unused variable (`-Werror`) and passed the resolver a full path for the depth image (the resolver prepends its directory). (2) `shadow060_makeshadow` did not set `SHADERS`, so the scene's `defaultsurface` and `defaultlight` were not found and orender exited 255 before the message under test; it now sets `SHADERS=${OPENRENDER_TEST_SHADERPATH}`. (3) `test_pixel_pair chaneq` counted its arguments one too high (`argc < 10`, it is 9). The first red run of the 256, 265 and samename tests was therefore thrown away and redone; the table above is the second run (the families test the third).

**Implementation (T121 to T124).**
- `textureSystem.cpp` (T121): two `CTrie` families, `textures` and `environments`, deleted together in the destructor (they hold distinct objects). `handle(name, Texture)` searches and inserts the first, `handle(name, Environment)` the second (each load that cannot give its kind is the existing `Failed open texture`/`Failed open environment` error once, with a substitute of that kind). `Info` answers a real object already cached, environments first, then textures; otherwise it loads an environment, then a texture, into the family of what it loaded; a substitute left by an earlier failed lookup of either kind is the answer only when nothing loads (the old single-family behaviour, which `TextureSystem_InfoMiss` keeps: a miss returns `nullptr` and caches nothing). Texturing only, no new edge, the load lock rule of gotcha 25 unchanged (`handle()` is not re-entered).
- `imageInputTiff.cpp` (T122): `CTiffImageInput::readImage` reads a tiled TIFF with `TIFFReadTile`, tile by tile, clipping the partial edge tiles into the scanline layout (contiguous samples only; separate planes of a multi-sample tiled file are an error); a strip file keeps the scanline path.
- `imageInput.cpp` (T123): `sourceFormat()` takes a TIFF header (`II*\0`, `MM\0*`, BigTIFF `II+\0`, `MM\0+`) as `ESourceTiff` for a suffix the table does not know only; the one table serves the legacy and the OIIO backends. A known suffix is never second-guessed; any other file keeps the refusal ("Unsupported or unrecognized source image format", once per caller).
- `texmake.cpp` (T124): `readSourceImage()` reports a failed `readImage` once (`Failed to read the source image "<file>"`, after the reader's own scanline or tile message) and the four bakes that read one image (`makeTexture`, `makeSideEnvironment`, the spherical and the cylindrical environment) write nothing for it; the cubic environment, whose sink had already begun the file, removes it. `otexmake`'s exit status is untouched: GitHub #174 (exit 0 for an undecodable source) and #172 stay open, named only (decision D6).

**Green and the guards removed (T125).** Option ON: the 41 tests of the red run pass (52 with the other `ImageInput_*` and `TextureSystem_*` tests). The guards were removed (the three `image_input` registrations, `TextureSystem_FamiliesByKind`, and `SHADOW_GUARDED_FAMILIES` is empty again), reconfigured with `OPENRENDER_060_RED_TESTS=OFF`, rebuilt, re-run: 41 of 41; `-L texture_tile` 16 of 16, `-L texture_only` 3 of 3, `-L imageio` 5 of 5 (the OIIO-off registrations), `-L state` 28 of 28, `-L image_input` 10 of 10.

**M6 (T126).** `Shadow060_makeshadow_256_{raytrace,reyes,zbuffer}` is the record: the `"shadow"` display's baked (tiled) depth file is read by `MakeShadow` with no scanline, TIFF or read message and exit 0, and the map it writes equals, under `cmake -E compare_files`, the map `MakeShadow` writes from the strip copy of the same depth data (`tiff_strip_copy`, libtiff only, never `tiffcp`), for all three hiders. The old output of the reproduction is not the reference (Q4: it may have been made from an unread buffer). The OIIO-on registrations (`build-oiio`) were not run (decision D5, approved 2026-12-04): the content test sits in the one table both backends share and the OIIO `readImage` is untouched. GitHub #174 and #172 overlap only at `otexmake`'s status, which no test of this phase asserts.

**Same-name result (T118, T127).** One name used by `texture()` and `shadow()` gives two objects, in both orders, under reyes, zbuffer and raytrace and both formats: the order images are equal, the shadow channel equals the shadow-only control's and the texture channel the texture-only control's (30 tests green; red they were SIGBUS or SIGSEGV). Six sweep entries (`samename_ab`, 3 hiders x 2 formats) join the `spec 060` block: **995 entries** (989 + 6; 80 `DeterminismSweep_shadow060`, which pass 80 of 80 at `-j2`).

**Phase 8 gate (T128), option OFF, working tree** (`s060-p8-*`; swap gate inline, 1.2 GB free or more): G1 `-L architecture` **47 of 47**; G2 the five pinned-byte tests **5 of 5**; G3 `-L 'probe_depth|shadow236|smallscale'` **52 of 52**; G4 `oracle.py --record after-p8 --jobs 2` (1040 scenes, the same 14 exit-255 scenes, `oracle/after-p8-macos.json`) and `--diff after-p7 after-p8`: **0 scenes moved** (baked textures included); `-L 'shadow276|shadow060'` **565 of 565** (528 + the 37 new: 3 + 3 + 1 MakeShadow, 30 same-name); `-R DeterminismSweep_shadow060` **80 of 80**; `-L cellshading` **129 of 129**; `-L libshader` **42 of 42**; `-L rslcompile` **38 of 38**; `-L shading_parity` **1331 of 1331**; `-L '^determinism$'` **169 of 169**. No JitPL failure in any run (#297 did not recur). No reference, image or threshold moved; the only edits to existing files of tests are registrations and the generators' additions. R17: `git diff --cached -- src tests | grep -c traceRayImpl`: 0 (Phase 8 adds no ray). Edited production files were not clang-format clean before the phase, so none was formatted. T129: this section is the US6 report.

## Phase 9 (US7): the tests that stand for traced shadows test them (T130 to T139)

Worktree HEAD f136346a (Phase 8 committed); the oracle base is `oracle/after-p8-macos.json`.

**T130, the proposed change to `jit_pl_envshadow_probe` and its scenes (waiting for the maintainer; nothing edited yet).** `cl_gate_probe` was redefined and approved in Phase 3 (T049 to T051). Today `jit_pl_envshadow_probe` calls `shadow(shadowmap, P, ...)` from the surface body, outside `illuminance`, so with the name "raytrace" the traced form answers 0 and builds no ray (GitHub #236; the CMake comment says so for `maxdist`): the blue channel of every `raytrace_*` case is a constant 0, and the case list excludes it (`raytrace_maxdist` is `-`, `raytrace_bias` lists 2 although a traced call ignores the call's `"bias"`).
1. `tests/shaders/probes/jit_pl_envshadow_probe.sl`: the signature and the two `environment()` calls (red, green) stay as they are. The `shadow()` call moves inside a light loop and is summed over the lights:
```
    float sh = 0;
    illuminance(P) {
        sh += shadow(shadowmap, P, "blur", blur, "width", width, "fill", fill, "samples", samples,
                     "bias", bias, "samplecone", samplecone, "maxdist", maxdist, "filter", filter);
    }
    Ci = color((comp(e, 0) + comp(e, 1) + comp(e, 2)) / 3, ef, sh);
```
The header comment says blue is "shadow() float form, summed over the lights in an illuminance(P) loop". The parameter list is unchanged (so `sloinfo137` does not move); the shader's `.rslo` and `.slo` bytes do (decision 7, FR-030): the only pinned shader that moves. With a map name (the non-traced cases) the blue channel is the map's value summed over the lights (two lights: up to 2), identical in both backends.
2. `examples/rib/tests/jit-texture-probe.rib.in` gains two placeholders, set only for the `envshadow` probe (the texture probe's scenes stay byte-identical): `@EXTRA_SCENE@` before the probe's `AttributeBegin` blocks, and `@CASE_ATTRIBUTES@` before the probe's `Surface`:
   - `@EXTRA_SCENE@` (envshadow): `LightSource "pointlight" 2 "intensity" [30] "from" [-1.5 2.5 -3]` and an occluder `AttributeBegin  Attribute "visibility" "int camera" [0]  Attribute "visibility" "int transmission" [1]  Attribute "visibility" "string transmission" ["opaque"]  Surface "matte"  Disk ...  AttributeEnd` (the scenes of `tests/shadow` use the same attribute trio) placed between the light and the upper left of the sphere, so a traced shadow covers part of the sphere. The exact position and radius are set by measurement in T131: the blue channel of `raytrace_base` must hold both a shadowed and a lit region (the engaged control below proves it: if the occluder shadowed nothing, `raytrace_maxdist` could not differ). The existing `distantlight` stays, so the sum has two lights.
   - `@CASE_ATTRIBUTES@`: empty except for the new case.
3. `tests/visual/CMakeLists.txt` (the `_jittex_cases` table; the entries gain a sixth field, `-` for none, the attribute lines of the case):
   - `envshadow|raytrace_maxdist`: engaged channels `-` becomes `2`: the call is now in the light loop, so `"maxdist" [0.3]` ends the ray before the occluder and blue differs from `raytrace_base` (the engaged control is also the proof that the occluder shadows part of the sphere).
   - `envshadow|raytrace_bias`: `0,1,2` becomes `0,1`: `environment()` keeps `"bias"` (R6), a traced `shadow()` ignores the call's `"bias"` (decision 2, FR-014), so blue cannot engage it.
   - new `envshadow|raytrace_tracebias`: `Attribute "trace" "bias" [2]` as the case's attribute line, no call parameter, engaged channel `2` (a trace bias of 2 starts every ray beyond the occluder: nothing is shadowed), base `raytrace_base`.
   - the other `envshadow` cases keep their lists; `raytrace_samples_cone` and `raytrace_blur` keep `0,1,2` (the two `environment()` channels still engage them, blue may too).
   - the header comment: the "maxdist on shadow("raytrace")" paragraph is replaced by one saying the traced call sits in the light loop and `Shadow236_maxdist_*` is a second control of it, and the `bias` paragraph says the call's bias is the map form's only.
   - the `ShadingParity_JitPL_envshadow_*` parity (`.rslo` against `.slo`, bit-identical) is unchanged as its own check, and now runs the traced call in both backends; `ShadingParity_JitPLEngaged_envshadow_raytrace_{maxdist,tracebias}_{rslo,slo}` are the two new controls that engage the traced channel in each format.
4. Consequences, to be done at their tasks: `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` are red for `jit_pl_envshadow_probe` alone from T131 until the re-capture of T136 (T135 is its own approval); the Linux lines are T167. `sloinfo137` and the counts of 137 do not change. The sweep (T137) already holds the `shadow060` families; the envshadow scenes are not sweep entries, so none is added unless the maintainer wants them.

**T130 approved (maintainer, 2026-12-05, through the coordinator): the redefinition exactly as proposed above, with no extra sweep entry.**

**T131 (done as approved).** `jit_pl_envshadow_probe.sl`: the `shadow()` call is inside `illuminance(P) { sh += shadow(...); }`. `examples/rib/tests/jit-texture-probe.rib.in`: the two placeholders `@EXTRA_SCENE@` and `@CASE_ATTRIBUTES@` (empty for the texture probe, whose scenes are byte-identical). `tests/visual/CMakeLists.txt`: the `_jittex_cases` entries carry a sixth field; `raytrace_maxdist` engages 2, `raytrace_bias` lists 0,1, new `raytrace_tracebias` (`Attribute "trace" "float bias" [2]`) engages 2; the envshadow scenes get a `pointlight` at (-1.5, 2.5, -3) and a camera-invisible, transmission-visible quad at z = -1.8 over x -1.6 to -0.4, y 0.9 to 2.2 (a ray from the sphere's upper left to the light crosses z = -1.8 near (-1.0, 1.54)); the header comment is updated. The geometry needed no adjustment: the first run engaged both new controls.

**T132: green.** `ctest -R 'ShadingParity_JitPL|ClosureMode_Gate_'` (`s060-p9-greentest`, `-j2`; the texture cases included, which did not change): **90 of 90**, among them the envshadow raytrace parity cases, `ShadingParity_JitPLEngaged_envshadow_raytrace_{maxdist,tracebias}_{rslo,slo}` (the traced shadow channel engages in both formats) and `ClosureMode_Gate_{interp,jit}`.

**T133: the mutation runs (SC-008), local and never staged; both reversed with the Edit tool.**
- Mutation 1 (the one tasks.md names): `shadowEndpoints` takes `ShadowSide::None` instead of `shadowSide(state)`. Rebuilt, same selection: **9 of 90 fail**: `ShadingParity_JitPL_envshadow_raytrace_{base,samples_cone,bias,maxdist,blur,tracebias}` (the `.rslo` against `.slo` parity: only the JIT asks `shadowEndpoints`), `ShadingParity_JitPLEngaged_envshadow_raytrace_{maxdist,tracebias}_slo`, `ClosureMode_Gate_jit`. Both probes fail.
- Mutation 2 (because the interpreter asks `shadowSide()` itself, mutation 1 leaves it alone): `shadowSide()` always answers `None`. **6 of 90 fail**: `ShadingParity_JitPLEngaged_envshadow_raytrace_{maxdist,tracebias}_{rslo,slo}` and `ClosureMode_Gate_{interp,jit}`: the traced channel is dead in both formats and both probes see it (the parity cases stay green because both backends agree on 0, which is why the engaged controls exist).
- Reversed: `git diff -- src/libshader/shading/shadowRay.cpp` and `git diff --cached -- ...` are both empty (0 lines); rebuilt, the selection is **90 of 90** again.

**T134: #148 record.** `git cat-file -t ba7a51ca` is `commit`; `git merge-base --is-ancestor ba7a51ca HEAD` is true (it is an ancestor of this branch's HEAD). #148 was verified fixed on the starting tree (T026) by the save and restore of `inShadow` that came with commit `ba7a51ca` (spec 056); this spec does not claim the fix. On the final production code (`build-debug` rebuilt in one chunk, incremental, `s060-p9-dbgbuild-1`; `s060-p9-nested`): the three tests fail exactly as at T026 with the pre-existing, accepted `Assertion failed: (numXforms == 0), function check, file stats.cpp, line 278` at `RiEnd` (GitHub #295, a sibling of #17); the renders complete and report what they reported on the starting tree: `sit_nested_transmission` 14 reports, 12 at ray depth >= 1, 0 not in a shadow, 26 markers; `sit_nested_shadow` 18, 16, 0, 20; `ShadingContract_Situations` 458 passed, 14 failed (the 14 are the same abort per scene). The Release run of the three (`s060-p9-nestedrel`) passes 3 of 3 with the same counts and exit 0.

**T137.** `ctest -N` lists no `DeterminismSweep_*` entry for the envshadow scenes, for `jit-texture-probe` or for the closure gate scene, so no sweep entry covers a scene that changed; none is added (maintainer, 2026-12-05) and none is run.

**Pins red, as predicted, for `jit_pl_envshadow_probe` alone (T135 waits for approval).** `Shaders_BytesUnchanged` (`shaders.sha256` line differs), `ShaderCompilerImmutability` (`jit_pl_envshadow_probe` output differs from its `.rslo` reference) and `Compiler_Bytes137` (the same `.rslo` reference and the two sha256 lines) fail; `Sloinfo_Output137` and `ShaderMetadata_Shipped` pass (the parameter list did not change). Nothing is written to a reference.

**T135 approved (maintainer, 2026-12-05, through the coordinator): the three macOS references of `jit_pl_envshadow_probe` only (`tests/shaders/references/jit_pl_envshadow_probe.rslo` and its `.rslo` and `.slo` lines in `src/libshader/tests/reference/macos/shaders.sha256`), cause decision 7 and FR-030.**

**T136: re-capture (macOS), `jit_pl_envshadow_probe` only.** `~/.claude/bin/cpujob s060-recapture cmake -DMODE=capture -DRECAPTURE=ON ... -P src/libshader/tests/check_shaders_bytes.cmake` (the arguments of the `si_capture_shaders` target) wrote `reference/macos/shaders.sha256` and `oshader_help.txt`; `tests/shaders/references/jit_pl_envshadow_probe.rslo` is the object the `ShaderCompilerImmutability` scratch run compiled (`cmp` equal to the probe directory's). `git diff` of the references: `shaders.sha256` 2 lines (`jit_pl_envshadow_probe.slo` 15e148bd... to cb1b2fd2..., `.rslo` 80860827... to af44e890...), `jit_pl_envshadow_probe.rslo` one hunk (the `shadow` instruction becomes `vufloat sh 0`, `illuminance`, the `shadow` into `temporary_1`, `addff`, `endilluminance`), `oshader_help.txt` and every other file unchanged. The Linux lines are T167.

**Option removed (T138).** `OPENRENDER_060_RED_TESTS` is deleted from `tests/CMakeLists.txt`; `SHADOW_GUARDED_FAMILIES` and its six guard blocks from `tests/shadow/CMakeLists.txt`; the stale "behind the option" comments of `src/libshader/tests/CMakeLists.txt` and of the generator (so `shadow276-probes.cmake` and `shadow060-probes.cmake` changed by their one header comment line). No `if()` block of any CMakeLists mentions it any more (`grep` over `tests` and `src`); reconfigured, rebuilt and the whole gate re-run without it.

**Phase 9 gate (T138), no red option, working tree** (`s060-p9g-*`; swap gate inline, 1.2 GB free or more): the five pins **5 of 5** (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`; only `jit_pl_envshadow_probe` moved and it is re-captured); G1 `-L architecture` **47 of 47**; G3 `-L 'probe_depth|shadow236|smallscale'` **52 of 52**; G4 `oracle.py --record after-p9 --jobs 2` (1040 scenes, the same 14 exit-255 scenes, `oracle/after-p9-macos.json`) and `--diff after-p8 after-p9`: **0 scenes moved**; `-L 'shadow276|shadow060'` **565 of 565**; `-R DeterminismSweep_shadow060` **80 of 80** (sweep entries unchanged at 995); `-L shading_parity` **1336 of 1336**; `-L closuremode` **59 of 59**; `-L closures` **125 of 125**; `-L cellshading` 129 of 129; `-L state` 28 of 28; `-L libshader` 42 of 42; `-L rslcompile` 38 of 38; `-L 'shading_system|shaderformat'` 11 of 11; `-L 'texture_tile|texture_only|image_input|imageio'` 34 of 34; `-L '^determinism$'` 169 of 169. No JitPL failure in any run (#297 did not recur). R17: `git diff --cached -- src tests | grep -c traceRayImpl` is 0, and `shadowRay.cpp` is unchanged against the staged tree (0 lines). T139: this section is the US7 report.

## Phase 10 (US8): the documents say what shadow() does (T140 to T155)

Worktree HEAD 69b5c91b (Phase 9 committed). Documents only: no source, test or reference file changes in this phase, so G1 to G4 equal Phase 9's last gate (`-L architecture` 47 of 47, oracle `after-p9` 0 moved).

**Pages written or changed (T140 to T144).** `docs/site/content/manual/reference/sl-functions.md` (new sections `shadow()`: the four prototypes, the map form, the traced form, the end-of-ray table, the parameter table with which are ignored and why, the deprecations, the named modes `"raytrace"`, `"shadow"` (deprecated) and `"reflection"` (environment's own); `solar`: the length of `L` and the cone, marked as openRender's own definition where RISpec 3.2 is silent; no page documented `solar` before, only the tutorial named it),
`reference/attributes.md` (`Attribute "trace" "bias"` applies to a traced `shadow()`, the call's `"bias"` to maps only; the visibility sentence), `reference/raytraced-shadows-and-reflections.md` and `reference/raytracing-in-sl.md` (both were one-line placeholders: now the traced form from every shader type, the end-of-ray table incl. distant and bound area lights and the marked extension of `illuminance` in a volume shader, the result, the maximum-depth rule, what blocks), `tutorials/raytraced-shadows.md` (the end point, the result, the `"bias"` rule, the deprecations), `tutorials/soft-raytraced-shadows.md` (was a placeholder: `"samples"`, `"samplecone"`, `"samplebase"`, bound area lights), `references/renderman-rispec.md` (Volume Shading row) and `reference/solid-csg-operations.md` (Interior & Exterior segments). `docs/hugo-viewport` is not touched.
`.slo` format: the documents that name the format are CLAUDE.md gotcha 33 and the headers (2.2.0 since Phase 7, in `sloFormat.h`'s history); no site page names it.

**Page images (T146).** `tools/page_images.sh after` on the final build (`s060-page-after`): the four hashes equal `page-images-before.sha256` exactly (`diff` empty): `raytraced-shadow-opaque`, `raytraced-shadow-opacity`, `soft-shadow-1-sample`, `soft-shadow-64-samples` are unchanged (they pass `Ps`). Nothing for the docs session to re-render; `docs-handoff.md` carries the wording for the two lines of its `interior-and-exterior-shaders.md` (30 and 40) and the table of hashes.

**Documentation checks (T147).** `-R '_DocPaths'` (`s060-p10-docpaths`): `AreaLight_DocPaths`, `Compiler_DocPaths`, `Closure_DocPaths`, `Cell_DocPaths`, `PluginAbi_DocPaths` **5 of 5**. The docs site's own gate (`docs-tools/gate.sh`, `doctests.sh`) cannot run for this tree as written: both are bound to the `docs-hugo-viewport` worktree (its viewport theme, its link validator, its pages), not to this branch's site, and `docs-tools` was not edited. What was run instead, read-only: `docs-tools/bin/hugo` (0.152.2) built this tree's `docs/site` (77 pages, no WARN or ERROR); `docs-tools/anchors.py` over that build reports 1 broken anchor, `tools/orender-wire/index.html #headless---json-mode`, a page this spec does not touch; a link and anchor check of the eight pages edited (every internal `href` and `#fragment`, `#shadow` and `#interior--exterior-shading` included): 0 broken. The grep audit over `docs/site/content`, `CLAUDE.md`, `DEVNOTES.md` and `specs/059-light-globals-in-blocks/` for "defined only in a light", "only inside a light", "straight at the light", `shadow("shadow"` presented as current, and a surface that only "spawns" a traced `shadow()`: before the edit one hit (CLAUDE.md gotcha 48's text and its title, "a traced `shadow()` needs a light"), now none stale (gotcha 48 states the receiver side); the new `sl-functions.md` names `shadow("shadow", ...)` only as deprecated. "Straight at the light" does not occur on this branch's pages (T143 named it; the docs branch's text was not read for that). Spec 059's documents say only "a traced `shadow()` with no light answers 0" (`spec.md` line 55), still true, so none of them changed.

**T148 and the CLAUDE.md authorization.** The maintainer pre-authorized the CLAUDE.md edit for this worktree only (never the main checkout), through the coordinator, before the phase began; T149's pause is covered by it and no further approval was awaited. `claude-md-draft.md` holds the 13 hunks exactly as applied; the DEVNOTES row and spec 059's "no change" are in it too. No new gotcha (the default; spec 034 adds gotcha 52 on its own branch, so a 060 gotcha would be 53). `kRendererServicesVersion` stays 2.8.0 (gotcha 28's lead sentence said 2.7.0 and now says 2.8.0, which the same gotcha's text already recorded); the `.slo` format is 2.2.0 (gotcha 33).
CLAUDE.md hunks (worktree only): (1) Testing: `-L shadow060` line (421 tests; `-L shadow276` 144); (2) Testing: the sweep is 995 entries; (3) gotcha 25: the traced names per builtin, one family per kind, `MakeShadow` reading tiled TIFFs and TIFF by content, `readSourceImage`; (4) gotcha 28: version 2.8.0 in the lead; (5) gotcha 28: spec 060 steps nothing; (6) gotcha 33: the `.slo` format 2.2.0 and its constants; (7) gotcha 36: a surface's traced `shadow()` side and end; (8) gotcha 48: the `shadowLightState()` text replaced by `shadowSide`/`shadowEndpoints` and the three sides; (9) gotcha 48: the "Spec 060, what it adds" bullets (origin and end, `solar` length, parameters, the compiler warning, the pinned shader); (10) gotcha 48: the pins sentence; (11) gotcha 50: the static decision reads `timeGlobals`; (12) Active Technologies: the 060 bullets; (13) Recent Changes: the 060 entry.

**T152 announcement for the other sessions (specs 058 and 034 rebase their own documents; nothing is edited in their worktrees).** CLAUDE.md in the 060 worktree changes: gotchas 25, 28 (lead version 2.8.0, one sentence), 33 (`.slo` 2.2.0), 36, 48 (rewritten traced `shadow()` text and a "Spec 060" bullet block) and 50 (static decision reads `timeGlobals`); two Testing lines (`-L shadow060`, the sweep is **995** entries, 915 + 80); one Active Technologies bullet pair and one Recent Changes entry for 060. No new gotcha: a later spec that adds one after 034's 52 takes 53.

**T153.** `NEWS.md`: one dated entry (2026-12-05) under "Unreleased", naming #276, #286, #274, #271 (shadow half only, the other half stated as not done), #256, #265, #104 and #148 with no closing or fixing verb.

**Closing-keyword audit of the lines added in this phase** (`git diff --cached -U0` of `NEWS.md`, `DEVNOTES.md`, `CLAUDE.md`, `docs/`, `docs-handoff.md`, `claude-md-draft.md`, then `grep -nEi '(fix|fixes|fixed|clos|resolv)[a-z]*[ :]+#[0-9]+'`): empty. (The whole-file grep also matches older lines of `DEVNOTES.md` and `CLAUDE.md`, which this phase did not add.) The full T169 audit over the spec's whole diff is Phase 11.

## Phase 11 (validation and closing): macOS (T156 to T162)

Worktree HEAD e0e8e14c (Phase 10 committed). Release `build`; every job through `cpujob s060-final-*`; swap gate 512 MB inline.

**A defect of my own in Phase 9's scenes, found by the first everyday chunk, fixed (no reference moved).** `examples/rib/tests/jit-texture-probe.rib.in`'s header comment (Phase 9, T131) named the two placeholders `@EXTRA_SCENE@` and `@CASE_ATTRIBUTES@` in its prose, so `configure_file` substituted the occluder text, several lines of RIB, into the comment of every envshadow scene: eight lines of RIB stood before `WorldBegin` and the tail of the comment was a RIB parse error ("RIB Parse error" at line 17 of every `jittex-envshadow-*.rib`). The scenes rendered anyway (the junk statements are refused outside the world block, the real placeholders below are substituted correctly), the 90 tests of T132 passed, and nobody read the parse message. The comment no longer names the placeholders (`jit-texture-probe.rib.in` lines 8 to 10); the generated scenes have no parse error; no reference, threshold or test changed. T132 and T133 were re-run on the corrected scenes: `-R 'ShadingParity_JitPL|ClosureMode_Gate_'` **90 of 90**; mutation 2 (`shadowSide()` forced to `None`) fails exactly the six tests it failed before (`ShadingParity_JitPLEngaged_envshadow_raytrace_{maxdist,tracebias}_{rslo,slo}`, `ClosureMode_Gate_{interp,jit}`) and, reversed with the Edit tool, `git diff -- src/libshader/shading/shadowRay.cpp` is empty and the selection plus `Shadow060_*` and `Shadow276_*` pass again.

**T156.** `cmake --build build --config Release -j4` (`s060-final-build`): exit 0, no warning (`-Werror`).

**T157, everyday run** (`-LE 'determinism-sweep|gi_determinism_long'`, 3061 tests, seven `-I` chunks of 500 at `-j4`): every test passes but three, each confirmed:
- `Sampling_ThreadSweep_quadlight` and `Sampling_NoGlobalRandomness` (chunk 501 to 1000): **Timeout**, in a run that shared the machine with the Linux baseline's export (ssh, checksums); run alone three times (`s060-final-alone-1..3`, `-j1`): **pass, 3 of 3**. Load timeouts, not a defect (neither occurred in the starting tree's T011 run, which had the machine to itself).
- `ShadingParity_JitPLEngaged_envshadow_samples_slo` (chunk 1001 to 1500): `orender failed with exit code 10` (SIGBUS) on `jittex-envshadow-base-slo.rib`, the #297 signature (exit code 10 on `jittex-envshadow-*-slo`, a `.slo` scene, the one-channel texture over-read); run alone three times: **pass, 3 of 3**, and `-R 'ShadingParity_JitPL|ClosureMode_Gate_'` 90 of 90 again.
- The starting tree's reference (T011: 2450 passes, none failed) differs by these three only, all transient.

**T158, sweep** (`-L '^determinism-sweep$'`, **995** entries = 915 + 80 of spec 060; `-I` 1,320, 321,640, 641,960, 961,1000 at `-j2`): **all pass**. `-L volume` 234 of 234.

**T159, final guards:** `-L architecture` 47 of 47 (the allowlist and `ribvector-core-residual.txt` untouched: `git diff 13f58c75 -- tests/architecture` is 0 lines); G2 5 of 5; G3 `-L 'probe_depth|shadow236|smallscale'` 52 of 52; `-L 'shadow276|shadow060'` 565 of 565; `-L light_globals` 68 of 68; `-L arealight` 272 of 272; `-L cellshading` 129 of 129; `-L closuremode` 59 of 59; `-L libshader` 42 of 42; `-L rslcompile` 38 of 38; `-L shading_parity` 1336 of 1336; `-L state` 28 of 28; `-L texture_tile` 16 of 16; `-R 'ShadingContract_'` 93 of 93.

**T160, final oracle (M3).** `oracle.py --record final --jobs 2` (`s060-final-oracle`; 1040 scenes, the same 14 exit-255 scenes, `oracle/final-macos.json`) and `--diff before final`: **4 differences**, no unlisted one: `examples/rib/tests/solar0.rib` and `solar0-slo.rib` (`solar0.tif`, #274's `solar()` direction, the Phase 4 re-capture approved one scene at a time, cause decision 3; the approved reference `examples/rib/tests/references/solar0.tif` is its image) and two scenes only in `final` (`tests/shading_contract/scenes/sit_nested_shadow.rib`, `sit_nested_transmission.rib`, the T025 nested scenes of Phase 2, added by this spec). No scene moved for decision 1, 2, 6, #104, #256 or #265: none of the 1038 starting scenes uses them in a way that changes a byte (every per-phase `--diff after-pN after-pN+1` was 0 moved).

**T161, M8: #279's shadow-ray share** (`orender -x 3`, 64 x 64, one thread, raytrace hider, `Option "shadingrate" "camerahits"` `cells` against `hits`, scenes `surface_pt_tow_raytrace_rslo` (a surface calling a traced `shadow()` in `illuminance`, float and colour form) and `distant_small_tow_raytrace_rslo` (a light calling it in its `solar` block); `build/m8/`, `s060-m8`):

| Scene | `cells`: transmission rays (total traced) | `hits`: transmission rays (total traced) | share |
|---|---|---|---|
| a surface's traced `shadow()` | 22240 (26336) | 8192 (12288) | 2.7 times as many |
| a light's traced `shadow()` | 17424 (21520) | 7536 (11632) | 2.3 times as many |

`hits` is two rays for each of the 4096 pixels (the two calls) plus the light's; `cells` shades every vertex of the surface's grids (88 grids shaded, 1 layout, 0 fallback hits), including vertices no camera ray sees and back-facing ones: the cause of #279. Measured, not fixed. The workarounds are `camerahits` `hits` and `Attribute "visibility" "int transmission" [0]` on non-casters.

**T162, the audit (SC-006, FR-033, SC-009).** `git diff 13f58c75 HEAD` over `tests`, `src/libshader/tests` and `examples` (the baseline hash of T001; it also holds the changes of the master merge at Phase 5, which are master's) read for: a widened threshold, a `DISABLED` property, a removed or relabelled test, a reference other than the approved ones.
- No file is deleted or renamed; no `DISABLED` and no threshold was added by a line of the diff (`grep` of the added lines: none).
- Every removed line (`-`) outside generated files is accounted for by an approval: `tests/closures/test_mode_gate.cpp` and `mode_support.h` (`r_shadow` moves from the not-gated list to the gated, Phase 3, T049 to T051), `tests/shading_parity/test_illumination_hook.cpp` (the `solar0` expectation, maintainer-approved 2026-12-05), `test_jit_paramlist_diagnostics.cpp` (`"maxerror"`, approved 2026-12-05), `tests/visual/CMakeLists.txt` and `examples/rib/tests/jit-texture-probe.rib.in` (`jit_pl_envshadow_probe`, Phase 9, approved), and the pins below.
- References that moved, all approved one by one: `tests/shading_contract/replay/macos.txt` (the trace replay, T087), `tests/shaders/references/jit_pl_envshadow_probe.rslo` and its two lines in `src/libshader/tests/reference/macos/shaders.sha256` (T135), `tests/shaderformat/reference/{macos,linux}/precedence.txt` (two lines each: `.slo format 2.1.0` to `2.2.0`, 2026-12-05), `examples/rib/tests/references/solar0.tif` (T065). Nothing else: no other image, `.sha256` line, `.rslo` reference or `sloinfo` record changed.
- `tests/architecture/allowlist.txt` and the whole of `tests/architecture`: unchanged (0 lines). `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` needs no entry (no include or link edge was added: `-L architecture` 47 of 47).
- R17 over the whole `src` diff: `git diff 13f58c75 -- src | grep '^+' | grep -c traceRayImpl` is **0**: no added line calls `traceRayImpl`; every ray 060 adds goes through `traceTransmission`'s bundles.

## Phase 11: Linux (T163 to T167)

Host `ubuntu-2404-desktop.v2-labs.io` (reached as `juvenal@172.16.32.138`, host key alias), Ubuntu 24.04, GCC 13.3, libtiff 4.5.1, cmake 3.28, 2 cores. Only `~/Projects/Development/CLI/openrender-060`, created by `tools/sync_linux.sh`; one remote chain at a time, every job through the remote `~/.claude/bin/cpujob` at `-j2`, `/home` at 5.6 to 6.1 GB free throughout (the 2 GB rule never came close). Configured `-DCMAKE_BUILD_TYPE=Release -DINSTALL_SELFCONTAINED=OFF` as the last Linux validation did.

**T163.** `tools/sync_linux.sh` (a copy of spec 057's: `R` is the 060 tree, the `case` guards refuse `openrender`, `cellar`, `shrimp`, `openrender-029`, `openrender-038` and `openrender-057`, the host through `-o HostKeyAlias=... juvenal@172.16.32.138` and `rsync -e` of the same, `"${H}:path"` pairs, a `/home` check below 2 GB, `--remove`, and a `--baseline [hash]` mode that extracts `git archive` of the baseline). The copy is verified on the host by `sha256sum -c manifest.sha256` (not by the copy's exit status): baseline **6071 files extracted and verified**; final tree **6856 files synced and verified**.

**T164, the Linux baseline of the starting tree** (master 13f58c75 without `.specify/` and `specs/060-shadow-consistency`, as T164 says; chain `060-chain.sh 060-lbase`): configure, build (`s060-lbase-build`, no error) and the everyday run in `-I` chunks of 200 (2450 tests, as macOS) and the sweep in chunks of 160 (915 entries, 915 of 915 pass) at `-j2`. Failing set: **`TextureTile_RenderByteIdentical`** (GitHub #45, known: deterministic, 3 of 3 alone), **`DeterminismSweep_sphere-texture3d-bake3d-reyes`** (the intermittent `bake3d` segmentation fault, GitHub #122, known: passes alone 3 of 3), and **`ImageIO_AmendmentAgree`**, which fails only because the T164 export leaves out `.specify/` and the test reads `.specify/memory/constitution.md` (`FAIL: .specify/memory/constitution.md does not exist`); it passes on the final tree. No other test fails.

**T165, the final tree** over it (6856 files; `--remove` names nothing: this spec removed and renamed no file, `git diff 13f58c75 --name-status -M | grep '^[DR]'` is empty), remote build `s060-linux-build`: exit 0, no error or warning under GCC 13 `-Werror` (no `-Warray-bounds`, `-Wsign-compare` or `-Wnull-dereference` finding).

**T166, final run** (chain `060-chain-final.sh`): everyday 3062 tests, sweep **995 of 995 pass**, `-L shadow276` 144 of 144, `-L volume` 234 of 234, `-L light_globals` 68 of 68, `-L arealight` 272 of 272, `-L cellshading` 129 of 129, `-L architecture` 47 of 47, `-L probe_depth` 8 of 8, `-L shadow236` 34 of 34, `-L shadow060` 420 of 421. Failing set of the first run, by name:
- `TextureTile_RenderByteIdentical` (#45, known, the baseline's).
- `Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShadingContract_TraceReplay_shadow`: the three Linux references T167 waits to re-capture (below); expected.
- **`ImageInput_TiledTiffRead` and `Shadow060_makeshadow_265_refused`: two defects of my own tests, found only on Linux; fixed in the tree (macOS: both and the other `makeshadow` tests pass).**
  - `ImageInput_TiledTiffRead`: libtiff 4.5.1's predictor encodes the buffer given to `TIFFWriteScanline` in place (macOS's libtiff does not), so `writeStrips` changed `data`, the reference the reads are compared with, for every LZW case (140 failed checks, in the strip-equals-data and tiled-equals-strip checks; the tiled read itself was right). `writeStrips` now writes a copy of each row.
  - `Shadow060_makeshadow_265_refused` (`run_makeshadow.cmake`): `while(TRUE)` in a `-P` script without a minimum version: CMP0012 is not set under cmake 3.28 ("An argument named TRUE appears in a conditional statement"). The script now says `cmake_minimum_required(VERSION 3.19)`.
  Neither touches production code. They are re-run on the host after the re-sync of T168 (below).
Intermittent crashes of the #122 and #297 kind did not occur in this run.

**T167, what the Linux run writes** (into a scratch copy on the host, never into the tree; `build/linux-capture/` here):
- `src/libshader/tests/reference/linux/shaders.sha256`: two lines change, the shader's `.slo` (the LLVM 18 bitcode of the new probe) and its `.rslo` (whose bytes equal macOS's `af44e890...`, so the `.rslo` reference is the one file of the macOS re-capture): `def137cb...` to `6894c1ff583f12cdb83fd08a6ef338e096a7cf32ba34c86e9549caa14a811d8e` for `jit_pl_envshadow_probe.slo`, `80860827...` to `af44e890f6e05631398f8dc6bf3fa131c2f8043609609c596984c67b3102747e` for `jit_pl_envshadow_probe.rslo`; no other line differs.
- `tests/shading_contract/replay/linux.txt`: 32 lines change (16 rays of `replay_shadow` shape 2, per backend), the same lines and the same four fields as macOS's T087 (`dir`, `t`, `tmin`, `da`), the values as Linux produced them (`tmin` 0x1.eb851ep-6 to 0x1.47ae14p-7 on every changed line, equal to macOS's).

**T167 approvals (maintainer, 2026-12-05, through the coordinator).** (1) The two Linux references, written exactly as diffed: the `.slo` and `.rslo` lines of `jit_pl_envshadow_probe` in `src/libshader/tests/reference/linux/shaders.sha256` (cause FR-030, decision 7) and the 32 lines of `tests/shading_contract/replay/linux.txt` (cause FR-006 and decision 2). (2) The two Linux-only test fixes: `ImageInput_TiledTiffRead` (a copy of each row for libtiff's in-place predictor) and `Shadow060_makeshadow_265_refused` (`cmake_minimum_required(VERSION 3.19)` in `run_makeshadow.cmake`). (3) The Phase 9 template-comment fix of `examples/rib/tests/jit-texture-probe.rib.in`.

## Phase 12: Convergence (T173 to T175)

Documentation and one test-shader comment; no source, test or reference change. MacOS only (no Linux job).

**T173.** `DEVNOTES.md` row 42 (spec 060): the status now reads "Implemented and validated on macOS and on Linux (Ubuntu 24.04, GCC 13 `-Werror`; the Linux failing set is the baseline's: #45), awaiting the maintainer's merge", as row 41 words its own; the "Open:" list gains #295 (the Debug `numXforms` abort) and #297 (the one-channel texture over-read: fixed on master, pending this branch's sync). No merge hash is named, no closing keyword stands next to an issue number, and no other line of the file changed.

**T174.** `DEVNOTES_DETAILS/PLUGIN_ABI.md` ("In a JIT (`.slo`) shader"): a dated correction (2026-12-06) says a module that carries the named metadata `openrender.shader.timeglobals` records 2.2.0 (`SLO_FORMAT_MINOR_TIMEGLOBALS`, `src/common/sloFormat.h`), whether or not it calls a DSO operand, and a renderer that reads only 2.0 or 2.1 refuses it before it links it; shipped `.slo` keep their bytes. `DEVNOTES_DETAILS/OSHADER_UPDATES.md` (the `op_solar0_begin` bullet): a dated correction says `L` is no longer `Ps`; a no-argument `solar()` sets it through `solarCone.h` (a cone of PI about `(0, 0, 1)`, `L` the world-bound diagonal long, along the direction nearest the receiver's `illuminance` axis). `ctest --test-dir build -R '_DocPaths' -j4`: **5 of 5 pass** (`Compiler_`, `Closure_`, `AreaLight_`, `PluginAbi_`, `Cell_DocPaths`; job `s060-p12-docpaths`).

**T175.** `tests/visual/shaders/shadow_maxdist_light.sl` line 3: "answers 0, shadowLightState())" became "answers 0, libshader::shadowSide)" (`shadowSide` is in `shadowRay.cpp`, namespace `libshader`); the file is 11 lines before and after. `oshader` on the file before and after the edit, `.rslo` and `--jit`, compared with `cmp`: **identical** (`.rslo` sha256 `c340207e...d78b`, `.slo` `56f955ee...7842`); compiled again after the rebuild of the gate: identical.

**Gate.** `cmake --build build --config Release -j4` (`s060-p12-build`): exit 0, no warning or error. `ctest -L architecture -j4` (`s060-p12-arch`): 47 of 47. Swap was 748 MB free before every job.


## Master sync (7a4e2c9c)

Master `7a4e2c9c` (#297 and #282) merged into the branch with `--no-ff --no-commit`, staged, not committed at the time of this record. Conflicts resolved by the coordinator: `NEWS.md` (a date-ordered union) and `tests/unit/texture_tile/CMakeLists.txt` (both `TextureSystem_FamiliesByKind` and `TextureSystem_OneChannelPixel`). `src/ri/texture/texture.cpp` auto-merged: the `sblur`/`tblur` edits of `CShadow` and `CDeepShadow` sit beside #297's `fill` argument and the file builds. Master brought the `fill` argument of the texture lookups, the probe shader `painted_grey.sl` (138 shaders: 59 shipped + 79 test), four re-captured texture-tile references, and the bilinear-intersector change of #282 (`0 <= u, v <= 1`; the 64 `SharedEdge282_*` tests). Master alone had passed macOS everyday 2538 of 2538, the sweep 915 of 915, and Linux 2538 of 2539 (#45).

**`shaders.sha256`: no re-capture.** The auto-merged files carry both the `jit_pl_envshadow_probe` lines of this spec and master's `painted_grey` lines. `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_Bytes137`, `Sloinfo_Output137`, `ShaderMetadata_Shipped`, `Compiler_Detection` and `Compiler_MetadataEqualsReader` 7 of 7 on macOS (`s060-sync-shaders`) and 7 of 7 on Linux (`060-lmsync-shaders`); `-L rslcompile` 38 of 38 on both. No file was re-captured.

**macOS** (`build`, Release, all through `cpujob`; swap at least 512 MB free before every job):
- Build `s060-sync-build`: exit 0, no compiler warning (the only warnings are the existing `ld` duplicate-library notes and the four intentional `shadow("raytrace") outside illuminance` shader warnings of the test shaders).
- Everyday (`-LE 'determinism-sweep|gi_determinism_long'`): **3126 tests** (3061 + the 64 `SharedEdge282_*` + `TextureSystem_OneChannelPixel`), run in chunks of 400 at `-j4`. All pass except one: `GiRemote_LoopbackCommit` timed out at its 60 s limit once, in chunk 1601 to 2000; run alone (`s060-sync-loopback`) it passed (2 of 2 with its fixture). `LibShader_Format_rslo_lower_minor` skips, as before. `-L shading_parity` is inside this run and passes.
- JitPL: the 88 tests whose names carry `JitPL` or `envshadow` all pass; the `JitPL envshadow` flake of the earlier phases did not recur (#297 was its cause).
- Determinism sweep (`-L '^determinism-sweep$'`, `-I` 1,320 / 321,640 / 641,960 / 961,995 at `-j2`): **995 of 995** pass.
- Oracle: `oracle.py --record after-sync --jobs 2` (`s060-sync-oracle`; 1040 scenes, the same 14 scenes exit 255 as in every earlier record; `oracle/after-sync-macos.json`) and `oracle.py --diff final after-sync`: **13 scenes moved**, all master's: `examples/rib/tests/subdiv-hierarchical-override-photon.rib` (master changed the scene and added its reference) and the twelve `examples/rib/tests/volume-csg-fragment-{none-,}{raytrace,reyes,zbuffer}{,-slo}.rib` (#282's bilinear edge rule reaches the CSG fragment scenes). `solar0` and `solar0-slo` do not move against `final` (the approved Phase 4 change). Attribution: the files of those 13 scenes in `after-sync` are identical to the ones of spec 058's `master-base-macos.json` (a record of the 1038 starting scenes taken on master today; I did not confirm its commit hash), and `after-sync` differs from that record in exactly four scenes: `solar0.rib` and `solar0-slo.rib` (this spec's approved #274 change) and the two scenes this spec added (`sit_nested_shadow.rib`, `sit_nested_transmission.rib`, present only in `after-sync`). No scene moved for any other reason. The tests that render these scenes (the `DeterminismSweep_volume-csg-fragment-*` entries, the volume probes, the `subdiv-hierarchical-override-photon` visual test) pass in the runs above, against references that master did not change for the volume scenes.

**Linux** (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-060` only, brought to exactly this worktree's content with `tools/sync_linux.sh`: 6864 files, `sha256sum -c` clean; `-j2` through the remote `cpujob`, chain `060-chain-msync.sh`; `/home` 6.3 GB free at the end):
- Build `s060-linux-msync-build`: rc 0.
- Everyday: **3127 tests**, one test more than macOS (3127 against 3126). The only failure is `TextureTile_RenderByteIdentical` (#45, known). The 88 JitPL/envshadow tests pass. `LibShader_Format_rslo_lower_minor` skips.
- Sweep: **995 of 995** (160, 160, 160, 160, 160, 160, 35). `DeterminismSweep_sphere-texture3d-bake3d-reyes` (#122) did not fail.
- The Linux run started from the tree before this section was appended (this file is the only difference).

Closing-keyword audit of the lines of this section: none.

## Master sync (94ef20f9)

Master `94ef20f9` (#298 and #257) merged into the branch with `--no-ff --no-commit`, staged, not committed at the time of this record; no conflicts. Master brought `CRibOut::RiOptionV` writing seven more option classes (#298: `ribOut.cpp`, `test_ribout_option_classes.cpp`) and `gather()` with a sample count of 0 or less running no pass (#257: `shading.cpp`, `bundles.{h,cpp}`, `giFunctions.h`, the `gatherzero257_probe.sl` probe and `tests/visual/gatherzero-scenes.cmake`). Master alone had passed macOS everyday 2571 of 2571, the sweep 915 of 915, and Linux 2571 of 2572 (#45).

**Review of the auto-merged `shading.cpp`.** The file's difference from the branch head before the merge is exactly master's own difference between `7a4e2c9c` and `94ef20f9` (+25 -5 lines in each, the same hunks): `gatherSample`'s skip of a count of 0 or less (`skipped`, tags up by 2), `gatherEndAdvance`'s `step`, and `gatherHeaderBegin`'s `numPasses`, plus the `jitGatherHeaderBegin` clamp; all in the gather functions. Nothing of 060's shadow code (`shadowLightState()` and its callers, the `shade()` zeroing, the ambient runners) is in those hunks, and no conflict marker is left. The 060 side is therefore unchanged and #257's side is complete.

**macOS** (`build`, Release, all through `cpujob`; swap at least 512 MB free before every job):
- Build `s060-sync2-build`: exit 0, no compiler warning (only the existing `ld` duplicate-library notes and the intentional shader warnings of the test shaders).
- `-L architecture` (`s060-sync2-arch`): 47 of 47.
- Everyday (`-LE 'determinism-sweep|gi_determinism_long'`, `-j4`, chunks of 400 by `-I`): **3159 of 3159** (the chunks add up to 3160 because `GiFixture_ICache`, a fixture, ran in two chunks). No failure, `GiRemote_LoopbackCommit` passed first time. `LibShader_Format_rslo_lower_minor` skips, as before. The 88 tests whose names carry `JitPL` or `envshadow` all pass.
- Determinism sweep (`-L '^determinism-sweep$'`, `-j2`, chunks of 320): **995 of 995**.
- Oracle: `oracle.py --record after-sync2 --jobs 2` (`s060-sync2-oracle`, 1040 scenes, the same 14 scenes exit 255 as in every earlier record; `oracle/after-sync2-macos.json`) and `oracle.py --diff after-sync after-sync2`: **0 scenes moved**. Master's two changes move no scene of the oracle set (#298 is a RIB writer change, the oracle renders RIB files; #257 changes only a gather count of 0 or less, and a scene that gathers with 1 or more samples is byte-identical). Master's own output was not rendered for this sync: nothing moved, so there was nothing to attribute.

**Linux** (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-060` only, brought to exactly this worktree's content with `tools/sync_linux.sh`: 6868 files, `sha256sum -c` clean; `-j2` through the remote `cpujob`, chain `060-chain-msync2.sh`; `/home` 5.1 GB free at the end):
- Build `s060-linux-msync2-build`: rc 0. The seven shader byte checks (`Shaders_BytesUnchanged` and the others of the earlier sync) 7 of 7, `-L rslcompile` 38 of 38; no file was re-captured.
- Everyday: **3160 tests**, one more than macOS, as at the last sync. Two failures: `TextureTile_RenderByteIdentical` (#45, known) and `Visual_sphere-texture3d-bake3d-reyes` in the first chunk (a segmentation fault of `orender`, the `bake3d` crash of #122); run alone (`s060-linux-msync2-bake3d`) it passed (its `LastTest.log` records `Test Passed.`, 1.06 s). The 88 JitPL/envshadow tests pass. `LibShader_Format_rslo_lower_minor` skips.
- Sweep: **995 of 995** (160 x 6 and 35). No #122 failure in the sweep.
- No Linux oracle record exists for this spec, so none was taken.

Closing-keyword audit of the lines of this section: none.

## Master sync (90ea94ed)

Master `90ea94ed` (#299) merged into the branch with `--no-ff --no-commit`, staged, not committed at the time of this record; no conflicts (`CLAUDE.md`, `NEWS.md` and `src/libshader/shading/CMakeLists.txt` auto-merged). Master brought build flags only: `-fno-rtti` on `llvmJit.cpp` and `llvmJitMetadata.cpp` when LLVM reports `LLVM_ENABLE_RTTI` OFF (root `CMakeLists.txt`, `src/libshader/shading/CMakeLists.txt`), the archcheck filter `isStdTypeinfo`, the test `Link_JitRttiMatchesLLVM` (`tests/link`), NEWS and CLAUDE.md gotcha 53; no rendering code. This was a short round agreed with the maintainer: no determinism sweep and no oracle (nothing under `src` that renders changed).

**Gotcha 53 check (a source that handles `llvm::Error` or derives from an LLVM class must be on the `-fno-rtti` list).** Grep over `src/`, not the filesystem: the files that include `llvm/` are `llvmEmitter.cpp`, `llvmJit.cpp`, `llvmJitMetadata.cpp` and the tests `test_call_sites.cpp`, `test_format_versions.cpp`, `test_stale_shaders.cpp`, `test_time_globals_node.cpp`. Of the files this spec added or changed, `llvmEmitter.cpp`, `llvmJitMetadata.cpp` and `test_time_globals_node.cpp` include LLVM headers; none of them mentions `llvm::Error`, `Expected`, `ErrorInfo`, `handleErrors`, `consumeError` or `ExitOnError`, and nothing in `src/` derives from an `llvm::` class (`: public|private llvm::` has no match). `llvmJitMetadata.cpp` is already on the list (master's), and this spec's 26 added lines there (the `openrender.shader.timeglobals` metadata) add no error handling. The envshadow code (`shaderPl.cpp`, `shadowRay.cpp`) includes no LLVM header. Result: no source of this spec needs the flag; nothing to report.

**macOS** (`build`, Release, reconfigured, all through `cpujob`; swap at least 512 MB free before every job; chain `build/060-mac-msync3.sh`):
- Configure `s060-sync3-cfg` and build `s060-sync3-build`: exit 0, no compiler warning (only the existing `ld` duplicate-library notes). The new flag is picked up: `flags.make` of `libRSLRuntime` and `libRSLJitMeta` carry `-fno-rtti` for `llvmJit.cpp` and `llvmJitMetadata.cpp`.
- `-L architecture` (`s060-sync3-arch`): 47 of 47.
- `-L link` (`s060-sync3-link`): 11 of 11, `Link_JitRttiMatchesLLVM` passes.
- Everyday (`-LE 'determinism-sweep|gi_determinism_long'`, `-j4`, chunks of 400 by `-I`): **3160 tests, 3159 pass, 1 skips (`LibShader_Format_rslo_lower_minor`, as before), 0 fail**. This run contains `-L shading_parity`, the 565 `shadow276|shadow060` tests (counted by name `Shadow276|Shadow060`) and the 88 tests whose names carry `JitPL` or `envshadow`: all pass. `GiRemote_LoopbackCommit` passed first time.

**Linux** (Ubuntu 24.04, GCC 13 `-Werror`, `openrender-060` only, brought to exactly this worktree's content with `tools/sync_linux.sh`: 6870 files, `sha256sum -c` clean; `-j2` through the remote `cpujob`, chain `060-chain-msync3.sh`; `/home` 4.8 GB free at the end):
- Configure and build `s060-linux-msync3-build`: rc 0, no warning. LLVM 18 has RTTI, so the flag is empty there. The seven shader byte checks 7 of 7, `-L rslcompile` 38 of 38; no file was re-captured.
- Everyday: **3161 tests** (one more than macOS, as at the last two syncs), 3158 pass, 1 skips (`LibShader_Format_rslo_lower_minor`), **2 fail**: `TextureTile_RenderByteIdentical` (#45, known) and `Architecture_Determinism` ("archcheck reports differ between two runs"), which ran at the same time as `PluginAbi_InstallLayouts` (118 s) in the last chunk; run alone with `-L architecture` (`060-lmsync3-arch`) **47 of 47 pass**, `Architecture_Determinism` included. I did not isolate why the concurrent run differed (a test that writes the tree while archcheck reads it is the likely cause); it did not recur; this is GitHub #226 (open, the same message in the parallel full run). The 88 JitPL/envshadow tests pass; `-L link` is inside this run and passes. No #122 failure.
- No sweep, no oracle, no Linux oracle record (none exists for this spec).

Closing-keyword audit of the lines of this section: none.
