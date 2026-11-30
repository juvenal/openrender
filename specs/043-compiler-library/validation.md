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

## Phase 3

### T069, T070: the tests, and their red evidence (Linux, Ubuntu 24.04, GCC 13, tree `openrender-043`, `-j2`, the unchanged Phase 2 library)

Written first: `tests/rslcompile/noexit_grep.cpp` + `noexit_allowlist.txt` (`Compiler_NoExitGrep`, labels `rslcompile;architecture`: a C++ scanner, because CMake's regex has neither `\b` nor `\s`; it blanks comments, string and character literals, matches the five regexes of T069 line by line, matches the allow-list against the ORIGINAL line text, and exits 2 on an empty or unreadable file list), `test_phase3.cpp` (modes `bytes137`, `samename`, `order`, `nopartial`, `noenv`, `concurrency`, `repeat`, `repeatfailing`; one ctest entry each: `Compiler_Bytes137`, `Compiler_SameBytesAnyName`, `Compiler_OrderIndependence`, `Compiler_NoPartialOutput`, `Compiler_NoEnvironment`, `Compiler_Concurrency`, `Compiler_RepeatMemory`, `Compiler_RepeatMemoryFailing`) and `test_oom.cpp` (`Compiler_OutOfMemory`, linked against `libRSLCompile_internal`, with a replaced global `operator new` and the preprocessor's `ppAllocFailHook`), and the memory halves of `Compiler_PreprocessErrorsFail` (`test_api.cpp`, pass 1 of the mode). `Compiler_Bytes137` reads the references, `shaders.sha256` and the oshader objects at test time (nothing embedded).

