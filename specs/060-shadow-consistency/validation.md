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

(Phase 2 onward.)

## Moved-image and moved-reference lists

(none yet: Phase 1 changes no source, test or reference.)

## New sweep entries and counts

Starting tree: 915 entries. (Later phases.)

## M1 to M10 results

(Later phases.)

## #148 record

(Phase 9.)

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
