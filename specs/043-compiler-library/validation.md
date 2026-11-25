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

---

## Phase 1: the rename and the private symbols

Sync base: the maintainer committed the sync merge and Phase 0 as `622f9869`. Phase 1 edits only `src/libshader/compiler/`, `src/oshader/CMakeLists.txt`, `tests/rslcompile/`, `tests/link/` and the CMake and comment lines that name the old target, in the files tasks.md T027, T033, T034 and T035 name (see the report: files outside the compiler, `oshader` and `tests/rslcompile`).

### T026 to T028: red evidence

- `Compiler_SymbolTable`, run (`cmake -P check_symbol_table.cmake`, through `cpujob 043-p1-red-symtab`) against the **starting** `libshader_compiler.1.0.0.dylib` and `.a` (before any Phase 1 edit): FAILED with `libshader_compiler.1.0.0.dylib exports 10438 of 10438 symbols that are not orRslc*`, `the static archive defines 37 strong globals that libRSLRuntime exports (_log_init_done and 36 rslo names)` and `36 strong globals that libRSLInfo exports`. (37 where Phase 0's figure said 38: the weak `std::piecewise_construct` is not a strong global, which is what the check reads from `nm`'s type column.)
- `Link_RenameAliases` (T027): the edited script needs the targets `libRSLCompile`, `libRSLCompile_static`, `libshader_compiler` and `libshader_compiler_static`, which did not exist: red by construction ("no such target"), as for spec 033; after the renames it passes.
- `Link_CompilerStaticCoLink` (T028): **the starting-tree red run was not taken as a run.** The check's own failure capability is shown by its two mutation runs (below) and the starting-tree fact it encodes is Phase 0's: the static archive defined 36 `rslo*` globals that `libRSLRuntime` exports (T012), so a program linking both defined them twice. It could not be rerun on the starting tree after T029 without rebuilding it; recorded as a gap, not hidden.

### T029, T030: the prefix alone (SC-001's proof of FR-026)

`flex_file`/`bison_file` prefix `rslo` to `rslc` (`lex.rslc.cpp`, `rslc_generated.cpp`), `rslo.y`/`rslo.l`: `rsloparse`, `rslolex`, `rsloerror`, `rsloin`, `rslorestart`, `rslotext`, `rslolval` renamed; `test_compiler.cpp`'s comment names updated; the thread_local `rslo` pointer keeps its name. Built **with only that change** (`cpujob 043-p1-build1 cmake --build build --config Release -j4`, exit 0; every other CMake line as in Phase 0), then `cpujob 043-p1-bytes1 ctest -R '^(Shaders_BytesUnchanged|ShaderCompilerImmutability|LibShader_CompilerTableDrift|LibShader_OpcodeCoverage|LibShader_GateHardening|ShadeopAbi_Jit_.*|SloinfoGoldenOutput|Sloinfo_Output137)$'`: **14 of 14 passed**, references untouched. All 137 `.rslo` and 137 `.slo` were regenerated by the renamed `oshader` in that build (every one newer than `build/src/oshader/oshader`) and still match `shaders.sha256`: the rename changed no byte.

### T031 to T036: targets, aliases, in-tree renames

