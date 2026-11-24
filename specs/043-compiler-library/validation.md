# Validation record: spec 043, the shader compiler library

Appended to at every checkpoint. Commands, counts, what is still red and why, the Linux results. macOS is the M2 worktree; Linux is
Ubuntu 24.04, GCC 13, `-Werror`, tree `/home/juvenal/Projects/Development/CLI/openrender-043` (`${SSH}` = `ssh -o HostKeyAlias=ubuntu-2404-desktop.v2-labs.io juvenal@172.16.32.138`).

---

## Phase 0: sync, baselines, captures

### T001, T002: the synced base

| Item | Value |
|---|---|
| Branch HEAD (`git log -1`) | `b9dec4e5` "Merge branch 'fix/198-zbuffer-points-clipping-hang'" |
| Sync 1 | no-commit merge of master `9ceec9f0` (MERGE_HEAD `9ceec9f0635c06e2ec2e0b542d0fa693c592f304`), resolved with no conflict, staged by the coordinator |
| `git merge-base HEAD master` | `b9dec4e5` (the merge is not committed, so the merge base is still the branch point) |
| `git status --short` before Phase 0 | only staged entries (the merge and the spec documents); nothing unstaged |
| Staged vs `b9dec4e5` | 136 files changed (4,657 insertions, 365 deletions), 37 of them example scenes under `examples/rib/tests` |

What the sync changed, `git diff --cached --stat b9dec4e5 -- <paths>`:

| Path | Changed? |
|---|---|
| `src/libshader/compiler/` | yes, two files: `llvmEmitter.cpp` (74 lines: #200 `op_illuminance_begin_v3` and its message, #115 `op_lightsource_param`) and `passes/passUniformLifting.cpp` (+9, #115) |
| `src/libshader/compiler/passes/` | `passUniformLifting.cpp` only |
| `src/oshader/` | no |
| `src/libshader/tests/reference/` | `macos/shaders.sha256` and `linux/shaders.sha256`, 4 lines each (#115's four changed `.slo` hashes: inherited) |
| `shaders/` | no |
| `scriptFunctions.h`, `scriptOpcodes.h` (`src/libshader/shading/`) | **no**, so `builtinTables.cpp` is not regenerated |
| `tests/link/`, `tests/plugins/checks/` | no |

- #16: fixed on master (the `emitJIT` variable of `oshader.cpp` is inside `#ifdef OPENRENDER_HAVE_LLVM`, lines 183-184); #201 merged
  (`tests/shading_system/bench_load.cpp`, two `#ifdef OPENRENDER_HAVE_LLVM` lines). So the JIT-less capture is the **real** output
  of a JIT-less `oshader` (T022), not the `derived` fallback, and Phase 7's no-JIT check can build the whole tree.
- `fprintf(stderr, ...)` sites in `llvmEmitter.cpp`: **14** (13 at `b9dec4e5`, +1 from #200), plus one `llvm::errs()` use.
- Hard gate (#16, #201 on master): met (coordinator's statement, confirmed by the two items above).

### T003: pre-flight

- macOS `/Volumes/Projects`: 10 GiB free (the spec needs about 2.7 GiB: `build/` 0.9, `build-nojit/` 0.5, the opt-in FHS tree 1.2, the DESTDIR install 0.1).
  `vm.swapusage` stood at 8.2 GB used of 9.2 GB (about 1 GB free) at every macOS job: no job failed for memory.
- Linux: `/home` 9.0 GB available, 2 CPUs, 5 GB RAM; the host's `cpujob` was busy with spec 035's jobs (and later 054's).
  `${R}` (`openrender-043`) did not exist before T009; it is not any forbidden tree (`openrender`, `openrender-029`,
  `openrender-038`, `cellar`, `shrimp`); `tools/sync_linux.sh` refuses anything but `*/openrender-043`.

### T004: format baseline

`specs/043-compiler-library/tools/format_baseline.txt` (48 files, measured on the synced tree, `clang-format 23.1.4`, the repo's
`.clang-format`): **46 clean, 2 dirty**. Dirty: `src/libshader/compiler/llvmEmitter.cpp` (dirty at `b9dec4e5` too, so not caused by the
sync) and `src/libshader/include/openrender/ShaderMetadata.h`. A dirty file is never reformatted by a later task.

### T005: first build (macOS)

`cmake -B build -S .` (vcpkg through `VCPKG_ROOT=/Users/juvenal/.vcpkg`, `VCPKG_INSTALLED_DIR=/Users/juvenal/.cache/vcpkg-installed/openrender`),
then `cpujob 043-p0-build cmake --build build --config Release -j4`: exit 0, one pass, under the default timeout (about 25 minutes
including queueing). `build/shaders`: **137 `.rslo` and 137 `.slo`**. 23 `ld: warning: ignoring duplicate libraries` lines, none from a compiler.

### T006: architecture baseline (macOS)

`cpujob 043-p0-arch ctest --test-dir build -L architecture --output-on-failure`: **45 of 45 passed** (31.7 s), log `build/p0-arch.log`.
`CONSUMER` lines for `src/oshader` (log `build/p0-archv.log`, `Architecture_DomainBoundaries -V`):

```
src/oshader/oshader.cpp -> src/libshader/compiler/llvmEmitter.h  [Consumer -> Shading]
src/oshader/oshader.cpp -> src/libshader/compiler/opcodes.h      [Consumer -> Shading]
src/oshader/oshader.cpp -> src/libshader/compiler/rslo.h         [Consumer -> Shading]
```

(3 compiler-internal edges, DB-024, as expected.)

### T007: guard baseline (macOS)

`cpujob 043-p0-guards ctest --test-dir build -R '^(Shaders_BytesUnchanged|ShaderCompilerImmutability|LibShader_CompilerTableDrift|LibShader_OpcodeCoverage|LibShader_GateHardening|LibShader_OshaderCliArgs|ShadeopAbi_Jit_.*|SloinfoGoldenOutput|Sloinfo_Output137|Link_RenameAliases|Link_InfoRuntimeNotCoLinked|PluginAbi_.*)$' --output-on-failure`:
**31 of 31 passed** (46 s), log `build/p0-guards.log`. Nothing red.

(Fill-ins for T008, the Linux jobs, T012 to T014, T020 to T023 follow below as they complete.)

### T012: `nm` figures (macOS), `tools/nm_figures.sh`, log `build/p0-nm-macos.txt`

`cpujob 043-p0-nm bash specs/043-compiler-library/tools/nm_figures.sh build`:

| Figure | Measured | research.md |
|---|---|---|
| global symbols exported by the shared `libshader_compiler.1.0.0.dylib` | 10,438 | 10,438 |
| also exported by `libRSLRuntime` | 9,810 | 9,810 |
| also exported by `libRSLInfo` | 6,429 | 6,429 |
| of those, names containing `rslo` | 37 | "37 `rslo*` parser globals" |
| globals defined by the static `libshader_compiler.a` | 837 | 837 |
| colliding with `libRSLRuntime`'s exports | 38 | 38 |
| of those, names containing `rslo` | **36** | 37 |
| of those, other | `_log_init_done`, `std::piecewise_construct` (the weak one, defined by 14 archive members) | `_log_init_done` plus the weak one |

Difference: the collision count is the same (38) but it is 36 `rslo` + `_log_init_done` + the weak `piecewise_construct`, where research.md counts 37 + `_log_init_done` with the weak one separate. (The one-name diagnosis is in the lines the script prints at the end of the log.)

### T020, T021: the macOS captures and the mutation runs

- `cpujob 043-p0-capture cmake --build build --target or043-capture-transcript or043-capture-pp -j4`: wrote `tests/rslcompile/reference/macos/oshader_transcript.txt` and `pp_diagnostics.txt`.
- The first capture had 42 cases. After the harness was hardened (unset `ORENDER_INSTR_LEVEL` and `ORENDER_INSTR_OUTPUT`, `LC_ALL=C`) and a parse-error case (`parse-error`, exit 3, the T017 requirement) was added, the reference was **replaced once, before anything else depended on it** (it was still this task's own uncommitted capture, so no approved reference changed): 43 cases. The harness change altered no other case (a `diff` of the old and new captures shows only the added case).
- Second capture into a scratch file: **byte-identical** to the reference (43 cases); the pp capture (10 cases) too. Re-run twice more after the final change: identical.
- `Oshader_Transcript`: green (macOS, JIT tree) and green in `build-nojit` (the no-JIT expected text selected).
- Mutation run (`Oshader_Transcript` fails on a broken input, a scratch copy of the reference, the real one untouched): `### warn: exit 0` changed to `exit 1` -> `case 'warn' differs from the reference` (first differing case named); one stderr byte changed (`... compiled out.rslo` to `out.rslp`) -> `case 'out-one' differs`; an empty reference -> `the reference ... is empty` (an unreadable input fails, gotcha 43).

### T022: the no-JIT expected text (real, not `derived`)

`cmake -B build-nojit -S . -DOPENRENDER_ENABLE_JIT=OFF` and `cmake --build build-nojit --target oshader -j4`: built with no warning (the hard gate's #16 is on master). Captured with the new target `or043-capture-transcript-nojit` into `tests/rslcompile/reference/oshader_transcript_nojit.txt` (platform-independent): both `--jit` cases exit 1 with `oshader: --jit requires LLVM support (not compiled in)` on stderr, no file: equal to the text derived from the message literal. `Oshader_Transcript` is green in that tree against it (43 cases).

T012 follow-up, the one-name difference: the shared library exports **37** names that contain `rslo`, `libRSLRuntime` exports 36 of them. The one it does not is `__ZTW4rslo` (macOS) / `rslo` (Linux): the thread-local `rslo` parser pointer (a TLS wrapper on macOS), which the static archive defines too. So the 38 collisions are 36 `rslo` names + `_log_init_done` + the weak `std::piecewise_construct` on macOS, and the research figure's "37 rslo + `_log_init_done`" counted the TLS name as a collision (it is not exported by the runtime).

### T012: `nm` figures (Linux), `cpujob 043-lx-p0-nm bash tools/nm_figures.sh build`, log `build/p0-lx-nm.txt`

| Figure | Linux |
|---|---|
| exported by the shared `libshader_compiler.so.1.0.0` (`nm -D --defined-only`) | 15,264 (no hidden visibility today) |
| also exported by `libRSLRuntime` / `libRSLInfo` | 14,472 / 7,259 |
| names containing `rslo` in the shared export list | 37 |
| defined globals of the static `libshader_compiler.a` | 563 |
| colliding with `libRSLRuntime`'s exports | 37: 36 `rslo` names + `_log_init_done` |
| `std::piecewise_construct` | no archive member defines it on Linux GCC 13 (no `nm` line at all), so 0 |
| the `rslo` name the runtime does not export | `rslo` (the thread-local pointer), as on macOS |

### T013: preprocessor-error count (O-21, SC-013), `tools/count_pp_errors.sh`, logs `build/p0-pperr-macos.txt`, `build/p0-lx-pperr.txt`

The unchanged `oshader` compiled **286 sources** (137 under `shaders/`, 149 under `tests/`, `examples/` and `src/libshader/tests/`; `tests/rslcompile/` is excluded: its corpus and fixtures fail on purpose) in `.rslo` and with `--jit`: **572 runs, on both platforms the same:**

- runs that exit 0 and print an `Error:` line (a preprocessor error for certain): **0**;
- runs with a non-zero exit status: 10, all the five `tests/plugins/shadeop/probe*.sl` sources (each in two formats), which call shade-op DSO operands and so need the plug-in directories that test CMake passes with `-I`. Their 24 `Error:` lines are all compile errors (`Function "probe_add" is not found`, `Can not assign to uniform variable scale`): no `Failed to open include file`, `Invalid directive`, `#error` or other preprocessor line. Checked by hand on macOS with the `-I` directories `tests/plugins/shadeop/CMakeLists.txt` uses (`build/tests/plugins/shadeop/{jit,good,legacy}`): all five compile with exit 0 and no `Error:`.
- **Preprocessor errors in shipped or test shaders: 0.** The phase does not stop.

### T014: SC-008 baseline (research R20), `tools/measure_repeat_memory.sh`

One `oshader` process, one source path repeated N times on the command line, maximum resident set (`/usr/bin/time -l` macOS, `-v` Linux), KB. Sources: `shaders/cel.sl` (a shipped shader that includes headers) and `tests/rslcompile/corpus/missinc.sl` (a source with a preprocessor error that **still compiles on today**: the O-21 failing class; it is not a parse-error source). Logs `build/p0-sc008-macos.txt`, `build/p0-sc008-macos-3runs.txt`, `build/p0-lx-sc008.txt`.

| Platform, source | Max RSS at N=10 | N=100 | N=1000 | Growth 100 to 1000 (each run) |
|---|---|---|---|---|
| macOS, `cel.sl` (6 runs) | 5.9 MB | 7.6 to 7.7 MB | 13.0 to 23.9 MB | 10.1, 16.2, 10.5, 5.3, 7.7 MB (and `somewood.sl`: 16.1 MB): **5.3 to 16.2 MB, noisy** (swap about 90 % used: pages compress and move) |
| macOS, `missinc.sl` (4 runs) | 5.3 MB | 7.0 to 7.1 MB | 22.9 to 23.1 MB | 15.9, 15.9, 15.8, 16.0 MB: **stable, about 15.9 MB** |
| Linux, `cel.sl` (3 runs) | 8.1 MB | 11.4 MB | 43.8 MB | 32.4, 32.4, 32.3 MB: **stable, about 32.3 MB** |
| Linux, `missinc.sl` (3 runs) | 7.6 MB | 8.9 to 9.1 MB | 21.1 MB | 12.0, 12.1, 12.2 MB: **stable, about 12.1 MB** |

**The failing-source (parse error) growth cannot be measured with today's `oshader`**: its loop ends at the first source that fails to compile (`for (...; error == ERR_NONE && ...)`), so a parse-error source compiles once however often it is repeated (`compiled=0`, N=10, 100, 1000 all one compile; macOS 4.7 to 5.0 MB, Linux 7.5 to 7.7 MB). The `missinc.sl` rows above are the nearest repeatable failing class. Asked at the checkpoint.

### T015: the SC-008 number (PAUSE, open)

The proposed bound by plan.md's rule (O-12): growth between compile 100 and 1,000 under **4 MB**, or **twice today's growth if that is larger**. Today's growth is 5 to 16 MB on macOS and about 32 MB on Linux, so the "twice today's" branch applies: about **32 MB on macOS (twice 16.2 MB) and about 65 MB on Linux (twice 32.3 MB)**. The 4 MB default would be a bound today's `oshader` itself fails on both platforms. The maintainer fixes the number; it is written as `RSLC_REPEAT_GROWTH_KB` in `tests/rslcompile/CMakeLists.txt` in Phase 3 and nothing before that uses it.

### T018: the preprocessor-error fixtures (macOS and Linux), `tests/rslcompile/pp_cases.cmake`, `reference/<platform>/pp_diagnostics.txt`

Master's exit status per kind (10 fixtures):

| Fixture | Today | Phase 4 |
|---|---|---|
| `error-directive.sl` (`#error`) | **exit 0**, object written | exit 2 |
| `missing-include.sl` | **exit 0**, object written | exit 2 |
| `invalid-directive.sl` (`#foo bar`) | **exit 0**, object written | exit 2 (not named by SC-007) |
| `unterminated-if.sl` | **exit 0**, object written | exit 2 (not named by SC-007) |
| `invalid-redefinition.sl` | **exit 0**, object written | exit 2 (not named by SC-007) |
| `skipped-group.sl` (`# 5` inside `#if 0`) | **exit 0**, object written, one `Error:` line today | exit 0, no diagnostic (O-24) |
| `warnings-only.sl` | exit 0, object written, two `Warning:` lines | unchanged |
| `missing-include-and-parse-error.sl` | exit 3 | exit 2 |
| `error-and-syntax-error.sl` | exit 3 | exit 2 |
| `error-and-class-shader.sl` | exit 3 (the RSL 2.0 `class` is a parse error today) | exit 2 |

So besides the two kinds SC-007 names (a missing `#include` and a `#error`), **three more kinds exit 0 today and become exit 2**: an invalid directive, an unterminated `#if` and an invalid macro redefinition. Reported at the checkpoint.

Two details for Phase 2: (1) `Unterminated #if` prints `(9) Error: Unterminated #if` **with no file name** on macOS and `unterminated-if.sl(9) Error: Unterminated #if` on Linux (the preprocessor's file stack is already popped when it reports; the macOS and Linux `pp_diagnostics.txt` differ in that one line, and `.slo` hashes differ in the transcript, nothing else). `Compiler_PreprocessErrorsFail` compares with master's text: which of the two does the library reproduce? (2) the `-nw`/`-ne` flags do not silence preprocessor lines (they go through `prmsg`).

### T019: `-d debug` before (`tools/debug_before_macos.txt`, `tools/debug_before_linux.txt`)

Both deterministic across two captures (timestamps, pointer values and the absolute path normalized). 4,511 lines each; the macOS and Linux files agree apart from the build path. **`oshader -d debug` alone prints no trace**: the logging layer prints only when `ORENDER_INSTR_LEVEL` is set (`src/include/logging.h`, `_log_enabled`). The file therefore holds two runs, `oshader -d debug` (no trace) and `ORENDER_INSTR_LEVEL=debug oshader -d debug` (about 4,090 `[DEBUG]` lines from 17 distinct sites in `pp2.c`, `pp3.c`, `pp4.c`, ...). O-9 removes the 26 `LOG_DEBUG` traces, so its visible change exists only with that environment variable set.

### T023: Linux captures

`sync_linux.sh` (5,245 files, `sha256sum -c` clean), explicit `cmake -B build -S .` on the host, `cpujob 043-lx-p0-capture cmake --build build --target oshader or043-capture-transcript or043-capture-pp -j2`, the two references copied back with `rsync -rc`. `Oshader_Transcript` on Linux: green; two emit runs byte-identical, equal to the reference. Differences between the platforms' transcripts: the two `clean.slo`/`x.slo` hashes (JIT bitcode) and nothing else in the transcript; `pp_diagnostics.txt`: the `Unterminated #if` line above. No `strerror` text differs (no corpus case prints one).

Two defects of the harness found and fixed on the way (both before any reference depended on them): Linux CMake 3.28 has policy CMP0007 unset (`cmake_minimum_required(VERSION 3.19)` added to the runner); and the runner deletes and recreates its scratch directory, which was the test's own working directory (breaks child processes on Linux; the test now uses a `run/` subdirectory).

### T008: full-run baseline (macOS), `cpujob 043-p0-all ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure`

- Run 1 (`build/p0-all.log`, 412 s): **1,749 tests, 1,748 passed, 1 skipped (`LibShader_Format_rslo_lower_minor`), 1 failed: `Architecture_Determinism`** ("archcheck reports differ between two runs"). It started at position 16 of the run, alongside `Architecture_DomainBoundaries` and other tests; run alone, and inside `-L architecture` (45 of 45, twice), it passes. Not on the project's flaky list.
- Run 2 (`build/p0-all2.log`, 305 s), identical command: **1,749 tests, all passed** (1 skipped, the same), exit 0. So the red of run 1 was a one-off (archcheck reads the whole source and build trees; a concurrently running test most likely changed one between its two runs). Recorded, not absorbed: if it recurs in a later phase it is reported.
- `TextureTile_RenderByteIdentical` (#45) **passes on macOS**; the known intermittent set of the project memory did not appear.

### T011: Linux baseline

- Build (T010): `cmake -B build -S . -DCMAKE_BUILD_TYPE=Release -DINSTALL_SELFCONTAINED=OFF` (the layout the project's other Linux runs use), then `cmake --build build --config Release -j2` through the host's `cpujob`: exit 0, one pass, under the default timeout (no exit 124); 137 `.rslo` and 137 `.slo`; no `-Werror` failure (one `-Wunused-result` warning from `tests/arealight/test_photon_smoke.cpp`, a pre-existing test source).
- Architecture: **45 of 45**; the same three `src/oshader` `CONSUMER` lines as macOS (log `build/p0-lx-arch.log`, `p0-lx-archv.log` on the host).
- Guards (the regex of T007), `-j2`: **31 of 31** (`build/p0-lx-guards.log`).
- Everyday full run, `-j2` (`build/p0-lx-all.log`): **1,750 tests, 1,748 passed, 1 skipped (`LibShader_Format_rslo_lower_minor`), 1 failed: `TextureTile_RenderByteIdentical` (GitHub #45, the starting tree's known failure)**. `Oshader_Transcript` passes.
- JIT-less `Shaders_BytesUnchanged` (#177, `oshader --help` lists `--jit`): not run in this phase (the JIT-less tree builds only `oshader`); recorded as the coordinator stated.

### T024: summary

macOS and Linux guard, architecture and full-run baselines are green on the synced tree apart from the starting tree's #45 on Linux. `Oshader_Transcript` (43 cases) and the `pp_diagnostics.txt` reference (10 fixtures) are captured on both platforms from the unchanged `oshader`; the no-JIT text is real. No compiler or library source was changed in this phase; the new files are `tests/rslcompile/**`, `specs/043-compiler-library/tools/**` and this file, plus one `add_subdirectory` line in `tests/CMakeLists.txt` and the tasks.md edits (ticks, and `CPUJOB_TIMEOUT` removed as the maintainer's decision).

### Checkpoint 0: the maintainer's decisions (2026-11-24, applied to spec.md, plan.md, tasks.md, contracts/checks-and-tests.md)

1. **SC-008 / T015 (O-12):** provisional bounds **32 MB on macOS and 65 MB on Linux** (`RSLC_REPEAT_GROWTH_KB`, per platform), each twice today's growth between the 100th and the 1,000th compile (16.2 MB macOS, 32.3 MB Linux). The maintainer confirms or lowers them against the figure `Compiler_RepeatMemory` measures in Phase 3 (T078); they are never raised.
2. **FR-032 kinds:** an invalid directive, an unterminated `#if` and an invalid macro redefinition also go from exit 0 to exit 2, like the missing `#include` and the `#error` (SC-007 in spec.md, plan Phase 4 and the tasks name all five; only the first two are in the transcript corpus, the other three are in the preprocessor-error fixtures).
3. **Failing-path memory:** no throwaway harness. `missinc.sl` stays the CLI proxy; Phase 3's in-process `Compiler_RepeatMemoryFailing` measures the true parse-error path (T069).
4. **`Unterminated #if`:** Phase 2 prints the file name on both platforms (`unterminated-if.sl(9) Error: Unterminated #if`). Master's macOS text without the file name is a **defect of master that 043 fixes** (T059); `Compiler_PreprocessErrorsFail` and `Oshader_PreprocessExit2` expect the named form on both platforms as a hand-written expectation (as for the O-24 skipped-group fixture). The macOS `pp_diagnostics.txt` keeps master's text.
5. **`-d debug`** stays as it is (traces only with `ORENDER_INSTR_LEVEL=debug`, on both platforms). The O-9 review (T038, Checkpoint 1) shows the output with that variable set.
6. **`Architecture_Determinism`** one-off failure in macOS full run 1 is filed as **#226 (P1)**, suspected cause: a test running at the same time writes into the build tree between the two archcheck runs. If it happens again in a later phase it is reported.