Red, as recorded before any implementation edit:
* `Compiler_PreprocessErrorsFail`, memory half: `status 2` (UNSUPPORTED) for all 8 fixtures; the path half passes. `Compiler_Bytes137`: `status 2, 0 bytes, expected 481` on every memory route (path-to-path passes: the Phase 2 pipeline). `Compiler_SameBytesAnyName`, `_OrderIndependence`, `_RepeatMemory`, `_RepeatMemoryFailing`, `_NoPartialOutput` (memory half): the same `status 2`.
* `Compiler_NoEnvironment` (path route, so it does not depend on memory): `the environment changed a good compile` (`OPENRENDER_DUMP_IR=1` adds IR trace records) and, with `PPINC` = the shaders include directory, `;`-separated (the preprocessor's separator is `;`, `PATHPUNC`), the missing-header source compiles (status 0) instead of failing with the include error: the hidden input is read. The `/usr/include` half does not show red on this host (`/usr/include/limits.h` was not found by the unchanged library either, so the default directory is in effect only through `init_path`; the test pins that no system header is found).
* `Compiler_Concurrency` with `RSLC_TEST_ROUTE=path` (the route the Phase 2 pipeline supports): `Illegal instruction` after 1.2 s (the preprocessor's globals shared by 4 threads: `ppAbort` found no armed jump). With the memory route it is red by UNSUPPORTED like the others.
* `Compiler_OutOfMemory` with `RSLC_TEST_ROUTE=path`: `OK with other bytes` at n=534 and n=542, then `corrupted size vs. prev_size in fastbins` and an abort: an allocation failure in the interim pipeline corrupts the heap and can produce a wrong object that reports OK. With the memory route: `the baseline compile failed (2)`.
* `Compiler_NoExitGrep`: the expected 14 `fprintf(stderr, ...)` sites of `llvmEmitter.cpp` (lines 461, 834, 854, 874, 1128, 1166, 1204, 1352, 1378, 1415, 1492, 2894, 3658, 3673) and its `llvm::errs()` dump (3662): 15 violations, which T075 removes. **Two more were found and are Phase 2 residue, fixed now (not allow-listed): `preproc/pp7.c` `ppAbort`'s `exit(status)` fallback (now a trap on the unreachable no-jump branch; every entry runs under `ppRun`) and `passes/passManager.cpp`'s default trace to `stderr` (with no sink the trace is dropped).** The allow-list holds the flex and bison skeleton lines of T069, the preprocessor's `putc(..., Output)` writes to the caller's stream, and the legacy helper's `fputs`/`fputc` of `api/diagnostics.cpp`. The first run also scanned the stale `rslo_generated.cpp` and `lex.rslo.cpp` that the Phase 1 rename leaves in an incremental build tree; the generated files are now named explicitly (`--file`), not found by a directory walk.
* `Compiler_NoPartialOutput` path half passes already (the Phase 2 temporary-and-rename); T070's "fails because generateCode opens the output first" describes `oshader`'s old behaviour, not the Phase 2 library's. Recorded, not hidden.

### T071 to T078: the implementation, and what went green

* Memory input (T071): the preprocessor's `struct file` carries a buffer, `ppRunMemory(name, data, size, ...)` makes the main source a buffer under a logical name (default `<memory>`), includes still read the file system, and the NUL guard of Phase 2 runs on the buffer's blocks too. The preprocessed text is an `open_memstream`, read back with `fmemopen` (`api/memoryStreams.{h,cpp}`; a zero-length text gets a one-space stream). `CScriptContext::compileToStream(FILE *in, FILE *out)` is the new entry; `compile(FILE *, char *)` and `generateCode(const char *)` stay as wrappers (`prepareCode`/`writeCode` split, so no file is opened for a compile with errors). Memory output (T072): `generateCode(FILE *)`; the JIT's discarded `.rslo` text is an `open_memstream`; `emitLLVMBitcodeToBuffer` (`raw_svector_ostream`, same bytes) with `emitLLVMBitcode(path)` on top of it for the white-box tests. `irBuilder.cpp`'s two `tmpfile()` calls are the `_WINDOWS` branch of an `#ifndef _WINDOWS ... #else` (the `open_memstream` branch is the one every supported host compiles): confirmed, not edited; its `open_memstream` blocks became exception-safe (they leaked, and ignored a failed `open_memstream`).
* Atomic path output (T073): the object is always built in memory, then `writeFileAtomically` writes `<path>.tmp-<pid>-<n>` and renames it; the temporary is removed on every failure.
* Hidden inputs (T074): `OPENRENDER_DUMP_IR` is `OR_RSLC_FLAG_DUMP_IR` (context flag, emitter parameter); `init_path()` adds nothing (no `PPINC`, no `/usr/include`; the CP/M branch and the `DFLT_PATH`/`ENV_PATH` macros are gone); `grep -rn 'getenv\|tmpfile\|PPINC\|DFLT_PATH' src/libshader/compiler` lists only `irBuilder.cpp`'s Windows lines. The interim `oshader` appends `PPINC`'s `;`-separated entries (or `/usr/include`) after `-I` and `SHADERS_INCLUDE`, as the preprocessor did, and sets the dump flag from the environment; `Oshader_Transcript` is unchanged and green. `ORENDER_INSTR_LEVEL` is read by `include/logging.h` (`orender_log_init`, which `oshader` calls and the library does not). A quoted `#include` in a memory input has no including-file directory: the caller names it (the 137-shader test passes `shaders/` and `shaders/includes` on every route).
* Emitter prints become records (T075): `emitterMessage` (a `thread_local` host set by the entry point; no host means the legacy helper, which keeps `test_paramlist_emitter`, `test_illumination_emitter` and `test_gate_hardening` unchanged). 14 sites plus the `llvm::errs()` dump (now an info record, category internal, only with `OR_RSLC_FLAG_DUMP_IR`). `Compiler_NoExitGrep` is green with the allow-list only. `passUniformLifting.cpp` and the other passes were NOT edited (master's #209 is untouched).
* The lock (T076): `api/compileLock.cpp`; held from the start of preprocessing to the end of IR construction and `.rslo` emission, including the context's creation and destruction; `.slo` emission and the file write run outside it (`Compiler_Concurrency` does not show shared state in the emitter: no mutable static or global in `llvmEmitter.cpp`; the widening was not needed). The re-entry flag is `thread_local` and covers every session: a call from a callback, of the same or another session, and `orRslcDetectLanguage`, returns `OR_STATUS_BAD_ARGUMENT` (never a deadlock).
* API (T077): memory input and output, `orRslcResultObject` for memory output, logical-name default `<memory>`; the C++ wrapper needed no edit. `RSLC_REPEAT_GROWTH_KB` (T078): 32768 on macOS, 66560 on Linux (32 MB and 65 MB of the Checkpoint 0 decision), with the comment citing validation.md; not changed.
* Allocation failures found by `Compiler_OutOfMemory` and fixed: (1) `std::getline` of the IR builder swallowed a `bad_alloc` into `badbit`, ending the read early: the compile reported OK with a SHORTER object (`ss.exceptions(badbit)`); (2) the preprocessor's report hook is C++ called from C frames: it now catches everything and the compile ends as `OUT_OF_MEMORY`; (3) a double free of the source name (the scanner frees it at a `#line`, the scope freed it again on the exception path): now owned by the context's guard; (4) `CScriptContext`'s constructor leaked what it had built when a later allocation threw (members start null, `destroyMembers`); (5) `sbind`'s cell; (6) `ppReset` freed the `-i` entries, which are the caller's `argv` (latent: the unchanged `oshader` never hit it until it always passes `-i`).

### T079, T081: results

Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`): the build has no error and no warning. `-L rslcompile` 26 tests, all green except `Compiler_CxxWrapper` (see below); `-L 'rslcompile|libshader|link|plugin_abi|common|architecture'` 200 tests: the same one red; `-L architecture` 46 of 46 (45 and `Compiler_NoExitGrep`); `-L shading_parity` 373 of 373. One `Architecture_Determinism` failure ("reports differ between two runs") when the architecture and library tests ran in one `ctest -j2`; it passed alone (46 of 46) and in a second combined run. It is the known flake, GitHub #226 (no new issue filed).
* `Compiler_Bytes137`: rslo 139 items (the 137 shaders and the two shadeop probes), 556 of 556 routes equal; slo 137 items, 548 of 548; each equal to the oshader object, to `tests/shaders/references/<name>.rslo` (the 137) and to the platform's `shaders.sha256` line. `Compiler_OrderIndependence`: 411 of 411 equal the fresh-process bytes per format (three orders, a failing compile every seventh). `Compiler_OutOfMemory` (rslo; stride 1): 635 allocations per compile, 635 injected: 600 out-of-memory, 35 error with a record, 0 ok; the `.slo` emission is outside this sweep (LLVM is built without exceptions: an injected failure inside it aborts) and is a recorded limit.
* The same tests under AddressSanitizer (a separate tree `build-asan`, `-fsanitize=address`): the OOM sweep ends with no heap error. It finds the double free (3) above before the fix. LeakSanitizer still reports 16,338 bytes in 101 allocations over the 636 injections: the nodes the parser's stack holds when an exception unwinds out of `rslcparse` (bison runs no destructor), `CFunction`'s constructor members and the preprocessor's macro parameters of the initial `-d`. Bounded per failed compile, not fixed (the parser-stack class is the one recorded at Phase 2).
* Growth (`Compiler_RepeatMemory`, plastic.sl, 1,000 compiles, between compile 100 and 1,000): Linux 4 KB, macOS 224 KB. `Compiler_RepeatMemoryFailing`: parse error 60 KB (Linux) and 32 KB (macOS), `#error` 0 and 32 KB. The maintainer's limits are 66,560 KB and 32,768 KB, with today's `oshader` at 16 MB and 32 MB: the library is two orders of magnitude under, so the limits can be lowered; not changed here.

### Approved test that flips (a proposal, not applied)

`Compiler_CxxWrapper` (Phase 2, approved) asserts that `compileMemory` returns `UNSUPPORTED` with no object, under the comment "memory input and output are Phase 3". It is the one red test of this phase. The proposed replacement is `specs/043-compiler-library/tools/proposed/cxx_wrapper_memory.patch` (two assertion lines; `detect` stays `UNSUPPORTED` until Phase 5). The `.rslc-tmp` assertions of `test_api.cpp` are vacuous now (the temporary has another name); `Compiler_NoPartialOutput` lists the directory instead; left alone.

### T080: mutation runs (Linux, a scratch edit of the library, restored byte-identical afterwards)

* `Compiler_NoPartialOutput`, the output file created before the compile succeeds: red (`scratch/parse-error.sl: the directory changed`, the existing output replaced).
* `Compiler_NoEnvironment`, a scratch read of `PPINC`: a first mutation that passed the whole value as one `-i` was not detected (the preprocessor splits at `;` only in the code that was removed); with the entries split at `;` it is red (`PPINC ... changed an include search`, `PPINC changed a system include`, both formats).
* `Compiler_Concurrency`, the lock removed: red, `Illegal instruction` (the preprocessor's abort jump shared by 4 threads).
* `Compiler_NoExitGrep` on a scratch file with one violation per pattern: `exit(1)`, `fputs(..., stderr)`, `printf(`, `std::cerr`, `llvm::errs()` each reported with file and line (5 violations), the `fprintf(out, ...)` to a caller's stream, the string and the comment not; an empty root exits 2; a stale allow-list entry fails.

### macOS results (Phase 3; swap gate before each job, `-j4` for the build and `-j2` for the tests)

Build: exit 0, no compiler error. `-L rslcompile` 26 tests, the same single red (`Compiler_CxxWrapper`); after the `clang-format` of the edited files (whitespace only) the build and `-L 'rslcompile|libshader|link|plugin_abi|common|architecture'` were run again: 200 tests, the same single red, `Compiler_NoExitGrep` and the 45 earlier architecture tests green; `-L shading_parity` 373 of 373. Counts: `Compiler_Bytes137` rslo 556 of 556 and slo 548 of 548 routes equal; `Compiler_OrderIndependence` 411 of 411 per format; `Compiler_OutOfMemory` 645 allocations per compile, 645 injected: 610 out-of-memory, 35 error with a record, 0 ok (the replaced `operator new` works across the dylib on macOS). Growth between compile 100 and 1,000: `RepeatMemory` 224 KB, `RepeatMemoryFailing` 32 KB (parse error) and 32 KB (`#error`), against 32,768 KB. Not repeated on macOS: the T080 mutation runs (the scratch library edits ran on Linux; the logic is platform-free) and the AddressSanitizer tree (Linux only).
After the format change the Linux build and `-L 'rslcompile|libshader|link|plugin_abi|common'` (155 tests: one red, `Compiler_CxxWrapper`) and `-L architecture` (46 of 46) were run again.


### Checkpoint 3 decisions (the maintainer approved the recommendations)

* `Compiler_CxxWrapper`: the proposed patch is applied exactly (`test_cxx_wrapper.cpp`: `compileMemory` is OK with a non-empty object; `detect` stays UNSUPPORTED until Phase 5). `tools/proposed/cxx_wrapper_memory.patch` stays as the record.
* The vacuous `.rslc-tmp` assertions of `test_api.cpp` (two: after a successful path compile, and after each failing preprocessor fixture) now call `hasTemporaryOf(path)`, which lists the output's directory for `<name>.tmp-` (the atomic write's real temporary name, `<path>.tmp-<pid>-<n>`). Mutation run (Linux, a scratch edit of `orRslcCompile` that leaves `<out>.tmp-1-1` behind, restored byte-identical): both assertions red; the unmutated library green. See the next paragraph for the runs.
* `Architecture_Determinism`'s intermittent failure is GitHub #226 (cited, nothing filed). Only T082 and earlier are ticked; T083 is the maintainer's.

Re-runs after the Checkpoint 3 changes: Linux `-L rslcompile` 26 of 26 and `-L architecture` 46 of 46; macOS `-L 'rslcompile|architecture'` green (see the report). Note for a reader of the Linux log: the first Linux re-run showed `Compiler_Diagnostics` and `Compiler_PreprocessErrorsFail` red only because the work directories still held the `*.tmp-1-1` strays of the mutation run (the corrected checks do see a leftover temporary); after deleting them the run is 26 of 26.


## Phase 4

### T087: the expected-difference table (FR-032), written before the rewrite

The rewritten `oshader` may differ from the Phase 0 captures in exactly these cases; any other difference is a bug.

(a) The two transcript cases (`Oshader_Transcript`, both platforms): `pp-missing-include` (`missinc.sl`) and `pp-hash-error` (`hasherr.sl`). Today: exit 0, the diagnostic line, a `... compiled <name>` line, an output file (`missinc.rslo`, `hasherr.rslo`). After: exit 2, the same diagnostic line, no `... compiled` line, no output file. stdout and stderr are otherwise byte-identical.

(b) Each preprocessor-error fixture kind of `fixtures/pp/` (today's exit and output against the new, text unchanged except where noted; `Oshader_PreprocessExit2` asserts all of it):
* `#error` (`error-directive.sl`): exit 0 and `errordirective.rslo` today; exit 2 and no file.
* an unopenable `#include` (`missing-include.sl`): exit 0 and `missinginclude.rslo`; exit 2 and no file.
* an invalid directive (`invalid-directive.sl`): exit 0 and `invaliddirective.rslo`; exit 2 and no file.
* an unterminated `#if` (`unterminated-if.sl`): exit 0 and `unterminatedif.rslo`; exit 2 and no file; the line carries the file name on both platforms (macOS's old text lacked it: hand-written, T059).
* an invalid macro redefinition (`invalid-redefinition.sl`): exit 0 and `invalidredefinition.rslo`; exit 2 and no file.
* `warnings-only.sl`: stays exit 0, the same two warning lines, the object.
* `skipped-group.sl` (`#if 0 / #error x / #include "nosuch.h" / #foo / # 5 / #endif`): today exit 0 with the object AND an `Error: Invalid directive "# 5"` line (the O-24 defect, fixed in Phase 2); exit 0, the object, no diagnostic.
No other kind of the `pp_diagnostics.txt` captures exits 0 with an `Error:` line.

(c) Cases that exit 3 today and in which the preprocessor also reported an `Error:` line (the preprocessor errors win, FR-032): `missing-include-and-parse-error.sl`, `error-and-syntax-error.sl` and `error-and-class-shader.sl` move from exit 3 to exit 2; their diagnostic lines are unchanged (the parse errors are still printed). No transcript corpus case is in this class (the transcript's two preprocessor-error cases are (a); its exit-3 cases `parse-error`, `err*` and `out-unwritable` have no preprocessor `Error:` line).

### Transcript behaviour kept on purpose (read from the references, not from the code)

`-nw` and `-ne` suppress only the compiler's own errors and warnings (categories syntax and semantic), never a preprocessor line (`err-ne` prints nothing, `pp-*` print their lines); a compiler fatal error is printed even under `-ne` (the old `fatal()` did not test the flag). `out-unwritable` prints `clean.sl(8) Error: Failed to open "nodir/out.rslo"`: the library's write-failure record keeps today's text and line (the last line of the source plus one).

### T084 to T086: the tests, and their red evidence (Linux, the interim `oshader` of Phase 3)

Written first: `check_oshader_public_api.cmake` (`Oshader_PublicApiOnly`, labels `rslcompile;architecture`: the quoted includes of `src/oshader/*` and the target's `LINK_LIBRARIES`; an empty list is an error), `check_oshader_std_option.cmake`, `check_oshader_diagnostics_json.cmake` and `check_oshader_preprocess_exit2.cmake` (hand-written expectations, no captured reference; the pp one reads the fixture lines from `pp_diagnostics.txt`), registered in `tests/rslcompile/CMakeLists.txt`. Red, as recorded before the rewrite:
* `Oshader_PublicApiOnly`: `oshader.cpp includes "opcodes.h"`, `"rslo.h"`, `"llvmEmitter.h"`, `"api/diagnostics.h"`, `"preproc/ppreport.h"`; `oshader links "libRSLCompile_internal"`; `oshader does not link libRSLCompile` (and `openrendercommon` is the one allowed link that is present).
* `Oshader_StdOption`: `Unknown option '-std=auto'` (and `-std=rsl1`), exit 0 for `-std=bogus` (expected 1; it compiled), exit 0 for `-std=rsl2` (expected 3).
* `Oshader_DiagnosticsJson`: `Unknown option '--diagnostics=json'`, 0 JSON lines on stderr (the text lines are printed).
* `Oshader_PreprocessExit2`: all eight failing fixtures exit 0 (expected 2) and write their object and a `... compiled` line; (the three that also carry a parse error exit 3 today and read as such in the table of T087).
`tools/proposed/diagnostics-json.md` records the approved O-22 key names (T089).

### T088 to T090: the rewrite

`src/oshader/oshader.cpp` is a front end over `RSLCompile.h` (a session with one set of defaults, the diagnostics printed by its callback as they are made, `orRslcCompile` per file) and includes only `RSLCompile.h`, `common/global.h`, `common/os.h`, `logging.h` and the standard library; `src/oshader/CMakeLists.txt` links `libRSLCompile` and `openrendercommon` only (the LLVM include lines and the compiler directories are gone). Kept as it was: the argument loop and every message, `-I path`/`-D symbol` (#12), wildcards (`osEnumerate`), the progress lines, `PPINC` (`;`-separated) or `/usr/include` appended last, the `OPENRENDER_DUMP_IR` flag, the shadeop directories (last `-I` first, then `.`), `-o` naming (a `.slo` replaces or appends its extension, found by the last `.` as before), the exit codes (0; 1 for usage errors and a preprocessor fatal; 2 for a compile whose preprocessor reported an error, no file, no `... compiled`; 3; 255 for a compiler fatal). New: `-std=auto|rsl1|rsl2` (`Unknown language level '<v>'`, exit 1) and `--diagnostics=json` (O-22 keys, `tools/proposed/diagnostics-json.md`; `text` is accepted, anything else prints `Unknown diagnostics format '<v>'` and exits 1); the help lines are two (`-std=<level>` and `--diagnostics=json`); `--jit` and its help line are decided by `orRslcCapabilities`, not a compile-time macro.
Decisions the tests forced or the contract left open, for the maintainer's review:
* `-nw`/`-ne` silence only the compiler's own errors and warnings (categories syntax and semantic, and the failure to write the object, which the old compiler reported the same way); the preprocessor's lines, the emitter's and the dumps are never silenced (the references show it: `err-ne` prints nothing, the `pp-*` cases print). A compiler fatal error is printed even under `-ne`, as the old `fatal()` did (the CLI keeps the last silenced error and prints it when the result says the compile was aborted).
* The write-failure record keeps today's text and line (`clean.sl(8) Error: Failed to open "nodir/out.rslo"`: the last line of the source plus one) for a `-o` path, which the library writes; the library's record has category `emit`. The no-`-o` write (the shader's own name) is the CLI's, with the same text and a line counted from the source file.
* Include order: **the contract (`oshader-cli.md`) and T088 say `SHADERS_INCLUDE` comes after the `-I` directories, but today's order is `SHADERS_INCLUDE` first, then `-I`, then `PPINC`/`/usr/include` (it was the first `-i` the preprocessor was given), and SC-007 asks for master's behaviour. I kept today's order.** Say if the contract's wording is the intent.

### T091, T094: results on Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`)

The build has no error and no warning. `-R '^(Oshader_.*|Shaders_BytesUnchanged|ShaderCompilerImmutability|LibShader_OshaderCliArgs|Compiler_.*|Link_.*)$'`: 40 tests, **the two expected reds and nothing else**: `Oshader_Transcript` (the FR-032 cases) and `Shaders_BytesUnchanged` (the `--help` and no-argument texts); `Oshader_PublicApiOnly`, `Oshader_StdOption`, `Oshader_DiagnosticsJson`, `Oshader_PreprocessExit2`, `ShaderCompilerImmutability`, the shader hash lines of `Shaders_BytesUnchanged` (the 137 shaders were recompiled by the new `oshader`), `Compiler_*` and `Link_*` are green. `-L architecture`: 47 of 47 (46 and `Oshader_PublicApiOnly`); the allowlist has no `oshader` line and none is stale.
The differences against the approved references, as the table of T087 predicted (candidates and diffs in `tools/proposed/`, nothing applied):
* `oshader_transcript.linux.txt` against `tests/rslcompile/reference/linux/oshader_transcript.txt` (`oshader_transcript.linux.diff`, 15 lines): only the blocks `pp-missing-include` and `pp-hash-error` differ: exit 0 becomes exit 2, the `... compiled missinc.rslo` / `... compiled hasherr.rslo` line and the `--- files` hash line of the object are gone; every other one of the 43 cases is byte-identical.
* `oshader_help.txt` against `src/libshader/tests/reference/macos/oshader_help.txt` (`oshader_help.diff`, 6 lines): the two new option lines, once in the no-argument case and once in `--help`:
```
>       -std=<level>        Language level: auto (detect, the default), rsl1 or rsl2
>       --diagnostics=json  Print each diagnostic as one JSON object on stderr
```
* `skipped-group` and the fixtures follow the table of T087 (`Oshader_PreprocessExit2` is green).

### T095: mutation runs (Linux; scratch inputs, the checks untouched)

`Oshader_PublicApiOnly` with a scratch copy of `oshader.cpp` that includes `rslo.h`: red (`includes "rslo.h"`); with `libRSLCompile_internal` on the link list: red. `Oshader_StdOption` with a scratch `oshader` that drops `-std=...`: red (`-std=bogus: exit 0`). `Oshader_DiagnosticsJson` with a scratch `oshader` that drops `--diagnostics=json`: red (0 JSON lines). The unmutated checks are green. Not run: `Oshader_Transcript` against the amended reference (the amendment awaits the maintainer: T093, T099).

### T096: archcheck's consumer edges of `src/oshader`

After: one edge, `src/oshader/oshader.cpp -> src/libshader/compiler/public/RSLCompile.h` (class Shading), from `consumer_reach` of `archcheck --format json` (Linux). Before (the Phase 3 `oshader`): the internal includes `rslo.h`, `opcodes.h`, `llvmEmitter.h`, `api/diagnostics.h` and `preproc/ppreport.h` (the red evidence of `Oshader_PublicApiOnly`; DB-024). `tests/architecture/allowlist.txt` unchanged.

### Pending

* The reviewed changes: T092 (`oshader_help.txt`), T093 (macOS transcript) and T099 (Linux transcript): candidates are ready except macOS's, whose capture needs a Mac run. None was applied.
* macOS (the swap gate failed once at 634 MB free, below 1 GiB; not looped): the build, `-R '^(Oshader_.*|...)$'`, `-L rslcompile`, `-L architecture`, the macOS transcript candidate (T093), the Phase 3 sync re-run (the merge 740a921d: `-L 'libshader|link|plugin_abi|common'`, `-L architecture`, `-L 'shading_parity|overload_dispatch'`), the full run of T097.


### Phase 4 review: the maintainer's decisions (applied)

T092 and T099 are applied exactly as proposed: `src/libshader/tests/reference/macos/oshader_help.txt` gains the two option lines (in the no-argument and the `--help` text) and `tests/rslcompile/reference/linux/oshader_transcript.txt` changes only `pp-missing-include` and `pp-hash-error` (exit 2, no `... compiled` line, no object hash line); the diffs are `tools/proposed/oshader_help.diff` and `tools/proposed/oshader_transcript.linux.diff`. Include order: today's (`SHADERS_INCLUDE`, then `-I`, then `PPINC` or `/usr/include`); `contracts/oshader-cli.md` and T088 now say so. `-nw`/`-ne` silence only the compiler's own errors and warnings, a fatal error prints under `-ne`, and an unknown `--diagnostics` value prints `Unknown diagnostics format '<v>'` and exits 1: all three are in the contract.

### macOS results (Phase 4; the swap gate passed right before each job: 1.1 to 1.3 GiB free)

* Build (`-j4`): exit 0, no error. `-R '^(Oshader_.*|Shaders_BytesUnchanged|ShaderCompilerImmutability|LibShader_OshaderCliArgs|Compiler_.*|Link_.*)$'`: 40 tests, one red, `Oshader_Transcript` (the two FR-032 cases against the macOS reference, which is not amended yet: T093 awaits approval); `Shaders_BytesUnchanged` is green against the amended `oshader_help.txt`. `-L 'rslcompile|architecture'`: 75 tests, the same single red (the architecture tests, `Oshader_PublicApiOnly` among them, are green). The Phase 3 sync re-run: `-L 'libshader|link|plugin_abi|common'` 132 of 132, `-L 'shading_parity|overload_dispatch'` 527 of 527.
* T097, the full run (`-LE 'determinism-sweep|gi_determinism_long' -j4`): 1,952 tests, **one failure, `Oshader_Transcript`** (the expected one, until T093); every other test is green or skipped by its own condition, `photonmap_ObjectDefinitionRelease` included (it passes on this tree).
* The macOS transcript candidate (T093): `tools/proposed/oshader_transcript.macos.txt`, diff `oshader_transcript.macos.diff` (15 lines): only `pp-missing-include` and `pp-hash-error` differ, the same change as Linux's (exit 0 becomes 2; the `... compiled` line and the object hash line are gone; the other 41 cases are byte-identical). Not applied.

### T093 applied; T095 to T100 (Phase 4 closing runs)

The macOS transcript reference is amended as approved (`tools/proposed/oshader_transcript.macos.diff`: `pp-missing-include` and `pp-hash-error` only). macOS (swap gate passed before each job, 1.1 to 1.7 GiB free):
* `-R '^(Oshader_.*|Shaders_BytesUnchanged|ShaderCompilerImmutability)$'`: 7 of 7 (`Oshader_Transcript` green against the amended reference).
* T095, the transcript mutation: a scratch `oshader` that turns exit 2 into exit 0 makes `Oshader_Transcript` (compare mode, the amended reference) red, naming `pp-missing-include` ("expected exit 2"). With the Linux runs of the other three mutations (Phase 4, above), all four T095 mutations are recorded.
* T096: `archcheck --format json` on macOS: `src/oshader/oshader.cpp` has ONE consumer edge, `-> src/libshader/compiler/public/RSLCompile.h`; before (T006, Phase 0): three, `llvmEmitter.h`, `opcodes.h` and `rslo.h` (DB-024). Result PASS, 0 violations, 0 stale; `tests/architecture/allowlist.txt` unchanged.
* T097, the full run (`-LE 'determinism-sweep|gi_determinism_long' -j4`): **1,952 tests, all passed** (one skipped by its own condition, `LibShader_Format_rslo_lower_minor`); `photonmap_ObjectDefinitionRelease` passes.
Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`), after the sync: T098 `cmake --build build --config Release -j2` exit 0, no error or warning; T100 `-R '^(Shaders_BytesUnchanged|ShaderCompilerImmutability|Oshader_.*)$'` 7 of 7 (the amended Linux transcript), `-L rslcompile` 30 of 30, `-L architecture` 47 of 47.

## Phase 5

### T103 to T107: the tests, and their red evidence (Linux, the Phase 4 library)

Written first: `fixtures/rsl2/` (a struct on line 4, a class shader on line 3, a public method on line 3, a resizable array local on line 4, a struct in an included header `rsl2_header.h` line 2; the near misses `name[]` as a formal and as a shader instance variable, `class`/`struct`/`public` in comments and a string, user functions `push`/`resize`/`arraylength`, a variable named `shader`), `test_language.cpp` (`Compiler_Detection`, `Compiler_Rsl2Refused`, `Compiler_ForceRsl1`), `test_metadata.cpp` (`Compiler_MetadataEqualsReader`: one program linking `libRSLCompile` and `libRSLInfo`, 137 shaders x each format, every field, typed defaults bit for bit, a failed compile), `check_metadata_mirror.cmake` with `public/metadata-mirror.txt` (`Compiler_MetadataMirror`), `check_oshader_std_rsl2.cmake` (`Oshader_StdOptionRsl2`, see below), and the O-23 record `tools/proposed/O-23-forced-rsl2-text.md` (T107). Red, as recorded before any implementation edit:
* `Compiler_Detection`: `orRslcDetectLanguage` answers UNSUPPORTED for every one of the 137 shaders (`status 2, level 0`).
* `Compiler_Rsl2Refused`: an RSL 2.0 fixture is compiled by the RSL 1 parser and fails with ERROR (`status 1`), not refused (`status 1, object 0`, `result level 1`, 0 language records); a forced RSL 2.0 is refused today by the Phase 2 early return, with no O-23 text.
* `Compiler_MetadataEqualsReader`: `orRslcResultMetadata` answers UNSUPPORTED with status NO_SHADER for every object (`call status 2, metadata status 1`).
* `Compiler_MetadataMirror`: with no `metadata-mirror.txt` it fails (`... does not exist`); the C mirror structures already exist (Phase 2), so with the map written it is green on the unchanged tree. Its mutation run is T111.
* `Compiler_ForceRsl1` is **green on the unchanged library by construction**: today every source goes to the RSL 1 parser, so every fixture gets that parser's own error; the test pins that this stays true when detection arrives (forced RSL 1 runs the RSL 1 front end, no silent mis-compile).
* A deviation from T110, for the maintainer: the RSL 2.0 cases of `-std=` are a new test, `Oshader_StdOptionRsl2`, not an extension of `Oshader_StdOption` (approved in Phase 4), which is left byte for byte as it was.

### T108 to T112: the implementation and its results

* `api/detect.{h,cpp}` (R16): a token pass over the preprocessed text (comments, string literals and preprocessor lines skipped, `#line N "file"` maps the line and file), brace and paren depth tracked, the four constructs matched; `api/metadata.{h,cpp}` builds the reader's view per format; `describeSlo` in `formats.cpp` reads the module's parameter list, version and used-parameters mask; the accessors in `api/result.cpp` are real; `orRslcCompile` and `orRslcDetectLanguage` share one `runPipeline` (a detect-only flag), the Phase 2 early return for `RSL2` is gone, a refusal needs no preprocessor error, a forced RSL 1 runs the RSL 1 parser.
* The parameter facts are read by `writeCode` at the moment it prints `#!parameters:` (`CScriptContext::factsOut`): reading the finished context gave `uniform` for `gmaxdist` and four others of `jit_pl_trace_probe` that the file lists as `varying` (a later pass makes them uniform and restores them). One `static_assert` per `OrRslcVariableType` against `EVariableType` is in `metadata.cpp`.
* `Compiler_MetadataEqualsReader` also compiles two synthetic fixtures (`fixtures/metadata/forms.sl`, `forms-light.sl`: a space, arrays of float, color and string, strings with an escape, a scalar matrix and a 16-float matrix, an output, a varying parameter) in both formats: 276 objects compared (137 x 2 and 2 x 2), typed defaults bit for bit. No field differs from the reader's.
* The approved `Compiler_CxxWrapper` was changed as the maintainer approved: `detect()` now answers `OR_STATUS_OK` and `OR_RSLC_LANGUAGE_RSL1` (its comment said "a refusal as a value until Phase 5"). `Oshader_StdOption` is unchanged; `Oshader_StdOptionRsl2` is its own test.
* A defect found by `Link_CompilerStaticCoLink` on macOS only (it counts `rslc` symbol names twice): two translation units each had a `std::vector` of an anonymous-namespace type of the same name (`SToken`), whose instantiations carry the same mangled name. The two types were renamed (`SDetectToken`, `SDefaultToken`); the test is unchanged.
* macOS (swap gate 1.2 to 1.3 GiB free before every job, `-j4`): build exit 0; `-L 'rslcompile|libshader|architecture'` 111 of 111 (1 Skipped by its own rule); `-R 'Oshader_|Shaders_BytesUnchanged|ShaderCompilerImmutability|Link_|Compiler_'` 45 of 45.
* Linux (GCC 13 `-Werror`, `-j2`): build exit 0; `-L 'rslcompile|libshader|architecture'` 111 of 111; `-R 'Oshader_|Shaders_BytesUnchanged|ShaderCompilerImmutability|Link_|Compiler_|Common_|ShadeopAbi_|PluginAbi_'` 97 of 97. GCC 13 reported a `-Wmaybe-uninitialized` false positive in a `std::string` move in `metadata.cpp`; a GCC-only pragma silences it there.

### T111: mutation runs (macOS, scratch edits reverted and the tree rebuilt)

* `Compiler_Detection` with a detector that flags the word `class` anywhere in the text: fails (`class.sl: line 1, expected 3`; `nm-comment-string.sl: status 0, level ...`, the near miss with the word in a comment and a string).
* `Compiler_MetadataEqualsReader` with the scalar-float default dropped (always 0): fails on every shipped shader with a float default (`ambientindirect numSamples`, `ambientindirect intensity`, `ambientlight intensity`, ...).
* `Compiler_MetadataMirror` with `-DMUTATE_INTERNAL=extraMember` and with `-DMUTATE_C=extraMember`: both exit 1 (`the internal member 'extraMember' has no entry in the map`, `the C member 'extraMember' has no entry in the map`); the unmutated run exits 0.
* Not taken on Linux: the three mutation runs (the macOS evidence stands; the code under test is the same on both).

## Phase 6

### Before writing anything: does `LibShader_Format_rslo_lower_minor` also skip on the Phase 4 commit (ef43074a)?

Yes, by design and unchanged since before this spec. The test returns 77 (CTest `SKIP_RETURN_CODE`) when `RSLO_FORMAT_MINOR == 0` (`src/libshader/tests/test_format_versions.cpp`, `rsloLowerMinor()`: "the supported .rslo minor is 0, so no lower minor exists"); `RSLO_FORMAT_MINOR` is 0 in `src/common/rsloFormat.h`. Between ef43074a and the Phase 5 commit nothing under `src/libshader/tests` or `src/common/rsloFormat.h` changed (`git diff --stat ef43074a HEAD -- src/libshader/tests` is empty; the three Phase 5 files of the compiler that `git diff` lists, `rslo.h`, `rslo.cpp` and `formats.cpp`, define no format constant), and the Phase 4 validation already records "one Skipped by its own rule" in its `-L 'link|plugin_abi|common|libshader'` run. It was not run on a Phase 4 build: no second tree of that commit was built, the evidence is the unchanged source and the unchanged constant.

### T115 to T117: the tests, and their red evidence

* `PluginAbi_InstallList` (`tests/plugins/checks/check_install_list.cmake`) has a new rule: no two installed headers share a file name ignoring case (`rslo.h` and `RSLO.h` are one name on a case-insensitive file system, and every header is included by file name alone). `-DMUTATE_DUP=<name>` appends a name to the list for the mutation run. Red evidence on the starting list plus `RSLO.h`: exit 1, `the installed header list names RSLO.h twice (file names are compared ignoring case, and rslo.h is the inspection API's)`; the unmutated list: exit 0. The check ran on the starting tree's list before `RSLCompile.h` joined it, so the rule is the only change of the check (this is the change T115 asks for, to an approved check).
* The consumer project `tests/rslcompile/consumer/` (a standalone CMake project: no `add_subdirectory`, no include directory and no link option of its own) with `consume.c` (C17: `orRslcCompile` path to path and memory to memory, the two objects compared) and `consume.cpp` (C++20: `compileFileToFile` and `compileMemory`, compared); `-DCONSUMER_MODE=shared|static|old` (`old` with `CONSUMER_OLD_STATIC` links `openRender::shader_compiler` or `shader_compiler_static`).
* `tests/rslcompile/run_package_consumer.cmake` and the tests `Compiler_PackageConsumer` (label `rslcompile_package`) and `Compiler_PackageConsumerFHS` (label `rslcompile-package`, registered only with `-DOPENRENDER_RSLCOMPILE_PACKAGE_TEST=ON`). The runner installs with `DESTDIR` (never `--prefix`, GitHub #23), asserts that every absolute path the install prints is under the DESTDIR, builds the consumer four ways, runs each program with `DYLD_LIBRARY_PATH`/`LD_LIBRARY_PATH` on the DESTDIR and asserts from the loader's own list (`DYLD_PRINT_LIBRARIES`, `LD_DEBUG=libs`, `calling init:` lines only on Linux) that `libRIBCommon` (and `libRSLCompile` for the shared variants) came from the DESTDIR, and compares every object with `oshader`'s byte for byte (`.rslo` always, `.slo` for the shared library when the build has the JIT). The `Static` configures forward the main build's vcpkg toolchain lines on macOS (GitHub #141), as `tests/link/run_package_test.cmake` does.
* Red evidence, macOS, `ctest -R '^Compiler_PackageConsumer$'` on the tree with no header in the list: `run_package_consumer: RSLCompile.h is not installed in <DESTDIR>/usr/local/include` (the first run also showed a defect of the runner: an "Installing" line of the form `137 shader sources (.sl) -> <dir>` was read as a path; the runner now reads the absolute paths a line names).

### T118, T119: the install rules and `INSTALL_ARTIFACTS.md`

* `RSLCompile.h` and `RSLCompile.hpp` are appended to `OPENRENDER_PUBLIC_HEADERS`; `src/ri/CMakeLists.txt` installs the list, so no install rule changed. `libRSLCompile` and `libRSLCompile_static` already carried `$<BUILD_INTERFACE:.../public>` and `$<INSTALL_INTERFACE:${OPENRENDER_INCLUDE_INSTALL_DIR}>` (Phases 1 and 2); `openRenderConfig.cmake.in` already states the component list, the old aliases and `RSLCompile_static`'s shared `RIBCommon`/`RIBShadeop` (Phase 1), so it is unchanged.
* `tests/plugins/checks/stage_headers.cmake` (the helper of `PluginAbi_InstallHeaders`, `_HeadersC17`, `_HeadersCxx20`) looks a header up in a fixed list of source directories; `src/libshader/compiler/public` is appended, which `PluginAbi_InstallHeaders` needed (`PRECONDITION: the install set names headers the tree does not have: RSLCompile.h;RSLCompile.hpp`).
* `INSTALL_ARTIFACTS.md`: the rows `libRSLCompile.{dylib,a}` (and `libshader_compiler.*` as compatibility symlinks for one release), the component table (`RSLCompile`, `RSLCompile_static` and the old names as aliases), the header list and the directory tree (11 headers), the totals (Header Files 9 to 11, Total Installed Files 94 to 96), and the sentence that `libRSLCompile.a` links the shared `libRIBCommon` and `libRIBShadeop`.

### T120 to T122: macOS results (swap gate before every job except the three named below; `-j4`)

* Build `cmake --build build --config Release -j4`: exit 0.
* `-R '^(PluginAbi_.*|Compiler_PackageConsumer|Compiler_HeaderStrictC17|Compiler_CxxWrapper)$'`: 18 of 18; `-L plugin_abi`: 72 of 72; `-L 'rslcompile|libshader|link|common'`: 95 of 95 (one Skipped by its own rule, `LibShader_Format_rslo_lower_minor`).
* `Compiler_PackageConsumer`: the consumer builds and runs as C17 and C++20 against the shared package (`.rslo` and `.slo`), the Static component, and the two old aliases; every object equals `oshader`'s; every `libRSLCompile`, `libRIBCommon` and `libRIBShadeop` the loader lists comes from `build/or043-install/usr/local/lib` (about 16 s).
* Opt-in opposite-layout run (T121; the build tree is self-contained, so the scratch tree is FHS, `include/openRender`): `-DOPENRENDER_RSLCOMPILE_PACKAGE_TEST=ON`, `ctest -L '^rslcompile-package$'`: passed, 200.75 s and 192 s (two runs, the second with `-V` to read the log); the scratch work directory held 716696 kB (about 700 MB) before the runner removed it (the plan's 1.2 GB and 45 to 60 minutes were estimates; the second tree built and installed in about 3 minutes at `-j4`). The option is back to OFF.
* Mutation runs (T122), macOS: `Compiler_PackageConsumer` with the DESTDIR's `libRSLCompile*` files removed (`-DMUTATE=empty-libdir`): exit 1, the shared consumer does not configure (`openRender::RSLCompile` references a file that does not exist); the run does not fall back to the deploy tree. With the installed `RSLCompile.h` removed (`-DMUTATE=wrong-header`): exit 1, `consumer-build-shared failed`. `PluginAbi_InstallList` with a duplicate name (`RSLO.h`): exit 1 (see T115).
* Swap gate: three jobs started below 1 GiB free (the configure and the build at 993 MB, the second `ctest` at 1003 MB), because the gate was read by eye; from then on every job ran behind a script that waits until 1 GiB is free (it waited up to about 10 minutes while another spec held the lock). None failed for memory.
* `ctest -L architecture` (T125): 47 of 47.

### T123: Linux (Ubuntu 24.04, GCC 13 `-Werror`, FHS layout, `-j2`, tree `openrender-043`)

* Build `cmake --build build --config Release -j2`: exit 0, no warning.
* `-R '^(Compiler_PackageConsumer|PluginAbi_.*)$'`: 16 of 16 (`Compiler_PackageConsumer` 19 s: the FHS layout, `include/openRender`, the loader's `LD_DEBUG=libs` `calling init:` lines all under the DESTDIR, `.rslo` and `.slo` objects equal `oshader`'s); `-L rslcompile`: 37 of 37; `-L architecture`: 47 of 47.
* The opposite-layout run on Linux (the self-contained layout, `Compiler_PackageConsumerFHS`) is a Phase 7 task and was not run.
* The Linux jobs waited in the lock queue behind other specs' runs (about 18 minutes for the first).

## Phase 7 (before sync 2)

### T128 to T131, T138: documents written before the second sync (2026-11-26)

* `Compiler_DocPaths` (`tests/rslcompile/check_doc_paths.cmake`, registered in `tests/rslcompile/CMakeLists.txt`, label `rslcompile`): the header's `OR_RSLC_API_VERSION_*` must equal the newest row of its history table; each document must state the current version in prose and carry the history table, every row of which is a row of the header's and the other way round; every path reference (backtick token or link target, outside fenced code) must exist; an input that is missing or empty is `FATAL_ERROR`. Red evidence: with the two documents absent the script stops with `.../DEVNOTES_DETAILS/COMPILER_LIBRARY.md does not exist` (exit 1). Mutation runs (script run directly): the guide with `compiler API 1.1.0` fails (`states compiler API 1.1.0, the header says 1.0.0`); a reference to `tests/rslcompile/nonexistent/` fails (`names nothing in the tree`). With the documents as written the script passes (`1.0.0; 16 path references ... all exist`). It has not yet been run through `ctest` (no Mac job could start: the swap gate stayed under 1 GiB for the whole wait, 738 to 1022 MB, and the Linux host did not answer on port 22); it is run in T132.
* Written: `DEVNOTES_DETAILS/COMPILER_LIBRARY.md` (the developer guide), `docs/site/content/manual/reference/compiler-library.md` (the Hugo page), a "Compiler library (spec 043)" section of `DEVNOTES_DETAILS/OSHADER_UPDATES.md`, a "Versioned interfaces that are not plug-in families" section and the two new headers in the installed list of `DEVNOTES_DETAILS/PLUGIN_ABI.md`, `man/oshader.1` (`-std=`, `--diagnostics=json`, an EXIT STATUS section with 0, 1, 2, 3 and 255, `PPINC` and `OPENRENDER_DUMP_IR`), the `DEVNOTES.md` status row, `NEWS.md`, `ChangeLog.md` (both dated 2026-11-26 from the system clock) and `INSTALL.md`.
* Not yet done of T130: `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` (DB-024's `oshader` edge count and the DB-019 note need archcheck's report, which is read on the tree after sync 2).
* `specs/043-compiler-library/claude-md-draft.md` is written (gotcha 51; the numbers and the reference-change log in it are re-read in T137 and T138 after the closing runs, so T138 is not ticked).

### T126, T127: sync 2 (no-commit merge of master f2239f76, in the working tree before this phase continued)

* Brought in: specs 035 and 054 and the merges for GitHub #230, #235, #268, #269, #236, #234, #169 and #156 (722 files). The merge diff has **no change under `src/libshader/compiler/`, `src/oshader/`, `scriptFunctions.h`, `scriptOpcodes.h` or `shaders.sha256`**, so nothing was regenerated and no reference was captured: `LibShader_CompilerTableDrift`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, `Compiler_NoExitGrep` and `Compiler_NoExitCorpus` all pass on the merged tree (macOS). Conflicts the coordinator resolved keeping both sides: `NEWS.md`, `DEVNOTES.md`, `tests/CMakeLists.txt` (rslcompile next to closures and cellshading), `.specify/feature.json` (kept at 043). `CLAUDE.md` is master's (gotchas 1 to 50, sweep 847 entries); `claude-md-draft.md` is rebased on it (gotcha 51).
* The base for the closing validation is therefore master f2239f76 plus the Phase 0 to 7 work of this branch.

### T132: macOS build and the label runs after sync 2 (swap gate of 1 GiB checked before every job by a script, `-j4`)

* `cmake --build build --config Release -j4`: exit 0, no compiler error; the 23 warnings are the linker notes that were there before the spec.
* `-L architecture`: 47 of 47; `-L rslcompile`: 38 of 38 (`Compiler_DocPaths` and `Compiler_PackageConsumer` among them); `-L link`: 10 of 10; `-L plugin_abi`: 72 of 72; `-L libshader`: 30 of 30; the byte guards (`ShaderCompilerImmutability`, `Shaders_BytesUnchanged`, `Compiler_Bytes137`) pass.
* archcheck (`-L architecture -V`): 2779 edges (1935 include, 844 link), 68 `CONSUMER` edges; `oshader` has one, `src/oshader/oshader.cpp -> src/libshader/compiler/public/RSLCompile.h`, down from 3 (DB-024 and DB-019 are updated in `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`; no allowlist line was added or removed, `tests/architecture/allowlist.txt` is unchanged).

### T134: macOS, the everyday run and the sweep (after sync 2)

* `ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4`: **2286 of 2286 passed** (330 s), one test not run by its own rule (`LibShader_Format_rslo_lower_minor`, skipped by design: the supported `.rslo` minor is 0). Master's known intermittents did not recur; no new failure.
* `ctest --test-dir build -L '^determinism-sweep$' -j2`: **847 of 847 passed** (619 s).

### T133: the no-JIT check (SC-010; case (a): #16 and #201 are on the synced tree, the whole JIT-off tree is built)

* macOS: `cmake -B build-nojit -S . -DOPENRENDER_ENABLE_JIT=OFF`, `cmake --build build-nojit -j4`: exit 0, no error (the new files are warning-clean with the JIT off, `-Werror` is on). `ctest --test-dir build-nojit -L rslcompile -j4`: **37 of 38**. `Compiler_Capabilities` reports no `slo` and passes; `Compiler_CapabilitiesStatic`, `Oshader_Transcript` (its `--jit` case against the no-JIT variant of the reference) and `Compiler_PackageConsumer` (the whole tree is built, so it runs) pass.
* The one failure, on both platforms (Linux: GCC 13, `-DINSTALL_SELFCONTAINED=OFF`, `-j2`, the same 37 of 38): **`Compiler_Bytes137`**, `tests/rslcompile/test_phase3.cpp:374`: `EXPECT(compared > 1000)`. The count of compared routes is 556 of 556 (139 items x 4 routes, `.rslo` only): every route of the `.rslo` is byte-equal, and the test fails only because its coverage floor of 1000 assumes both formats (1,104 routes with the JIT). The floor is a defect of the test's expectation for a build with one format, not of the library. This is a change to an approved test; **it was submitted for approval and approved by the maintainer** (applied 2026-11-29): replace `EXPECT(compared > 1000)` by `EXPECT(compared > 500 * formats.size())` (the per-format floor stays 500, the JIT build still needs more than 1000, the no-JIT build more than 500; nothing is widened for a build that compares both formats). Applied exactly as approved (`EXPECT(compared > 500 * formats.size());` in place of `EXPECT(compared > 1000);`, `tests/rslcompile/test_phase3.cpp:374`); see "T133 and T135 after the approved test change" below.

### T135: Linux (Ubuntu 24.04, GCC 13 `-Werror`, `-j2`, tree `openrender-043`, FHS; the tree was synced after sync 2)

* `cmake --build build --config Release -j2`: exit 0, no error and no warning.
* `-L architecture`: 47 of 47; `-L rslcompile`: 38 of 38; `-L link`: 10 of 10.
* The everyday run `-LE 'determinism-sweep|gi_determinism_long' -j2`: **2285 of 2287 passed**, one skipped by its own rule (`LibShader_Format_rslo_lower_minor`); the two failures are `TextureTile_RenderByteIdentical` (GitHub #45, the expected Linux failure) and `Visual_sphere-texture3d-bake3d-reyes`, a segmentation fault of the intermittent texture3d `bake3d` crash (GitHub #122). The second one, re-run alone five times (`ctest -R '^Visual_sphere-texture3d-bake3d-reyes$'`), passed five times of five, so it is the known intermittent. No new failure. (`Total Test time` 978 s; the first attempt of this run was typed with a quoting error, rc 127, and ran nothing.)
* The sweep `-L '^determinism-sweep$' -j2`: **847 of 847 passed** (1591 s).
* The opt-in opposite-layout run on Linux (the build tree is FHS, so the scratch tree is the self-contained layout; the test keeps the name `Compiler_PackageConsumerFHS`): `-DOPENRENDER_RSLCOMPILE_PACKAGE_TEST=ON`, `ctest -L '^rslcompile-package$' -j2`: passed, **722 s**; the option is back to OFF.
* The no-JIT tree: see T133 (37 of 38, `Compiler_Bytes137`).

### T136: the opt-in opposite-layout run after sync 2

Sync 2 touched `src/ri/CMakeLists.txt` and `src/libshader/shading/CMakeLists.txt` (the install and the package), so the macOS run was repeated on the synced tree: `-DOPENRENDER_RSLCOMPILE_PACKAGE_TEST=ON`, `ctest -L '^rslcompile-package$'`: **passed, 201 s** (the FHS scratch tree against the self-contained build tree), the option back to OFF. Phase 7's own edits touched documents only; `Compiler_PackageConsumer` (everyday layout) passes on both platforms on the synced tree. The Linux opposite-layout run is above.

### T137: the success criteria

Commands are ctest labels or names on the synced tree (`build`); "mac" is macOS (Apple clang, `-j4`), "linux" is Ubuntu 24.04, GCC 13 `-Werror`, `-j2`. The mutation column points at the phase section that records each test's mutation runs (the full list is in those sections; Phase 7 repeated none except `Compiler_DocPaths`).

| SC | Test(s) and command | macOS | Linux | Mutation runs |
|---|---|---|---|---|
| SC-001 bytes, 137 shaders x 2 formats | `Compiler_Bytes137` (path and memory, in and out, equal to `oshader`, to `ShaderCompilerImmutability`'s reference and to `Shaders_BytesUnchanged`'s line); `-L rslcompile` | rslo 139 items, 556 of 556 routes; slo 137 items, 548 of 548 | the same | recorded in the Phase 1 and Phase 3 sections |
| SC-002 consumer, installed package | `Compiler_PackageConsumer` (the build tree's layout, four ways, C17 and C++20, `.rslo` and `.slo`) and `Compiler_PackageConsumerFHS` (the opposite layout) | both pass (16 s; 201 s) | both pass (19 s; 722 s) | `-DMUTATE=empty-libdir`, `wrong-header`: both fail (Phase 6) |
| SC-003 architecture | `-L architecture`; `Oshader_PublicApiOnly` | 47 of 47; allowlist unchanged; `oshader` 3 edges to 1 (the public header) | 47 of 47 | recorded in the Phase 4 section |
| SC-004 order independence | `Compiler_OrderIndependence` | 411 of 411 equal per format | the same | recorded in the Phase 3 section |
| SC-005 metadata | `Compiler_MetadataEqualsReader` (137 x 2 and two synthetic shaders, bit for bit), `Compiler_MetadataMirror` | 276 objects, 0 differences | the same | a dropped default and a member added to one side: both red (Phase 5) |
| SC-006 no exit | `Compiler_NoExitCorpus`, `Compiler_NoExitGrep`, `Compiler_OutOfMemory` | pass | pass | recorded in the Phase 2 and Phase 3 sections |
| SC-007 `oshader` unchanged | `Oshader_Transcript`, `Oshader_StdOption`, `Oshader_StdOptionRsl2`, `Oshader_DiagnosticsJson`, `Oshader_PreprocessExit2` | pass | pass | recorded in the Phase 0 and Phase 4 sections |
| SC-008 memory | `Compiler_RepeatMemory`, `Compiler_RepeatMemoryFailing` | growth 224 KB (success), 32 KB (failing), against the 32,768 KB limit | 4 KB, 60 KB, against 66,560 KB | recorded in the Phase 3 section |
| SC-009 API version and docs | `Compiler_ApiVersion`, `Compiler_DocPaths` | pass | pass | version 1.1.0 in a document; a nonexistent path: red (Phase 7) |
| SC-010 JIT and no JIT | `Compiler_Capabilities`, `Compiler_CapabilitiesStatic`; the no-JIT tree | JIT on reports `slo`; JIT off reports none: no-JIT tree 38 of 38 after the approved per-format floor (T133) | the same: 38 of 38 | the first no-JIT run failed `Compiler_Bytes137`'s coverage floor (37 of 38); fixed by the approved per-format floor |
| SC-011 names | `Link_RenameAliases`, `Link_InfoRuntimeNotCoLinked`, `Link_CompilerCoLink`, `Link_CompilerStaticCoLink`; `-L link` | 10 of 10 | 10 of 10 | `Link_CompilerCoLink` with `/usr/bin/true`: all four problems named, rc 1 (Phase 2) |
| SC-012 nothing disabled, nothing widened | the everyday run `-LE 'determinism-sweep|gi_determinism_long'`; the sweep | 2286 of 2286; sweep 847 of 847 | 2285 of 2287 (#45 and the intermittent #122, which passed 5 of 5 alone); sweep 847 of 847 | no threshold, no test list changed; the reference log below |
| SC-013 RISpec B.4 | `Compiler_PreprocessErrorsFail`, `Oshader_PreprocessExit2`, `Oshader_Transcript` | pass | pass | recorded in the Phase 4 section |

The mutation rows other than those of Phases 5, 6 and 7 are as recorded in the phase sections above; none was repeated in Phase 7.

**Reference-change log (SC-012, FR-030):** exactly the three recorded reviewed changes, each applied as proposed and approved: `src/libshader/tests/reference/macos/oshader_help.txt` (the two new option lines, in the no-argument and `--help` text, T092) and the `Oshader_Transcript` references for the two FR-032 cases (a missing `#include` and a `#error`: exit 0 to exit 2, no object, no "compiled" line), `tests/rslcompile/reference/macos/oshader_transcript.txt` (T093) and the Linux one (T099). No threshold was widened, no test disabled, no other reference changed or re-captured; `shaders.sha256` and `tests/shaders/references` are master's.

**Test inventory added by spec 043** (besides the labels above): `PluginAbi_QuietVerdict`, `Common_ThreadDiagnosticSink`, `Compiler_ShadeopMessagesCaptured`, `Oshader_StdOption`, `Oshader_StdOptionRsl2` (a new test; `Oshader_StdOption` is unchanged), `Oshader_DiagnosticsJson`, `Compiler_OutOfMemory` (confirmed by the maintainer on 2026-11-23), `Oshader_PreprocessExit2`, `Compiler_RepeatMemoryFailing`, `Compiler_ApiStructSize`, `Compiler_NoGit`, `Compiler_Detection`, `Compiler_Rsl2Refused`, `Compiler_ForceRsl1`, `Compiler_MetadataEqualsReader`, `Compiler_MetadataMirror`, `Compiler_PackageConsumer`, `Compiler_PackageConsumerFHS` (opt-in), `Compiler_DocPaths`, and the `PluginAbi_InstallList` uniqueness rule. Approved tests changed for their stated purpose: `Compiler_CxxWrapper` (`detect()` answers a level, Phase 5), the four vacuous-pass checks retargeted at `libRSLCompile_internal` (T047a).

**Interim items of Phases 2 and 3 and their removal:** `oshader` as an adapter over `ppRun` linking `libRSLCompile_internal` (Phase 2): removed in Phase 4 (it links `libRSLCompile` and `libRIBCommon` only, `Oshader_PublicApiOnly`); the interim pipeline's `tmpfile()` and `<out>.rslc-tmp` (Phase 2): removed in Phase 3 (memory streams, an atomic write in the final directory); the preprocessor's own `PPINC` and `/usr/include` (Phase 2): removed in Phase 3, `oshader` reads `PPINC`; memory input and output, detection and the metadata accessors answering `UNSUPPORTED` (Phase 2): implemented in Phases 3 and 5. Nothing interim remains in the tree.

**SC-008 against the maintainer's number:** the limits (32,768 KB macOS, 66,560 KB Linux, `RSLC_REPEAT_GROWTH_KB`) are two times today's `oshader` growth (16 MB and 32 MB); the library's measured growth is 224 KB and 4 KB for 1,000 successful compiles and 32 and 60 KB for 1,000 failing ones, two orders of magnitude under, so the limits could be lowered; none was raised or lowered by this spec.

### T133 and T135 after the approved test change (2026-11-29)

The floor of `Compiler_Bytes137` is now per format: `EXPECT(compared > 500 * formats.size());`. With the JIT the test still requires more than 1000 compared routes (1,104 are compared); without it more than 500 (556). Approved by the maintainer on 2026-11-29, applied as written, nothing else of the test changed.

* macOS (swap gate before each job, `-j4`): main tree rebuilt, `-L rslcompile` **38 of 38** (`Compiler_Bytes137` passes, JIT floor 1000); the no-JIT tree rebuilt, `-L rslcompile` **38 of 38** (`Compiler_Bytes137` passes, floor 500).
* Linux (GCC 13 `-Werror`, `-j2`, tree `openrender-043`, synced): main tree rebuilt, `-L rslcompile` **38 of 38** (17 s); the no-JIT tree (`-DINSTALL_SELFCONTAINED=OFF -DOPENRENDER_ENABLE_JIT=OFF`) rebuilt, `-L rslcompile` **38 of 38** (15 s), `Compiler_PackageConsumer` included (case (a), the whole tree).
* The change is logged in the reference-change log below as "test floor made per format (approved)": it is a test expectation, not a reference, a threshold of an image comparison or a disabled test.

**Reference-change log, addition:** `tests/rslcompile/test_phase3.cpp:374`, test floor made per format (approved 2026-11-29): `compared > 1000` becomes `compared > 500 * formats.size()`. The JIT build's requirement is unchanged (more than 1000 routes); a build with one format requires more than 500.