- `src/libshader/compiler/CMakeLists.txt`: `libRSLCompile_core_obj` and `libRSLCompile_slo_obj` (CMake cannot subtract sources from `$<TARGET_OBJECTS:>`, so the split of the contract; hidden C and C++ visibility, `VISIBILITY_INLINES_HIDDEN`), `libRSLCompile` (SHARED, `OUTPUT_NAME RSLCompile`, `-exported_symbols_list exports.txt` and `-dead_strip` on macOS, `--exclude-libs,ALL` on Linux), `libRSLCompile_static` (core objects only, links the shared `openrendercommon` and `openrendershadeop`), `libRSLCompile_internal` (not installed; `OUTPUT_NAME RSLCompile_internal`), the ALIAS targets `libshader_compiler` and `libshader_compiler_static`, the `libshader_compiler.{dylib,so,a}` symlinks (POST_BUILD and `install(CODE)` through `CMake/createCompatAlias.cmake`), install rules as `libRSLInfo`'s. `CMake/openRenderConfig.cmake.in`: the `RSLCompile` component and the package aliases `shader_compiler`, `shader_compiler_static`.
- `oshader` and the ten white-box tests (`src/libshader/tests/CMakeLists.txt`) link `libRSLCompile_internal`; no assertion, threshold or reference changed.
- In-tree renames: `tests/plugins/checks/CMakeLists.txt` (three lines), `install_consumer` (the loop also names `RSLCompile`; `shader_compiler` still checked), `tests/unit/common/CMakeLists.txt`, `tests/architecture/CMakeLists.txt` (`Compiler_IncludeBoundary` reads `libRSLCompile_core_obj` and, when it exists, `libRSLCompile_slo_obj`; the rule is unchanged), and the comments of `src/libshader/CMakeLists.txt`, `src/shadeop/CMakeLists.txt`, `tests/shading_parity/CMakeLists.txt`. The grep of T034 lists only the compatibility-name rows, tests' target names (`test_libshader_compiler*` are executables, not the library), the spec documents and the doc files that Phase 7 owns (`INSTALL_ARTIFACTS.md`, `NEWS.md`, `ChangeLog.md`, `CLAUDE.md`, `DEVNOTES_DETAILS`).
- `Link_InfoRuntimeNotCoLinked`: `OWNER_NAMES RSLRuntime RSLInfo`, `OWNER_BASES libRSLRuntime libRSLInfo`; the header comment says the compiler's parser is `rslc*` and private. The rule is untouched.
- T036: the real `libshader_compiler.1.0.0.dylib`, `.1.dylib`, the three `CMakeFiles/libshader_compiler*.dir` and the stale `lex.rslo.cpp`, `rslo_generated.cpp` of the build tree were removed (literal paths), and on the Linux host `find build -name 'libshader_compiler*' -prune -exec rm -rf {} +`.

### T037 to T039: private symbols and the logging globals

- `libshader_compiler_init.cpp` deleted (`LOGGING_IMPLEMENTATION`); the 26 preprocessor `LOG_DEBUG` traces and the five `#include "logging.h"` lines removed (`pp2.c` 9, `pp3.c` 6, `pp4.c` 7, `pp5.c` 4; the four files stay clang-format clean). `oshader.cpp` already defines `LOGGING_IMPLEMENTATION` itself, so `-d <level>` is unchanged (`-d warn` and `-d bogus` are in the transcript and stay identical: `Oshader_Transcript` green).
- `-d debug` before and after (T038): `tools/debug_before_macos.txt` against `tools/debug_after_macos.txt`, `tools/proposed/debug_level_diff.md`. Without `ORENDER_INSTR_LEVEL` the two files are identical (no trace today either); with `ORENDER_INSTR_LEVEL=debug` 4,501 lines disappear in one hunk (the traces, including the continuation lines of multi-line messages) and nothing else changes. Decided at Checkpoint 0: `-d debug` is not changed; this is the review item.
- Exports (T039): `src/libshader/compiler/exports.txt` (`_orRslc*`) and the stub `orRslcApiVersion()` in `api/session.cpp` (`OR_ABI_VERSION(1, 0, 0)`; Phase 2 replaces it). The shared library is 460 KB now (it was 11 MB): with only the stub exported, `-dead_strip` removes everything the C API does not reach; Phase 2 puts the code behind the API.

### T040: the checks that read the compiler library through `nm` (gotcha 43)

