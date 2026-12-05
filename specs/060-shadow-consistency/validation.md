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

## Starting-tree artifacts (T008) and the M9 "before" compile (T009)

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

## Baseline failing sets (T010 to T012), macOS, starting tree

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

## Spec 054's oracle on the starting tree (T013, case A, M3)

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
The coordinator is filing it as a new issue, a sibling of #17 (issue number: TBD). No task for the leak is added to this spec. T026 is closed.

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

## Phase 2 review (T028)

The coordinator reviewed Phase 2 (the red set of T024, #148's result of T026, the shape of the suite) and the maintainer approved it, with the two decisions recorded above (T024 away-case reds; T026 accepted).
