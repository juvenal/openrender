# Validation record: spec 041 (light service)

Baseline: 84270f42

## Phase 1: setup and baselines

### T001 starting state (2026-12-10)

- `git rev-parse HEAD` is `67e003dd` (the tasks.md docs commit on top of `84270f42`); `git diff --stat 84270f42 -- src tests CMake shaders` prints nothing; `git status --short` was clean at the start of the session.
- `diff CLAUDE.md /Volumes/Projects/Development/CLI/openrender/CLAUDE.md` is empty: both copies carry the identical `## Spec-kit agent rules` section; the worktree copy was followed.
- Present: `tests/support/scopedTempDir.h`, `tests/support/check_no_site_dependency.sh`, `worldDefaultSurface.reset()` in `src/ri/render/rendererContext.cpp` (line 232, in the destructor path, master's `fa62c81b`).
- `.specify/extensions.yml`: the git hooks are `optional: true` auto-commit ones; declined (nothing is committed by the agent).
- `oracle/start-index.txt`: `git ls-files -s -- src tests CMake shaders CMakeLists.txt CLAUDE.md DEVNOTES.md NEWS.md DEVNOTES_DETAILS`, 3533 lines; `oracle/base-tree.sha256` = `c5c1f23f6267848c04a596d6767ee99a0d50cfe0a4c69da1613da5a702c66c9d`.

### T005, T006 tools

- `tools/oracle.py`: copy of spec 058's; `diff` shows exactly three changed lines (docstring spec number, `SPEC` path, scratch prefix `041-oracle-`). `oracle/excluded-scenes.txt` copied unchanged.
- `tools/sync_linux.sh`: copy of 058's retargeted to `openrender-041`; the forbidden list adds `openrender-052` and `openrender-058`; snapshot `build/sync-041`; a `df -k /home` guard (refuses below 2097152 KB) before any transfer. Only those lines differ from 058's copy.

### T002, T003 macOS configure and base build (2026-12-10)

- `~/.claude/bin/cpujob 041-configure cmake -B build -S .` exit 0 (vcpkg auto-detected, shared install dir; JIT ON).
- `~/.claude/bin/cpujob 041-base-build cmake --build build --config Release -j4` exit 0 in one attempt (log `build/041-base-build.log`).
- Linux (T012): `tools/sync_linux.sh` synced 8217 files and verified `manifest.sha256`; `/home` had 9029888 KB free before; configure exit 0 and `cmake --build -j2` exit 0 (GCC 13.3.0, `-Werror`), `/home` 7924992 KB free after the builds and the baselines.

### T004 counts (macOS tree, `ctest -N`)

- `-L '^determinism$'`: 169. `-L '^determinism-sweep$'`: 1028. All tests: 4393 on macOS, 4394 on Linux (one Linux-only test).
- 17 shaders under `shaders/` contain `illuminate` or `solar`; `ambientlight.sl` and `defaultlight.sl` present. `grep -n '^54\. ' CLAUDE.md` is empty. `setClosureFrame` at `src/ri/render/renderer.cpp:866`; `CHider::CHider` at `src/ri/hiders/hider.cpp:27`.
- T083's anchors: `saveLighting` macro at `execute.cpp:58` (the `distant` write at `:81`), `runAmbientLights` write at `execute.cpp:417` (task says `:416`), `callAmbient` / `prepareAmbient` writes at `shading.cpp:2475` / `:2697` (task says `:2474` / `:2696`), `jitIlluminateEnd` write at `shading.cpp:2932`, `jitSolarEnd` at `:3081`, photon hook at `photon.cpp:192` (task says `:191-192`). One-line drifts only; names and sites are as the tasks say.

### T007 / T013 byte oracle baselines (case A), recorded 2026-12-11 with the networks shader directory

- `oracle/base-macos.json` and `oracle/base-linux.json` (+ `base-linux.txt`, host, gcc and date). Both record **1144 scenes**: 1130 `exit 0` and 14 `exit 255`; the failing sets are identical on both platforms, and no `network-*` scene fails.
- The 1144 are spec 058's 1038 scenes plus 106 new ones: 104 `examples/rib/tests/network-*.rib` (spec 034) and two `tests/shading_contract/scenes/sit_nested_*` (spec 060). The 14 `exit 255` scenes are the 14 that fail in spec 058's baseline too (`examples/rib/{bowl,bunny,gumbo,killeroo,teapot,vasegallery,woodpot}.rib`, four `csg-malformed-*`/`csg-procedural-missing-archive` scenes, `tests/gi_determinism/scenes/miss-probe{,-slo}.rib`, `tests/shading_contract/scenes/sit_row5_shadow_implicit_primitive.rib`; the cause of each is not investigated here); they stay in the record as failures.
- First record (superseded): the same tool without `build/tests/networks/shaders` on its `SHADERS` list recorded all 104 `network-*` scenes as `exit 255` (the `nw_*` shaders live only there). The coordinator approved the one-line addition (comment: spec 034's scenes bind `nw_*` shaders, 058's copy predates them; spec 052's copy has the same line) on 2026-12-10/11, and both baselines were re-recorded on the same tree (`git diff --stat 84270f42 -- src tests CMake shaders` empty, `base-tree.sha256` equal). The first records are kept outside the tree (`build/base-*-without-networks-dir.json`).
- T005's text in tasks.md now lists that line, and every "1038 scenes" of the spec documents says 1144 (tasks.md T007 and T148, plan.md, quickstart.md, research.md, contracts/classic-adapter.md, contracts/tests.md).

### T008 sweep baseline (1028 entries; `oracle/sweep-list-base.txt` is the `ctest -N` listing)

- Linux: 1028 of 1028 pass (`oracle/sweep-base-linux.txt`; slices `-I 1,350`, `351,700`, `701,1028`, -j2).
- macOS: 1028 of 1028 pass (`oracle/sweep-base-macos.txt`; slices `-I 1,306`, `307,612`, `613,962`, `963,1028`, -j2). Four entries timed out in the `1,306` slice at 1911 to 2107 s each, in one window (the machine had been idle or swapping): `DeterminismSweep_blobby-motion-translate-raytrace`, `DeterminismSweep_blobby-tolerance-tight-raytrace`, `DeterminismSweep_blobby-tolerance-tight-zbuffer`, `DeterminismSweep_camera-motion-huge-reyes`. Re-run alone they pass in 14.5, 7.4, 6.7 and 20.8 s (`-R` of the four, `chain/rerun-sweep4.log`), so they are **environment timeouts, not baseline failures**; the file records the alone results.
- Slicing note: `ctest -I a,b` with a label filter takes positions in the filtered list, not test numbers. The first macOS run used test numbers and covered only positions 613 to 1028; positions 1 to 612 were run afterwards. Every entry has one result.

### T009 everyday baselines (`-LE 'determinism-sweep|gi_determinism_long'`; positions 1,1828 / 1829,2628 / 2629,3431)

- macOS: 3362 tests, 0 failures, 1 skipped (`LibShader_Format_rslo_lower_minor`, Skipped by the test itself on both platforms). `Sampling_BitReverse` and `Sampling_ObjectIds_scene_loads` timed out in the slice run (swap pressure) and pass alone in 0.03 s and the time printed in `chain/rerun.log`: environment timeouts; `oracle/everyday-base-macos.txt` records the alone results.
- Linux: 3363 tests, 1 failure: `TextureTile_RenderByteIdentical` (GitHub #45; re-run alone it fails again: `env-reyes` and `env-raytrace` differ from the reference at byte 5), plus the same skip. `oracle/everyday-base-linux.txt`.
- Default determinism set `-L '^determinism$'`: 169 of 169 pass on macOS and Linux (`det-base-{macos,linux}.txt`).
- No test was fixed or changed.

### T010 architecture baseline

- macOS: 49 of 49 pass (`oracle/arch-base-macos.txt`); Linux: 49 of 49 pass (`oracle/arch-base-linux.txt`). `tests/architecture/allowlist.txt` and `ribvector-core-residual.txt` are the references (blobs in `start-index.txt`).

### Process notes

- Every Mac job ran through `cpujob` behind a 1 GiB swap gate in the scripts; the last long runs were wrapped in `caffeinate -i` outside `cpujob`. Linux chains ran one remote `cpujob` at a time at `-j2`, `/home` kept above 7.8 GB free.
- A `bash -s` script piped to ssh lets the remote commands read the rest of the script from stdin; every remote job is redirected `< /dev/null` after the first chain stopped early (nothing was lost: the steps that did not run were run again).

### Phase 1 state

All tasks T001 to T015 are done on both platforms. The CMake option `OPENRENDER_041_RED_TESTS` does not exist yet (Phase 2 creates it). Nothing under `src/`, `tests/`, `CMake/` or `shaders/` changed (`git diff --stat 84270f42 -- src tests CMake shaders` is empty).