| Check | What it read before | What it reads now | Still reads something? |
|---|---|---|---|
| `Common_StateOwnership` (`libRSLCompile` in its image loop) | the 10,438 exported symbols, to find a definition of a symbol `libRIBCommon` owns | 1 exported symbol, `orRslcApiVersion`; the archive's objects are hidden and cannot define an owned symbol that other images see | yes (1 symbol; the image is read and the owned-symbol rule applies to it) |
| `ShadeopAbi_ParserSingleDefiner` (MODE=none, `dsoParse`) and `ShadeopAbi_ParserNewSymbol` (MODE=only) | the compiler's exports | the same 1 symbol on both platforms (`nm -g`; the Linux version script leaves one global) | yes, but it can no longer fail for this library: nothing but `orRslc*` can be defined there. The property the check protects (no second parser in the compiler) is now enforced by the export list and `Compiler_SymbolTable` |
| `PluginAbi_SingleCheckRoutine` (`libRSLCompile` in OTHERS: it must not define `checkPluginVersion`) | its exports (a definition would show) | the same 1 symbol: no definition is possible any more (the check's rule for OTHERS is a negative one, so it can only pass vacuously for a hidden library) | yes, it reads the one export; the stronger guarantee is that the compiler cannot export anything but `orRslc*` (`Compiler_SymbolTable`) |
| `Link_*` checks (`Link_RenameAliases`, `Link_InfoRuntimeNotCoLinked`) | file names and link lines, not symbols | the same | yes |
| `Compiler_SymbolTable` item 2 and 3 (the archive) | n/a (new) | **654 strong globals** of the archive, read with `nm -gUm` (a macOS archive's objects are `private external`: plain `-gU` shows only 1); none meets `libRSLRuntime`, `libRSLInfo`, `libRIBCommon` or `libRIBShadeop` | yes: non-empty rule, and the first version of this check read 1 symbol until it was changed to include hidden definitions |

No check's rule was changed; `Compiler_SymbolTable` was the one whose input was fixed (the archive's hidden definitions).

### T042 to T044: green, mutation, full run (macOS)

- Build: `cpujob 043-p1-build2 cmake --build build --config Release -j4` exit 0 at the first attempt; one `ld: warning: ignoring duplicate libraries` (as in Phase 0). A second build only renamed the internal archive's file (`liblibRSLCompile_internal.a` to `libRSLCompile_internal.a`).
- Phase 1 set (`-L 'link|libshader|plugin_abi|common|rslcompile|architecture'`): **175 of 175 passed** (1 skipped, `LibShader_Format_rslo_lower_minor`, as in Phase 0). The byte guards, `Compiler_SymbolTable` (1 export, all `orRslc*`; 654 strong archive globals, none shared), `Link_RenameAliases`, `Link_InfoRuntimeNotCoLinked`, `Link_CompilerStaticCoLink` and `Oshader_Transcript` (unchanged reference) all green.
- FULL run (`cpujob 043-p1-all ctest -LE 'determinism-sweep|gi_determinism_long' -j4`, 338 s): **1,751 tests, 1,751 passed** (1 skipped, as in Phase 0; the two new tests make 1,749 + 2); the failing set equals the baseline's (empty on macOS). No image or hash moved. `Architecture_Determinism` (#226) did not recur.
- `nm` figures after (`build/p1-nm-macos.txt`, `tools/nm_figures.sh`): shared library exports **1** symbol (10,438 before), 0 shared with `libRSLRuntime` (9,810 before) and with `libRSLInfo` (6,429 before), 0 `rslo` names (37 before); the static archive defines 656 globals including hidden ones (837 visible before, with the logging globals and the LLVM-facing objects), **0 colliding** with `libRSLRuntime` (38 before). The one remaining `rslo` name is the thread_local context pointer `__ZTW4rslo`, which `libRSLRuntime` does not export.
- Mutation runs (`build/p1-mutation.txt`, all FAIL as required, through `cpujob 043-p1-mutation`):
  - `Compiler_SymbolTable` `-DMUTATE=export-extra` (adds `rslcparse` to the shared exports): `exports 1 of 2 symbols that are not orRslc*, for instance: rslcparse`; `collide` (adds it to the archive and to `libRSLRuntime`'s exports): `the static archive defines 1 strong globals that libRSLRuntime exports`; `empty`: `exports nothing`.
  - `Link_RenameAliases`: a scratch directory with the real `libRSLCompile` files and no compatibility symlinks: `libshader_compiler.dylib: the compatibility file does not exist` and the same for `.a`.
  - `Link_InfoRuntimeNotCoLinked`: a scratch link line naming `libRSLRuntime` and `libRSLInfo` (the existing mutation): `two owners ... the link line names RSLRuntime and RSLInfo`; unmutated: passes with the compiler out of the owner list.
  - `Link_CompilerStaticCoLink`: `define-rslcparse` (a program that defines `rslcparse` itself): `rslcparse is defined 2 times`; `define-rslo` (an `rslo` parser global of its own): `the program defines 1 "rslo" symbols of its own, for instance: _rslolval`. The checker exempts only the thread_local context pointer `rslo` with its TLS wrapper and initializer, which the archive keeps by name and the runtime does not export.
- Two defects found in the checks while writing them, fixed before they were registered: the probe shader of `Link_CompilerStaticCoLink` had a comment (the compiler parses preprocessed text, so the comment was a parse error); `Compiler_SymbolTable` read 1 archive symbol until it learned `nm -m`'s "private external".

### T045: Linux (Ubuntu 24.04, GCC 13, `-Werror`, `-j2`), tree `openrender-043`

The first Linux run found two things, which is what the run is for; both fixed, then the whole set rebuilt and rerun:

1. **Hidden visibility alone left 23 weak libstdc++ template instances exported** (`_ZNSt10_Hashtable...`: libstdc++ marks its templates visible, so `-fvisibility=hidden` does not reach them, and `--exclude-libs` only hides archives). `Compiler_SymbolTable` failed: `exports 23 of 24 symbols that are not orRslc*`. Fix: the version-script fallback of research R4, `src/libshader/compiler/exports.map` (`global: orRslc*; local: *;`), linked together with `--exclude-libs,ALL`. `nm -D --defined-only libRSLCompile.so.1.0.0`: **1 symbol**.
2. **`Link_CompilerStaticCoLink` counted `rslcparse` twice**: GCC's `_Z9rslcparsev.cold` partition is a second symbol of the same function. The checker now skips `.cold`, `.part.N`, `.constprop.N` and `.isra.N` names. Both scripts also gained `cmake_minimum_required(VERSION 3.19)` (CMP0054 warning on CMake 3.28).

After the fixes: the build is clean (0 `warning:` lines, exit 0, one attempt, no exit 124); `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_SymbolTable`, `Oshader_Transcript` and `Link_CompilerStaticCoLink`: **5 of 5**; `-L link`: **9 of 9**; `-L 'libshader|common'`: **49 of 49**; `-L plugin_abi`: **71 of 71**; `-L architecture`: **45 of 45**. Hidden visibility, `--exclude-libs` and `-Werror` on GCC 13 are fine apart from the item above. (The Phase 1 full everyday run on Linux is not in T045; it is the Phase 7 closing validation's.)

macOS after the same fixes: `-L 'link|libshader|plugin_abi|common|rslcompile|architecture|shading_parity'` **548 of 548** passed; `tests/architecture/allowlist.txt` unchanged.

Linux `nm` after-figures (`tools/nm_figures.sh`, before in the Phase 0 section): shared library exports **1** (15,264 before), 0 shared with `libRSLRuntime` (14,472 before) and with `libRSLInfo` (7,259 before); the static archive defines 554 globals (563 before), **0 colliding** with `libRSLRuntime` (37 before); the one `rslo` name left is the thread_local pointer `rslo`, which the runtime does not export. `-d debug` on Linux: `tools/debug_after_linux.txt` equals the macOS shape (no trace without `ORENDER_INSTR_LEVEL`; the traces are gone with it, nothing added).

### T046, T047

This section is T046. `~/.claude/bin/cpujob 043-p1-arch ctest --test-dir build -L architecture` at the checkpoint: see the report (the allowlist is untouched).

### Checkpoint 1: the maintainer's decisions (2026-11-24)

(a) the `-d debug` diff is approved; (b) a first Phase 2 task (T047a) retargets the four checks that pass vacuously (`Common_StateOwnership`, `ShadeopAbi_ParserSingleDefiner`, `ShadeopAbi_ParserNewSymbol`, `PluginAbi_SingleCheckRoutine`) at `libRSLCompile_internal`, with a `FATAL_ERROR` on empty `nm` input and a mutation run each; changing those approved tests for exactly that purpose is approved, and the task's report shows the diff; (c) the T028 red-run gap is accepted; (d) the test CMake files edited outside the compiler are accepted; (e) at least 1 GiB of swap free before every Mac job. Master `71c5e440` (#113: `llvmEmitter.cpp`, the `phong` case only, +5/-8, `op_phong_batch_v2`; one `.slo` line per platform in `shaders.sha256`) is not in this branch yet and arrives at the next sync.

---

## Phase 2

### T047a: the four checks that Phase 1 left passing vacuously, retargeted (approved at Checkpoint 1, kept with both libraries)

Changed: `tests/plugins/checks/CMakeLists.txt` (`libRSLCompile_internal` added next to `libRSLCompile` in the `LIBRARIES` of `ShadeopAbi_ParserSingleDefiner` and `ShadeopAbi_ParserNewSymbol` and in `OTHERS` of `PluginAbi_SingleCheckRoutine`), `check_single_definer.cmake`, `check_single_routine.cmake`, `tests/unit/common/CMakeLists.txt` (one unguarded image line) and `state_ownership.cmake`. Only three kinds of change: the target, `nm -gUm` for an archive on macOS (`nm -g --defined-only` for an archive on Linux in `state_ownership.cmake`), and a `FATAL_ERROR` when `nm` reads no symbol (a symbol line, defined or undefined; an archive's `x.o:` header lines are not symbols). No rule, threshold or expected value changed. Mutation script: `specs/043-compiler-library/tools/mutation_t047a.sh` (scratch archives built with `cc` and `ar`; the checks are untouched); logs `build/p2a-mutation-macos.txt`, and on the host `build/p2a-mutation-linux.txt`.

| Check | Baseline | Mutation (a hidden definition in a scratch archive) | Empty input (an archive with no global symbol) |
|---|---|---|---|
| `ShadeopAbi_ParserSingleDefiner` (`dsoParse`) | pass | FAIL `DEFECT FR-037: dsoParse is still defined in 1 of these libraries` | FATAL `PRECONDITION: nm read no symbol from ...none.a` |
| `ShadeopAbi_ParserNewSymbol` | pass (1 definer, `libRIBShadeop`) | FAIL `defined in 2 of these libraries` | FATAL, same text |
| `PluginAbi_SingleCheckRoutine` | pass | FAIL `checkPluginVersion is also defined in .../cpv.a` | FATAL, same text |
| `Common_StateOwnership` | pass (32 symbols defined once in `libRIBCommon`, 2 images) | FAIL `2 DEFINER(S) RiBezierBasis` | FATAL `nm read no symbol ... an empty input proves nothing` |

Identical on macOS and Linux (hidden definitions are read on macOS through `nm -gUm`, on Linux `nm -g` lists them). Read proof (the real internal archive's hidden definitions are seen): `check_single_definer -DSYMBOL=rslcparse -DLIBRARIES=<libRSLCompile>|<libRSLCompile_internal> -DMODE=only -DONLY_IN=internal` passes on Linux (`libRSLCompile_internal.a (1 symbol(s), e.g. T _Z9rslcparsev)`).

The four tests pass on both platforms; `-L 'common|plugin_abi'` passes 90 of 90 on macOS. Recorded slips: two early macOS runs were not gated (the swap check was piped into `tail`, which dropped its exit status); a compound command that wrote `mut2.sh` into the host's home directory was denied (outside the 043 tree) and not retried; the script now lives in `tools/` and is copied inside `openrender-043/build/`.

### T050, T054: red evidence (Linux, Ubuntu 24.04, GCC 13, tree `openrender-043`, `-DOPENRENDER_043_RED_TESTS=ON`, the unchanged Phase 1 library)

* `test_plugin_quiet_verdict`: compile failure, `'EPluginReport' has not been declared` (`test_plugin_quiet_verdict.cpp:57, 58, 76`).
* `test_thread_diagnostic_sink`: compile failure, `'installThreadDiagnosticSink' was not declared in this scope` (`:39, 47, 49`).
* `test_api.cpp` linked against the Phase 1 `libRSLCompile.so` (which exports `orRslcApiVersion` only): link failure, 76 `undefined reference to orRslc...` (`orRslcSessionCreate`, `orRslcCompile`, ...).
* `test_cxx_wrapper.cpp`: the first attempt failed to COMPILE, not to link: `RSLCompile.hpp` passed `nullptr` where a `std::optional<Output>` was wanted (`compileMemory`, `compileFile`; found by GCC, fixed with `std::nullopt`); re-run after the fix: link failure, 14 `undefined reference to orRslcResult...`.

### T051: `src/common` (prescribed by tasks.md; the coordinator is told in the report that these four files were edited)

`pluginAbi.{h,cpp}`: `enum class EPluginReport { Quiet }` and `checkPluginVersion(family, declaredVersion, EPluginReport)`; `computeVerdict` takes a `report` flag that only suppresses the three diagnostics, so the verdict rules are the one routine (`PluginAbi_SingleCheckRoutine` stays green); no cache entry, no lock. `diagnostics.{h,cpp}`: `installThreadDiagnosticSink(CDiagnosticSink *)` returns the thread's previous sink; a `thread_local` slot is consulted before the process slot in `dispatch`. `tests/unit/common/CMakeLists.txt`: the two tests moved out of the red block (the option stays, default OFF, for the library tests).

### T064, T066: green on Linux (`-j2`, GCC 13 `-Werror`), found and fixed while going green

* One `-Werror` failure at the first build: flex's `yy_fatal_error` is `static` and unused once `YY_FATAL_ERROR` is overridden (`-Wunused-function`, as expected in the plan). Fixed in `rslo.l` with one `[[maybe_unused]]` function-pointer reference in the user-code section. No other warning; the full build has 0 warnings.
* `Compiler_NoExitCorpus` crashed (SIGSEGV in `~CAssignmentExpression`, from `~CScriptContext` after the abort) on `confused-unary-string.sl`: the fatal fires in code generation (`getContainer`, `expression.cpp`), after `getConversion(type, src)` had failed and DELETED `src`, which the assignment still owns, so the unwinding destructor deleted it again. The old program exited and never ran that destructor. Fix: `getContainer`'s uniform-to-varying branch asks `conversionPossible()` first and, when the conversion would fail, prints the same `Unable to cast X to Y` and takes the same `Confused by earlier errors` fatal without the delete (the diagnostics are the ones the old code printed). This is the only site the corpus reaches; the other `getContainer` fatals (`Varying to uniform assignment`, the `constantBug` guards) do not follow a deleting conversion.
* `Compiler_NoExitCorpus`, embedded NUL: the source `surface t() { Ci = 1;\0 Oi = 1; }` COMPILED (the preprocessor and lexer skip a NUL silently), but spec.md (FR-019) lists an embedded NUL among the inputs that end in a failure result. Fixed in the preprocessor's one read routine (`pp3.c`): a block with a NUL byte is a `FATAL: Source contains a NUL byte: <file>` (so an include with a NUL fails too). Phase 3's memory input has to refuse the same (T071).
* `Compiler_DiagnosticCap`: the expectation I wrote assumed two errors per statement (`>= 5000`); the shader `Ci = undefinedsymbol;` gives one error per statement, 2500 in all. The test, which no maintainer has approved yet, now expects exactly 2500 (the cap, the dropped count and the callback count are still compared to it). This is a correction of my own arithmetic, not a loosened bound.
* `Compiler_NoExitCorpus` looked for a stale `noexit-N.rslo` left by an earlier red run; it now removes the file before each compile, and prints `noexit [i] <name>` to stderr (shown only on failure) so that a crash names its input.

### T064: results on Linux

* `-L rslcompile`: 16 of 16 (`Compiler_ApiVersion`, `_ApiStructSize`, `_Capabilities`, `_CapabilitiesStatic`, `_Diagnostics`, `_DiagnosticCap`, `_ShadeopMessagesCaptured`, `_PreprocessErrorsFail`, `_NoExitCorpus` (27 inputs: 22 listed plus 5 generated), `_CxxWrapper`, `_HeaderStrictC17`, `_NoGit`, `_SymbolTable`, `Oshader_Transcript` (reference unchanged), `Link_CompilerStaticCoLink`, `Link_CompilerCoLink`).
* `-L 'link|plugin_abi|common|libshader'`: 132 of 132, including `PluginAbi_QuietVerdict`, `Common_ThreadDiagnosticSink`, `Common_StateOwnership`, `ShadeopAbi_ParserSingleDefiner`, `Shaders_BytesUnchanged`.
* `ShaderCompilerImmutability`, `Shaders_BytesUnchanged`, `Compiler_*`, `Link_*`, `PluginAbi_*`, `Oshader_*`, `LibShader_*`, `ShaderMetadata*`: 69 of 69 (one `LibShader_Format_rslo_lower_minor` reports Skipped by its own condition).
* `-L architecture`: 45 of 45, allowlist unchanged.

### T065: mutation runs (Linux; the checks are untouched, the inputs are mutated)

* `Link_CompilerCoLink` with `/usr/bin/true` for both programs: `FATAL_ERROR` naming all four problems (`does not load libRSLCompile (it calls nothing of it, so the check proves nothing)`, `does not load libRSLRuntime`, `... libRSLInfo`), rc 1. With the real runtime program and `/usr/bin/true` as the info program: the two `info:` problems, rc 1.
* `Compiler_HeaderStrictC17` with `-DMUTATE=cxx-in-c-header` (a `class` appended to the staged `RSLCompile.h`): `RSLCompile.h does not compile alone as strict C17`, rc 1.
* `Compiler_NoGit` with a scratch file holding `execute_process(COMMAND git status)`: `a CMake file of this spec runs git`, rc 1.

### T047a on Linux (the Phase 2 library, `tools/mutation_t047a.sh`)

`ShadeopAbi_ParserNewSymbol`/`SingleDefiner`: baseline rc 0, a hidden second definer in a scratch archive rc 1 (`DEFECT FR-037`), an empty archive rc 1 (`PRECONDITION: nm read no symbol`). `PluginAbi_SingleCheckRoutine`: baseline 0, hidden second `checkPluginVersion` in a scratch archive 1 (`DEFECT SC-008`), empty 1. `Common_StateOwnership`: baseline 0 (32 symbols defined once, 2 images), hidden `RiBezierBasis` in a scratch archive 1, empty 1. Read proof: `rslcparse` is defined in `libRSLCompile_internal.a` and nowhere in `libRSLCompile.so` (hidden by `exports.map`), rc 0 with `ONLY_IN=internal`.

### `Compiler_NoExitCorpus` and the `fatal()` sites

Reached by a fixture (each ends in a failure result and a record, the process lives, the next compile is clean): the statement-level `Confused by earlier errors` after a syntax error (`rslo.y:950/958/967`, `parse-fatal.sl`), the unary operator on a string (`expression.cpp` `getContainer`, `confused-unary-string.sl`), the `Varying to uniform assignment` fatal (`varying-to-uniform-fatal.sl`), the lexer's fatal path through the preprocessed text (the 10 MB, deep-parenthesis and garbage inputs end in diagnostics, none in the lexer's fatal). Kept as unreachable guards (maintainer decision, Checkpoint 2), each with its reason; none has a corpus input, because none can be reached without injecting a fault:
* `expression.cpp` `constantBug` at `:96`, `:156` (the variable-source and expression-source `getContainer` branches that find a type with none of the four classes): a declared variable or a built expression always carries string, float, vector or matrix; the grammar has no declaration that produces another class.
* `expression.cpp:125` (`getContainer(dest, src)` with two uniform variables): its callers (`getConversion(FILE *, ...)`) route here only when the uniform-ness differs (`(dest & UNIFORM) ^ (first & UNIFORM)`), so two uniform operands never arrive.
* `expression.cpp:239` (`fatalbailout`, an expression type of no class after a successful conversion): `conversionPossible()` (added in this phase) now stops a failing conversion earlier, and a successful one returns one of the four classes.
* `expression.cpp:686` (`%s needs to be array`): `CArrayExpression` is built only by `rslo.y:2305` and `CArrayAssignmentExpression` by `rslo.y:1390`, both inside `else if (cVar->type & SLC_ARRAY)`; the other branch reports a non-fatal error.
* `expression.cpp:1066` (`Argument count mismatch`, user function call): probed on Linux, `float f(float a) {...} surface t() { Ci = f(1, 2); }` gives `Function "f" is not found` (non-fatal): the lookup matches the parameter count first.
* `expression.cpp:2717`, `:2756` (the binary-operator `fatalbailout` when neither operand has a class): operands are built by the grammar, so they always carry one.
* `YY_FATAL_ERROR` (`rslcLexFatal`): flex's buffer allocation failure or an internal inconsistency; needs an out-of-memory injection.

**Recorded for Phase 3's `Compiler_RepeatMemoryFailing` (maintainer asked for it here):** a fatal thrown while the parser builds a statement leaves the semantic values on the bison stack unreclaimed (bison does not run destructors for a C++ exception), so an aborted compile leaks the partially built nodes of ONE statement. It is bounded per compile but it is a leak per aborted compile; the repeat-compile memory test will show whether it matters, and the fix (a parser-owned arena or `%destructor`s) belongs to Phase 3 if so.

### Interim items for the maintainer (not final)

* `oshader` is an adapter: it calls `ppRun` for the preprocessor (status becomes the exit code) and maps `CCompileAbort` to `exit(-1)`; it still links `libRSLCompile_internal`. Phase 4 rewrites it over the library.
* The interim pipeline preprocesses to a `tmpfile()` and writes the object to `<out>.rslc-tmp` before the rename (memory input and output, language detection and the metadata accessors answer `UNSUPPORTED` with a record until Phases 3 and 5); the preprocessor still reads `PPINC` and `/usr/include` until Phase 3 removes them.

### macOS results (swap gate 1.0 to 1.27 GiB free before each job, `-j4`, tree `build`)

* Build `cmake --build build --config Release -j4`: exit 0, no compiler error or warning (the 23 warnings are linker notes: duplicate libraries and `libribpreview` objects built for a newer macOS, both there before this spec).
* `-L rslcompile`: 16 of 16. `-L 'link|plugin_abi|common|libshader'`: 132 of 132 (`PluginAbi_QuietVerdict`, `Common_ThreadDiagnosticSink`, `Common_StateOwnership`, `ShadeopAbi_ParserSingleDefiner`, `_ParserNewSymbol`, `Link_CompilerCoLink`, `Shaders_BytesUnchanged` among them; one Skipped by its own condition, `LibShader_Format_rslo_lower_minor`). `ShaderCompilerImmutability`, `Shaders_BytesUnchanged`, `Oshader_Transcript` (reference unchanged) and `Compiler_*`, `Link_*`, `PluginAbi_*`, `LibShader_*`, `ShaderMetadata*`: 68 of 68. `-L architecture`: 45 of 45.
* T047a on macOS (`tools/mutation_t047a.sh`): every baseline rc 0, every mutation rc 1, every empty input rc 1; `rslcparse` seen only in `libRSLCompile_internal.a` (`nm -gUm`).
* The three Phase 2 mutation runs on macOS: `Link_CompilerCoLink` with `/usr/bin/true` (all four problems named, rc 1), `Compiler_HeaderStrictC17` with a C++ construct (rc 1), `Compiler_NoGit` with a git call (rc 1).
* Not taken on macOS: the red evidence of T050/T054 (the maintainer's list omitted it; the Linux evidence stands, the failures are compile and link errors of absent names, not platform behaviour).
* `tests/rslcompile/test_api.cpp` was clang-formatted with the repo's `.clang-format` (new file, 16 warnings before, 0 after); Linux `-L rslcompile` re-run after the format: 16 of 16.
