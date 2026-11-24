# Implementation Plan: Shader Compiler Library

**Branch**: `043-compiler-library` | **Date**: 2026-11-23 | **Spec**: [spec.md](spec.md)

**Input**: Feature specification from `specs/043-compiler-library/spec.md` (clarified 2026-11-23)

**Status**: O-1 to O-21 approved by the maintainer as recommended (2026-11-23); spec.md, this plan and the contracts are
amended to match. O-21 (from the RISpec 3.2 review) replaced O-16: preprocessor errors fail the compile (spec FR-032).
O-22 (the JSON key names), O-23 (the forced `-std=rsl2` refusal text) and O-24 (the non-identifier `#` branch in skipped groups) were approved by the maintainer after the analyze stage; no item is open.

## Summary

Make the RSL compiler a public library, `libRSLCompile` (renamed from `libshader_compiler`, old names kept one release), with
a versioned C API (`RSLCompile.h`, API 1.0.0, unstable within 1.x until the milestone closes) and a header-only C++ wrapper
(`RSLCompile.hpp`), installed shared and static and `find_package`-able; turn `oshader` into a thin CLI over it; keep every
shipped shader's bytes identical.

Technical approach (research.md R1 to R22):

- **No redesign of the front end or the emitters.** In-memory input is a memory entry in the preprocessor's file stack;
  in-memory output is `open_memstream` under the unchanged `fprintf` emitters and `raw_svector_ostream` under the unchanged
  bitcode writer; path output is written only on success, atomically (R7).
- **Failure is a value**: `CScriptContext::fatal()` throws an internal exception; the C preprocessor `longjmp`s; every C entry
  catches everything (R8).
- **Diagnostics are records that carry today's text and stream**, delivered live through a callback and stored (capped) in the
  result, so `oshader`'s stdout and stderr stay byte-identical (R9). Messages that libRIBShadeop raises during a compile are
  captured through a new thread-local sink of libRIBCommon (R10, approved O-10).
- **No hidden inputs**: the environment variables, the default include directory, the logging globals and `tmpfile()` leave the
  library; `oshader` keeps reading the environment and passes options (R11).
- **Private symbols**: the parser prefix becomes `rslc`; the shared library exports only `orRslc*` (macOS `exports.txt`, Linux
  hidden visibility + `--exclude-libs,ALL`); this also stops the second exported LLVM copy (R3, R4). Proof of unchanged bytes:
  the existing guards against master's checked-in hashes and references, run right after the rename (R3).
- **One internal lock** around preprocess, parse, IR and `.rslo` emission (R12).
- **Compile-time metadata** built by the compiler per format exactly as each reader fills it, compared with
  `describeShaderFile` for 137 shaders x 2 formats, plus a header-level mirror check (R15).
- **RSL 2.0 detection** on the preprocessed token stream for four constructs, refused with `OR_STATUS_UNSUPPORTED` (R16).
- An everyday out-of-tree consumer test against a DESTDIR install of the build tree, and an opt-in FHS second tree (R18).

## Technical Context

**Language/Version**: C++20 and C17 (`RSLCompile.h` and the preprocessor are strict C17), CMake ≥ 3.19, `-Werror`

**Primary Dependencies**: none new. `libRIBCommon`, `libRIBShadeop`, LLVM (≥ 15; core, bitwriter, support) when
`OPENRENDER_ENABLE_JIT`; POSIX `open_memstream`/`fmemopen` (macOS ≥ 10.13, glibc)

**Storage**: N/A; memory only. New recorded files: the `oshader` transcript references (captured once on the pre-change tree,
per platform) and the RSL 2.0 detection fixtures

**Testing**: CTest; labels `rslcompile` (everyday), `rslcompile-package` (opt-in), plus `architecture`, `link`, `libshader`

**Target Platform**: macOS (deployment target 13.3, Apple Silicon) and Linux (Ubuntu 24.04, GCC 13, `-Werror`)

**Project Type**: library + CLI (a compiler)

**Performance Goals**: no regression of the shader build (`shaders/CMakeLists.txt` still runs `oshader`); 1,000 in-process
compiles with bounded memory (SC-008, bound O-12)

**Constraints**: byte-identical `.rslo`/`.slo` for all 137 shipped shaders against the master 043 syncs with (FR-030);
`oshader` stdout/stderr/exit status identical to master's (SC-007); no allowlist line (FR-003); no test calls `git`; about
8.4 GB free disk (research R18: the everyday runs need no second build tree)

**Scale/Scope**: the compiler sources touched in small places (about 175 print sites, 13 + 3 exit paths, 2 `getenv`, the parser
prefix), a new API layer (estimated 1,500 to 2,500 lines), `oshader.cpp` rewritten (521 lines today), about 39 new tests (the 29 of contracts/checks-and-tests.md's first list, `Compiler_OutOfMemory`, the five tasks-stage additions, `Oshader_PreprocessExit2`, `Compiler_RepeatMemoryFailing`, `Compiler_ApiStructSize` and `Compiler_NoGit`), about
25 existing files edited

**Unknowns resolved in research.md**: every former NEEDS CLARIFICATION; the remaining choices are the open items below.

## Constitution Check

*GATE: passed before Phase 0 research; re-checked after Phase 1 design (below).*

**I. Clean code**: the API layer is new code with small functions (`api/session.cpp`, `api/compile.cpp`, `api/result.cpp`,
`api/diagnostics.cpp`, `api/detect.cpp`, `api/metadata.cpp`, `api/formats.cpp`, `api/compileLock.cpp`); the old code changes
only where it prints, exits or reads the environment. Pass.

**II. Language standards**: C17 header and preprocessor, C++20 elsewhere, `-Werror` on both platforms and both JIT settings
(no-JIT check, R18). Pass.

**III. TDD**: every new test is written and seen red first (contracts/checks-and-tests.md, "Red first because"); the
transcript reference is captured before the rewrite. Pass (enforced in tasks).

**IV. CLI**: `oshader` keeps its interface; `-std=` is added with help text; machine-readable output `--diagnostics=json` is
recommended (O-5). Pass with O-5 (oshader has no JSON output today; adding it improves compliance).

**V. Minimal dependencies**: none added. Pass.

**VI. Platforms**: macOS and Linux both validated (the symbol mechanisms differ per platform and both are tested). Pass.

**VII. Documentation**: a developer guide (`DEVNOTES_DETAILS/COMPILER_LIBRARY.md`), the Hugo page
`docs/site/content/manual/reference/compiler-library.md`, `man/oshader.1`, `DEVNOTES.md`, `DOMAIN_BOUNDARIES.md`, the CLAUDE.md
draft (FR-029). Pass.

**Principle VIII — Domain Separation and Modular Boundaries**:

- [x] Domains touched: **Shading** (`src/libshader/compiler/`, the library; D30 part 2: the public compiler library lives in
      Shading, no amendment); **Infra** (`src/common/`: `pluginAbi.{h,cpp}` gains a non-reporting verdict entry, R14;
      `diagnostics.{h,cpp}` gains a thread-local sink, R10, approved O-10); **Consumer** (`src/oshader/`, `tests/`). Shader DSO
      Operands (`libRIBShadeop`) is used as today, not changed.
- [x] No new cross-domain dependency: the compiler depends on Infra and Shader DSO Operands only (allowed: Shading → Shader DSO
      Operands; every domain → Infra), plus LLVM inside the image; it includes `src/libshader/include/openrender/ShaderMetadata.h`
      (Shading → Shading) and links nothing of `libRSLInfo` (R15). `oshader` (Consumer) depends on the public header only.
- [x] Interface changes specified: the C API (contracts/c-api.md), the C++ wrapper (contracts/cpp-wrapper.md), the two Infra
      additions (research R10, R14), the CLI (contracts/oshader-cli.md), targets and package (contracts/targets-and-package.md).
- [x] No hider-specific special case (no hider is touched).
- [x] Plug-in interfaces: no shadeop, procedural or display interface changes (shadeop 1.1.0, display 2.0.0 unchanged). The new
      C API is versioned in the spec 037 convention from 1.0.0 (FR-005).
- [x] Registered violations: none extended. **DB-024** narrows (`oshader`'s 3 compiler-internal `CONSUMER` edges become 1 or 2
      public-header edges; reported, never failing); **DB-019** (Resolved) gets a note on the public library; **DB-023**
      unchanged. `tests/architecture/allowlist.txt` gets no line (FR-003, SC-003).

**Post-design re-check**: the design adds no edge outside the table; the static archive drops LLVM (O-1) and links the shared
Infra (O-2), which removes a two-copies-of-libRIBCommon case rather than adding one. Gate: **pass** (O-10 approved: the thread-local sink is an
additive Infra API).

## Project Structure

### Documentation (this feature)

```text
specs/043-compiler-library/
├── spec.md
├── plan.md                    # this file
├── research.md                # R1-R22
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── c-api.md               # the RSLCompile.h header contract (API 1.0.0)
│   ├── cpp-wrapper.md         # RSLCompile.hpp
│   ├── oshader-cli.md         # oshader behaviour, exit codes, transcript test
│   ├── targets-and-package.md   # targets, install, package, aliases, symbols, link checks
│   └── checks-and-tests.md    # every new and changed test
├── checklists/requirements.md
└── tasks.md                   # next stage (/speckit-tasks)
```

### Source code: new files

```text
src/libshader/compiler/
├── public/
│   ├── RSLCompile.h               # C API (installed)
│   ├── RSLCompile.hpp             # C++ wrapper (installed)
│   └── metadata-mirror.txt        # ShaderMetadata <-> C mirror field map (Compiler_MetadataMirror)
├── api/
│   ├── session.cpp                # sessions, options copy, version check (R13, R14)
│   ├── compile.cpp                # the compile pipeline, lock, abort handling (R7, R8, R12)
│   ├── result.cpp                 # result object and accessors
│   ├── diagnostics.{h,cpp}        # the record collector, the text rendering, the thread-local capture (R9, R10)
│   ├── detect.{h,cpp}             # RSL 2.0 detection (R16)
│   ├── metadata.{h,cpp}           # compile-time metadata per format (R15)
│   ├── formats.cpp                # format dispatch, compiled twice (RSLCOMPILE_WITH_SLO) (R5)
│   ├── compileLock.cpp            # the internal mutex (R12)
│   └── memoryStreams.{h,cpp}      # open_memstream / fmemopen helpers, atomic file write (R7)
└── exports.txt                    # macOS exported-symbols list (R4)
tests/rslcompile/                  # the new tests, fixtures (bad/, rsl2/), consumer/, reference/{macos,linux}/
DEVNOTES_DETAILS/COMPILER_LIBRARY.md
docs/site/content/manual/reference/compiler-library.md
```

Deleted: `src/libshader/compiler/libshader_compiler_init.cpp` (R4, R11).

### Existing files and APIs 043 modifies (the explicit list)

**Compiler sources (Shading)**

| File | Change |
|---|---|
| `src/libshader/compiler/CMakeLists.txt` | targets of contracts/targets-and-package.md; `flex_file`/`bison_file` prefix `rslc`; visibility, `exports.txt`, `--exclude-libs`; install rules; ALIAS targets; compatibility symlinks |
| `src/libshader/compiler/rslo.y`, `rslo.l` | prefix rename of the parser/lexer symbols they name; a new internal entry point compiles a `FILE *` and produces no file; **`CScriptContext::compile(FILE *, char *)` stays as a thin internal wrapper over it (it keeps the output-name logic), so no existing caller (`oshader` before its rewrite, the white-box tests) changes**; `rsloerror` → `rslcerror`; `rslo.l` overrides `YY_FATAL_ERROR` so the flex skeleton records a diagnostic and aborts the compile through the same `CCompileAbort` path, with no `exit`, and sets `yyin` and `yyout` explicitly (`yyout` to a discarded stream: the skeleton's `ECHO` writes nowhere); `rslclex_destroy()` after each compile |
| `src/libshader/compiler/rslo.cpp`, `rslo.h` (internal) | `error`/`warning`/`fatal` record instead of print (dynamic buffer), `fatal` throws `CCompileAbort`; `printDefine` records; `generateCode(FILE *out)` is the new entry (the caller supplies a memory stream) and **`generateCode(const char *)` stays as a thin wrapper over it** for existing callers; `getenv("OPENRENDER_DUMP_IR")` → a context flag; `tmpfile()` → discarded memory stream; `legacyRSLObjectExt` and the output naming leave the compiler (CLI's) |
| `src/libshader/compiler/expression.cpp` | the 9 `fatal()` callers unchanged in source (they now throw); no print to stdout/stderr there (its 82 matches are `out_printf` to the emitter stream) |
| `src/libshader/compiler/llvmEmitter.cpp`, `llvmEmitter.h` | the `fprintf(stderr, ...)` sites → emit records (13 at `b9dec4e5`, **14 on master since #200**, merge `b12b4811`, which added "the category operand of 'illuminance' does not resolve"), plus the `llvm::errs()` IR dump; `getenv("OPENRENDER_DUMP_IR")` → a parameter; new buffer entry `emitLLVMBitcodeToBuffer(...)`; `emitLLVMBitcode(path)` kept for the white-box tests, implemented on the buffer variant. #200's illuminance edit (the `op_illuminance_begin_v3` call for the 4- and 6-operand forms) is untouched by 043: only its one new `fprintf` becomes a record, in Phase 3 after sync 1 (R19). |
| `src/libshader/compiler/passes/passManager.cpp` | the `[IR]` trace → records |
| `src/libshader/compiler/preproc/pp.h`, `pp1.c`, `pp2.c`, `pp3.c`, `pp4.c`, `pp5.c`, `pp6.c`, `pp7.c` | memory input entry; `Output` from the caller; `prmsg`/`fatal`/`usage`/`#message`/verbose prints → a report hook; `fatal`/`usage`/`out_of_memory` → `longjmp`; `ppReset()`; `getenv("PPINC")` and `DFLT_PATH` removed; the 26 `LOG_DEBUG` traces removed; the error count reported to the caller (FR-032); the dead `exit` in `pp1.c` removed. `preprocess()` keeps its argv-style options internally (the API builds the argv); O-24: `pp1.c`'s non-identifier `#` branch guarded by `Ifstate == IFTRUE`; the `#if DEBUG`, Stats and Verbose blocks and the `STDERR` macro deleted |
| `src/libshader/compiler/builtinTables.cpp` | unchanged; regenerated only if a re-sync brings a change of `scriptFunctions.h`/`scriptOpcodes.h` |

**CLI (Consumer)**

| File | Change |
|---|---|
| `src/oshader/oshader.cpp` | rewritten over the public API (contracts/oshader-cli.md); `-std=`; `--diagnostics=json` (O-5) |
| `src/oshader/CMakeLists.txt` | no compiler-internal include path (the public directory comes through the target); links `libRSLCompile`, `openrendercommon` |
| `man/oshader.1` | `-std=` (and `--diagnostics=json`) |

**Infra (src/common)**

| File / API | Change |
|---|---|
| `src/common/pluginAbi.{h,cpp}` | **new** quiet overload `SPluginVersionVerdict checkPluginVersion(const SPluginFamily &, uint32_t declared, EPluginReport::Quiet)` (verdict only: no report, no cache); the existing entries unchanged in behaviour and share the verdict code (R14, O-11) |
| `src/common/diagnostics.{h,cpp}` | **new** `CDiagnosticSink *installThreadDiagnosticSink(CDiagnosticSink *)`, consulted before the process sink (R10, approved O-10) |

**Build, package, install**

| File | Change |
|---|---|
| `CMake/openRenderPublicHeaders.cmake` | `RSLCompile.h`, `RSLCompile.hpp` appended to `OPENRENDER_PUBLIC_HEADERS` |
| `CMake/openRenderConfig.cmake.in` | component comment; `shader_compiler` and `shader_compiler_static` package aliases |
| `src/libshader/CMakeLists.txt`, `src/shadeop/CMakeLists.txt` | comments naming `libshader_compiler` |
| `INSTALL_ARTIFACTS.md` | rows, component table, the shared-`libRIBCommon` sentence |
| `tests/CMakeLists.txt` | `add_subdirectory(rslcompile)` |

**Tests and checks (existing files)**

| File | Change |
|---|---|
| `src/libshader/tests/CMakeLists.txt` | **the overlap file with spec 035**: the ten white-box targets link `libRSLCompile_internal` (list in contracts/checks-and-tests.md); comments naming `libshader_compiler`. Spec 035 may add tests to the same file; the merge is textual |
| `src/libshader/tests/reference/macos/oshader_help.txt` | only if O-4 = update (the one reference change) |
| `tests/link/check_rename_aliases.cmake`, `tests/link/CMakeLists.txt` | `Link_RenameAliases` items 4 and 5; `Link_CompilerCoLink`, `Link_CompilerStaticCoLink` registered |
| `tests/link/check_info_runtime_not_colinked.cmake` | owner list narrowed (FR-026) |
| `tests/architecture/CMakeLists.txt` | `Compiler_IncludeBoundary` reads `libRSLCompile_obj`; `Oshader_PublicApiOnly`, `Compiler_NoExitGrep` registered under `architecture` |
| `tests/plugins/checks/CMakeLists.txt` | `libshader_compiler` → `libRSLCompile` (lines 67, 75, 158) |
| `tests/plugins/checks/check_install_list.cmake` | header-name uniqueness |
| `tests/plugins/checks/install_consumer/CMakeLists.txt` | `shader_compiler` → `RSLCompile` (+ the alias still checked) |
| `tests/unit/common/CMakeLists.txt` | `libshader_compiler` → `libRSLCompile` |
| `tests/shading_parity/CMakeLists.txt` | comment only |

**Documentation**

`DEVNOTES.md` (status row), `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` (DB-024 edges, DB-019 note), `DEVNOTES_DETAILS/OSHADER_UPDATES.md`
(a "Compiler library (spec 043)" section), `DEVNOTES_DETAILS/PLUGIN_ABI.md` (names the compiler API 1.0.0 as a versioned interface
that is not a plug-in family), `INSTALL_ARTIFACTS.md`, `NEWS.md`, `ChangeLog.md`, `INSTALL.md`, `man/oshader.1`, the new guide and site page; `claude-md-draft.md` at the end
of implement (the CLAUDE.md "Library names" paragraph, gotchas 32 and 42, the test list) for the maintainer to apply.

**APIs that change (summary)**

- New public: the `orRslc*` C API and the `openrender::rslc` wrapper.
- Removed from the shared library's exports: everything of the compiler but `orRslc*` (`CScriptContext`, `emitLLVMBitcode`, the
  passes, the `rslo*` parser globals, LLVM). In-tree white-box users move to `libRSLCompile_internal`.
- Internal: `CScriptContext::compile`, `generateCode`, `error`/`warning`/`fatal`, `printDefine`; `emitLLVMBitcode` (+ buffer
  variant); `preprocess()` (memory input, report hook, abort); `CPassManager::run` (trace to records).
- Infra: a quiet `checkPluginVersion` overload (new, O-11), `installThreadDiagnosticSink` (new, O-10).
- Exported CMake targets: `openRender::RSLCompile`, `openRender::RSLCompile_static` (new names); `shader_compiler*` aliases;
  the static target's contents and interface (O-1, O-2).
- `oshader`: `-std=` (new), `--diagnostics=json` (O-5), `--help` text (O-4).

**Structure Decision**: the library stays in `src/libshader/compiler/` (Shading), with the API layer in `api/` and the installed
headers in `public/`; tests in a new `tests/rslcompile/`; no new domain, no `domain-map.txt` change (`src/libshader/` is Shading,
`src/oshader/` and `tests/` are Consumer).

## Implementation phases (for /speckit-tasks)

Each phase ends with `ctest -L architecture` and a report; the maintainer commits between phases. No task depends on the merge.

0. **Sync and capture.** Re-sync 1 (R19: master with the #16/#201 fix, a hard gate unless the maintainer waives it in writing, plus #200, #115 and #204). Measure: a build of the synced tree;
   `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` green; the `nm` figures of research re-measured on macOS and Linux;
   the SC-008 baseline (R20); the count of preprocessor `Error:` lines in the shader build's output for every shipped and test
   shader (O-21: expected 0; a non-zero count is reported to the maintainer before Phase 2 changes the behaviour). Capture the `oshader` transcript references on macOS and Linux (pre-change tree).
1. **Rename and private symbols.** `libRSLCompile*` targets and aliases, compatibility symlinks, package aliases, every in-tree
   use renamed; the ten white-box tests on `libRSLCompile_internal`; **`oshader` links `libRSLCompile_internal` from this phase
   until the Phase 4 rewrite moves it to `libRSLCompile`** (today's `oshader.cpp` calls `CScriptContext` and `emitLLVMBitcode`
   directly; once the shared library exports only `orRslc*` it would not link, and with it the 137 shipped shaders, the renders
   and both byte guards would go); the `rslc` prefix, then the byte guards **alone** (same objects, so the proof is valid with
   `oshader` on the internal archive); `exports.txt`/visibility/`--exclude-libs`; logging globals out; `Compiler_SymbolTable`,
   `Link_RenameAliases`, `Link_InfoRuntimeNotCoLinked` narrowed, `Link_CompilerStaticCoLink`.
2. **API skeleton, failure as a value, diagnostics.** `RSLCompile.h`/`.hpp` (contract), sessions, the version check
   (the quiet `checkPluginVersion` overload, O-11), capabilities, the compile pipeline for path input/output, records with today's
   text, the thread-local capture (O-10), `fatal` → exception, the preprocessor `longjmp` + `ppReset`, `rslclex_destroy`; preprocessor
   errors fail the compile (FR-032, O-21: the result's `preprocessErrors`, no object); `Compiler_PreprocessErrorsFail`, `Compiler_NoExitCorpus`, `Compiler_Diagnostics`, `Compiler_DiagnosticCap`, `Compiler_ApiVersion`,
   `Compiler_ApiStructSize`, `Compiler_NoGit`, `Compiler_Capabilities`, `Compiler_HeaderStrictC17`, `Compiler_CxxWrapper`; `Link_CompilerCoLink` registered here, once its
   programs call `orRslcCompile` (in Phase 1 a program that references nothing of `libRSLCompile` would lose it from NEEDED under
   Ubuntu's `--as-needed` and pass while testing nothing, gotcha 43); it asserts with `readelf -d`/`otool -L` that both owners are
   loaded.
3. **In memory, no hidden inputs, the emitters.** Memory input, memory streams, the buffer bitcode entry, atomic path output,
   `getenv`/`PPINC`/`DFLT_PATH`/`tmpfile` out, the `llvmEmitter.cpp` record sites (all of this file's edits in this phase, R19),
   the lock; `Compiler_Bytes137`, `Compiler_SameBytesAnyName`, `Compiler_OrderIndependence`, `Compiler_NoPartialOutput`,
   `Compiler_NoEnvironment`, `Compiler_Concurrency`, `Compiler_RepeatMemory`, `Compiler_RepeatMemoryFailing`, `Compiler_OutOfMemory` (an allocation-failure injection, FR-019), and `Compiler_NoExitGrep`, registered here, where the last print sites (`llvmEmitter.cpp`) convert, so no architecture check carries a temporary exemption (maintainer, 2026-11-23).
4. **`oshader` over the library.** The rewrite, the exit-code mapping, `-std=`, (`--diagnostics=json`), help text (O-4);
   exit 2 for a preprocessor error (FR-032); the transcript reference's two FR-032 cases (a missing `#include`, a `#error`; the invalid directive, the unterminated `#if` and the invalid macro redefinition also move from exit 0 to exit 2, approved at Checkpoint 0, and are exercised by the preprocessor-error fixtures) changed in
   two reviewed tasks for the transcript, one per platform (2a macOS, 2b Linux), each alone; `Oshader_Transcript`, `Oshader_PublicApiOnly`, `LibShader_OshaderCliArgs` and the byte guards green with the new `oshader`.
   The tests written first: `Oshader_PublicApiOnly`, `Oshader_PreprocessExit2`, `Oshader_StdOption` and `Oshader_DiagnosticsJson` (hand-written expectations, no captured reference).
5. **Language level and metadata.** Detection and refusal; the metadata per format and its C mirror; `Compiler_Detection`,
   `Compiler_Rsl2Refused`, `Compiler_ForceRsl1`, `Compiler_MetadataEqualsReader`, `Compiler_MetadataMirror`.
6. **Package and consumer.** Install rules, header list, `INSTALL_ARTIFACTS.md`; `Compiler_PackageConsumer`,
   `Compiler_PackageConsumerFHS` (opt-in, run once), the install-list uniqueness rule.
7. **Documentation and validation.** The guide, site page, man page, DEVNOTES, DOMAIN_BOUNDARIES, `Compiler_DocPaths`; re-sync 2
   (R19); the no-JIT check (macOS, Linux); the everyday run and the sweep on macOS; Linux by the coordinator's procedure;
   `validation.md`; `claude-md-draft.md`.

## Open items for the maintainer (always ask, never guess)

All items are approved: O-1 to O-21 as recommended on 2026-11-23 (O-16 was approved, then replaced by O-21 after the RISpec review), and O-22, O-23 and O-24 after the analyze stage. The table keeps
the questions and answers for the record; no item is open.

| ID | Question | Recommendation | Depends |
|---|---|---|---|
| O-1 | The static archive and LLVM: a `.rslo`-only static archive, or keep the `.slo` emitter and make the package find LLVM for `Static`? | **`.rslo`-only** (precedent `libRSLInfo_static`; avoids a static LLVM interposing with `libRSLRuntime`'s exported LLVM on ELF; a consumer needs no LLVM development files). FR-027's "and LLVM when the install has the JIT" then reads "the static archive offers `.rslo` only, and the capability query says so". | R5, targets-and-package |
| O-2 | Should `libRSLCompile_static` link the shared `libRIBCommon`/`libRIBShadeop` (as `ribRender_static` does) or the static ones (as `libshader_compiler_static` does today)? | **Shared** (gotcha 22: one copy of the common state per process; FR-026's static-compiler + shared-runtime program). | R6 |
| O-3 | `oshader` exit codes on fatal paths: keep today's real codes (1 for a preprocessor fatal error such as a missing input file, 255 for a compiler fatal error), or normalise to the spec's 2/3? | **Keep today's** (SC-007 demands identical exit status; `missing_file.sl`'s exit 1 is pinned in `oshader_help.txt`). FR-019's "1 file, 2 preprocess, 3 compile" is reworded to the real mapping. | R17, oshader-cli |
| O-4 | `-std=` (and `--diagnostics=json`) change `oshader --help`, which `Shaders_BytesUnchanged` compares with `reference/macos/oshader_help.txt`. Update that reference? FR-030 forbids reference changes; US6.2 allows new option lines. | **Update it once**, in its own reviewed task: the only reference change of the spec, recorded in validation.md. Alternative: leave the options out of `--help` (against Principle IV). | R17 |
| O-5 | Add `oshader --diagnostics=json` (a MAY in FR-024)? | **Yes** (Principle IV wants machine-parseable output; the records exist; one help line, same reference update as O-4). Alternative: defer to a later spec. | R9 |
| O-6 | The RSL 2.0 construct list and wording (FR-014: "fixed at plan time from D11, in step with spec 044's brief"; issue #83 says only "structs and resizable arrays, Pixar RSL 2.0 semantics"). | The four constructs of R16 (struct definition, class shader, public/private method, resizable array local), not keyed on builtin names; text `<file>(<line>) Error: RSL 2.0 not supported by this library version: <phrase>`. Spec 044's specify stage starts from this list. | R16 |
| O-7 | `oshader`'s default level: `auto` (an RSL 2.0 source gets the new refusal instead of today's "Parse error before ..." lines; exit 3 either way), or `rsl1` (today's text)? | **`auto`** (D12: detected from syntax; the CLI shows what the library knows). SC-007's corpus holds no RSL 2.0 source. | R16, R17 |
| O-8 | `PPINC` and the default include directory `/usr/include`: move them into `oshader` (the library takes exactly the caller's list), or keep `/usr/include` as a built-in library default? | **Move both to `oshader`**, appended after `-I`/`SHADERS_INCLUDE` as today: the CLI is unchanged and the library depends on no host path. | R11 |
| O-9 | Remove the preprocessor's 26 `LOG_DEBUG` include traces (visible only with `ORENDER_INSTR_LEVEL=debug`; Phase 0 measured that `oshader -d debug` alone prints none on macOS and on Linux, so the earlier note about symbol interposition on Linux does not hold)? | **Remove** (the library may not read the environment or print; `oshader -d` keeps working for `oshader`'s own lines, of which it prints none today). | R11 |
| O-10 | Capture the messages `libRIBShadeop` raises during a compile (DSO load failures, missing exec symbols, module version verdicts) with a new thread-local sink in `libRIBCommon`, or leave them on the process sink as FR-017's one documented exception? | **Thread-local sink** (an additive Infra API; FR-017 then holds without exception). | R10 |
| O-11 | The version check: FR-007 says the deciding routine is `checkPluginVersion`, "extended only if a family needs it", but today's entries print through the process sink and cache per process (against FR-017). Add a quiet overload of `checkPluginVersion` (verdict only: no report, no cache)? | **Yes, as an overload of `checkPluginVersion`** (not a new name), so `PluginAbi_SingleCheckRoutine` can list `libRSLCompile` as a REFERENCER; the existing entries keep their behaviour and share the verdict code. | R14 |
| O-12 | SC-008's memory bound: the number. | Measure today's `oshader` over 1,000 in-process compiles at Phase 0; bound = resident growth between compile 100 and 1,000 under 4 MB, or twice today's growth if larger. The maintainer fixes the number from the measurement. **Decided at Checkpoint 0 (2026-11-24): provisional bounds of 32 MB on macOS and 65 MB on Linux (`RSLC_REPEAT_GROWTH_KB`, per platform), each twice today's measured growth between compile 100 and 1,000 (16.2 MB macOS, 32.3 MB Linux, `validation.md` Phase 0); the maintainer confirms or lowers them against the figure `Compiler_RepeatMemory` measures in Phase 3, and they are never raised.** | R20 |
| O-13 | The FHS layout of the out-of-tree consumer needs a second build tree (estimated 0.9 to 1.2 GB + 0.1 GB installed): an opt-in label run once per validation, or every day? | **Opt-in** (`rslcompile-package`); the everyday `Compiler_PackageConsumer` uses a DESTDIR install of the build tree (about 0.1 GB, no second tree). | R18 |
| O-14 | Compile-time metadata: the compiler fills it itself (typed defaults parsed from the default text it writes, with the inspection lexer's `sscanf("%f")`), guarded by a 137 x 2 comparison with `describeShaderFile`? | **Yes**. Linking `libRSLInfo` into the compiler is ruled out: it would put the RSLInfo owner in every compiler program's closure, against the narrowed co-link rule. | R15 |
| O-15 | Re-sync points with the bug-fix work. | **Two**: before implement Phase 1 (after the #16/#201 fix and, if landed, #200), and before the closing validation. The `llvmEmitter.cpp` edits stay in Phase 3; a `fprintf(stderr, ...)` that #200 adds is converted at the merge; `builtinTables.cpp` is regenerated if the engine's tables change. | R19 |
| O-16 | A missing `#include` or a `#error` is not fatal today (counted; the compile goes on, and an object can be produced with exit 0). Keep that (status `OK` with `errors > 0` when an object is produced)? The spec's US2 scenario 3 assumed they end the process. | Approved: keep, and the spec's scenario corrected (done). **Re-opened as O-21** by the RISpec 3.2 review. | data-model |
| O-17 | The lock's scope: preprocess through IR and `.rslo` emission, with `.slo` emission and file writes outside? | **Yes**; widen it to the whole compile if `Compiler_Concurrency` shows shared state in the emitter (the contract is unchanged). | R12 |
| O-18 | The spec says the plan stage re-measures with a build on macOS and Linux; the coordinator asked for no build in this stage. | **Deferred to Phase 0** (this plan's figures come from `nm` over the main checkout's macOS build of `4bfaebb6`); Linux figures are measured at Phase 0. | research |
| O-19 | Names: header `RSLCompile.h`/`.hpp`, C prefix `orRslc`/`OrRslc`/`OR_RSLC_`, namespace `openrender::rslc`, parser prefix `rslc`, labels `rslcompile`/`rslcompile-package`, test directory `tests/rslcompile/`. | Confirm, or give other names before tasks. | R2 |
| O-22 (approved) | The key names of `oshader --diagnostics=json` (O-5 says only "one JSON object per record"). | Candidate: one object per line with `severity`, `category`, `source`, `line`, `column`, `message`, UTF-8, `\"`/`\\`/control characters escaped. Approved by the maintainer as proposed. | O-5, oshader-cli |
| O-23 (approved) | The text of the refusal when `-std=rsl2` is forced on a source detected as RSL 1 (FR-014; quickstart expects `oshader -std=rsl2 shaders/plastic.sl` to be refused, exit 3). | Candidate: `<file>(1) Error: RSL 2.0 not supported by this library version: the language level was forced to RSL 2.0` (category `language`, `OR_STATUS_UNSUPPORTED`). Approved by the maintainer as proposed; applied only when the preprocessor reported no error. | FR-014, R16 |
| O-24 (approved) | RISpec 3.2 B.4: inside a skipped group only the conditional directives are processed. `pp1.c` guards the identifier branch of "Invalid directive" with `Ifstate` but not the `else if (t != '\n')` branch (`#` followed by a non-identifier such as `# 5`, about line 445), so under FR-032 a skipped `# 5` would now fail a compile that ANSI C accepts. | **Guard that branch with `Ifstate == IFTRUE`**; it changes text only inside skipped groups. Fixtures: `#if 0 / #error x / #include "nosuch.h" / #foo / # 5 / #endif` compiles (exit 0, an object, no diagnostic). | FR-032, R22 |
| O-20 | The stored-diagnostics cap: 1,000 by default (the callback always sees every record)? | **Yes.** | R9 |
| **O-21 (approved)** | **RISpec 3.2 conflict (Appendix B.4).** "Shading Language compilers will respect ANSI C preprocessor directives ... The behaviors of these preprocessor directives should be identical to that expected from an ANSI C compiler." An ANSI C implementation does not translate a unit whose `#include` names a file it cannot open (the directive must be replaced by the file's contents; GCC and Clang stop with a fatal error) nor, from C99 on (ISO/IEC 9899:1999 §4¶4), a unit containing an active `#error` (C89 §3.8.5 required only a diagnostic; every current compiler fails it in every mode). Today the preprocessor reports both as `Error:`, counts them, and the compile goes on: if the parser succeeds, the object is written and `oshader` exits 0. O-16 kept that. Conform, or keep? | **Conform.** Every `Error:` the preprocessor reports (`#error`, an unopenable `#include`, an invalid directive, an unterminated `#if`, an invalid macro or redefinition, ...) fails the compile: preprocessing and parsing still run to the end so every diagnostic line is printed exactly as today (except inside skipped groups, O-24), but no object is written, the status is `OR_STATUS_ERROR`, the new accessor `orRslcResultPreprocessErrors()` is non-zero, and `oshader` exits **2** (its existing, so far unreachable `ERR_PREPROCESS`, "Error in preprocessing"). Warnings never fail. Consequences: (1) two `Oshader_Transcript` cases (a missing `#include`, a `#error`) change exit status and lose their `... compiled` line and output file: the transcript reference records them as deliberate changes in two reviewed tasks, one per platform (2a macOS, 2b Linux); (2) Phase 0 checks that no shipped or test shader reports a preprocessor error today (a grep of the shader build's output; the byte guards would also catch it, since such a shader would stop compiling); a hit is reported before Phase 2 changes the behaviour; (3) the bug the coordinator files for O-16 is then fixed by 043 (its `Closes #NN` belongs in the merge message), or kept separate if the maintainer prefers. Sub-question: GCC stops at an unopenable `#include` instead of continuing; the recommendation continues (identical diagnostic text, simpler), stopping is the alternative. Alternative to the whole item: keep today's behaviour (O-16) and record the deviation from B.4 in the guide. | spec FR-019, US2.3, data-model, oshader-cli |

## RISpec 3.2 conformance

Reviewed against `docs/references/RISpec3_2.md` (the maintainer's constraint of 2026-11-23: where the standard defines the
behaviour, follow it). RISpec 3.2 specifies the Shading Language (chapters 11 to 15, Appendix B) and the RenderMan Interface; it
says almost nothing about the compiler as a program, nothing about compiled object files beyond their existence, and nothing about
a compiler library.

| Decision | RISpec 3.2 | Verdict |
|---|---|---|
| Preprocessing is part of the compile (FR-011, R7) | B.4: "Shading Language compilers will respect ANSI C preprocessor directives, including: `#define` (object and function-like), `#undef`, `#include "filename"`, `#include <filename>`, `#if`, `#ifdef`, `#ifndef`, `#else`, `#endif`, `#line constant identifier`, `#pragma`"; their behaviour "should be identical to that expected from an ANSI C compiler" | conforms (unchanged preprocessor, same directives) |
| An unopenable `#include` fails the compile, diagnostics unchanged, `oshader` exit 2 (O-21, FR-032) | B.4 names `#include "filename"` and `#include <filename>` and asks for behaviour "identical to that expected from an ANSI C compiler"; ANSI C (C89 §3.8.2): the directive is replaced by the entire contents of the named file, so a file that cannot be opened cannot be translated | conforms (O-16's "keep" conflicted; O-21 replaced it). Carrying on after the error rather than stopping (as GCC does) is the implementation's choice: the translation still fails |
| `#error` fails the compile, diagnostics unchanged, `oshader` exit 2 (O-21, FR-032) | B.4's directive list does **not** name `#error` ("including" a list without it); the requirement rests on "identical to that expected from an ANSI C compiler" plus ISO/IEC 9899:1999 §4¶4 ("shall not successfully translate a preprocessing translation unit containing a #error preprocessing directive unless it is part of a group skipped by conditional inclusion"); C89 §3.8.5 required only a diagnostic, but every current compiler fails the translation | conforms (on that reading) |
| The other preprocessor errors (an invalid directive, an unterminated `#if`, an invalid macro or redefinition) fail the compile too; warnings never do (O-21) | B.4 by reference to ANSI C: these are syntax or constraint violations that require a diagnostic; an implementation may refuse to translate | conforms |
| Inside a skipped group only the conditional directives are processed (O-24) | B.4 by reference to ANSI C | conforms after the guard (`pp1.c`'s non-identifier `#` branch under `Ifstate == IFTRUE`) |
| Include search order: the including file's directory for `"file"`, then the caller's list; `<file>` the list only (R11) | B.4 by reference to ANSI C: the places searched are implementation-defined | conforms |
| `/usr/include` and `PPINC` move from the library to `oshader` (O-8) | implementation-defined (as above) | conforms; `oshader`'s search is unchanged |
| `OPENRENDER` predefined, `__DATE__`/`__TIME__` kept (R11) | ANSI C predefines `__DATE__`, `__TIME__`, `__FILE__`, `__LINE__`; an implementation may predefine others | conforms |
| `#line N "file"` drives the diagnostics' source name and line (R9) | B.4 lists `#line constant identifier` | conforms (unchanged) |
| An unknown `#pragma` reaches the lexer, which warns and skips it (unchanged) | B.4 lists `#pragma token-string`; ANSI C: implementation-defined, an unrecognised pragma is ignored | conforms (a warning is a permitted diagnostic) |
| The object is named after the shader's declared name, `<name>.rslo`/`.slo` (`oshader`, unchanged) | Section 10 (Relationship to the RenderMan Interface): the source "is then compiled using the Shading Language compiler to create an object file ... placed in a standard place"; a RenderMan Interface call looks the shader up "by name in the table of available shaders"; 4.2.4 `RiSurface`: "shadername is the name of a surface shader" | conforms; file names and extensions are not defined |
| The compiler takes no shader search path; the renderer finds objects through `Option "searchpath" "shader"` (unchanged) | 4.1.4, Table 4.5 "Typical implementation-specific options": `"searchpath" "shader"`, "List of directories to search for shaders" | conforms; the option is the renderer's and is not 043's |
| The shadeop search directories (`shadeopDirs`; `oshader`: each `-I` then `.`) | not defined (shader DSO operands are not in RISpec 3.2; `"searchpath" "procedural"` covers `RiProcedural` DSOs only) | not defined |
| `.rslo` and `.slo` formats and their versions unchanged (FR-031) | not defined ("an object file") | not defined |
| RSL 2.0 detection and refusal; the four constructs (O-6) | B.1's grammar has no `struct`, `class`, `public`/`private`; 11.6: "Local variable arrays must be of fixed, predeclared (compile-time) lengths, though arrays can be of indeterminate length for shader instance variable and function formal parameter declarations" | conforms: every construct refused is outside RISpec 3.2; indeterminate-length **shader instance variables and function formals are RSL 1** and must not be flagged (a near-miss fixture for each, `Compiler_Detection`) |
| `-std=` and the language-level option (O-7) | not defined | not defined |
| Shader types compiled (surface, light, displacement, volume, imager; also transformation and generic) | B.1 lists light, surface, volume, displacement, imager | unchanged by 043 (the two extra types predate it) |
| Diagnostics as records, their text, categories and cap (R9, O-20) | not defined for the compiler (`RiErrorHandler` and the `RIE_*` codes, 4.x and C.1, cover RenderMan Interface calls only) | not defined |
| `oshader` options, help text and exit codes (O-3, O-4, O-5) | not defined (no compiler command line in RISpec 3.2) | not defined |
| The C API, its version 1.0.0, the C++ wrapper, sessions, the lock, the metadata (R13 to R15, O-11, O-14, O-17) | not defined | not defined |
| Library and target names, install layouts, package, static archive contents (O-1, O-2, O-13, O-19) | not defined | not defined |
| Concurrency (FR-020) | not defined | not defined |

## Risks

| Risk | Impact | Mitigation |
|---|---|---|
| Hidden visibility on Linux breaks a white-box test or a symbol the shared library needs across its own objects | link failures on Linux only | `libRSLCompile_internal` for white-box tests; the Linux version-script fallback (R4); Linux validation of Phase 1 before Phase 2 starts |
| The export list lands before `oshader` is rewritten | `oshader` stops linking; no shipped shaders, renders or byte guards | `oshader` on `libRSLCompile_internal` from Phase 1 to Phase 4 (phase text); the alternative order (export list in Phase 4) is equivalent |
| `Compiler_PackageConsumer`: a DESTDIR install keeps the real prefix in install names and RPATHs, so the launched consumer could load the stale deploy tree's libraries; the `Static` half needs TIFF/PNG/OpenEXR found by the consumer (#141) | a green test that ran the wrong libraries; a static configure that fails on macOS | the runner sets `DYLD_LIBRARY_PATH`/`LD_LIBRARY_PATH` to the DESTDIR library directory and asserts the loaded images' paths (`DYLD_PRINT_LIBRARIES`/`LD_DEBUG=libs` or `otool -L`/`ldd` plus the variable); it forwards the main build's vcpkg toolchain lines to the consumer as `run_package_test.cmake` does |
| `Oshader_Transcript` in a no-JIT tree (its corpus has a `--jit` case captured on a JIT build) | the no-JIT check goes red | the `--jit` invocation's expected output is selected by the build's capability (a JIT and a no-JIT variant of that one case, both captured at Phase 0) |
| A `longjmp` out of the preprocessor leaks or leaves state; an exception through `rslcparse` leaks Bison's stack | memory growth after failures; a later compile sees stale state | `ppReset()` and `rslclex_destroy()` after every compile; `Compiler_OrderIndependence` with a failing compile in the middle; `Compiler_RepeatMemory` measures the successful path and `Compiler_RepeatMemoryFailing` the failure path (a parse-error source and a `#error` source, 1,000 compiles each) |
| `#200`'s `llvmEmitter.cpp` edit conflicts with the record conversion | merge work; a new stderr print slips through | all `llvmEmitter.cpp` edits in Phase 3; `Compiler_NoExitGrep` catches any new print |
| Two LLVM copies in one ELF process (`libRSLCompile` + `libRSLRuntime`) still interpose if a symbol escapes the export list | load-time abort (`cl::opt` registered twice) | `Compiler_SymbolTable` (the shared library exports only `orRslc*`); `Link_CompilerCoLink` runs on Linux |
| Metadata drift between the compiler's typed-default parse and the inspection reader | SC-005 fails on a shader | `Compiler_MetadataEqualsReader` over 137 x 2; the same `sscanf("%f")` |
| RSL 2.0 detection false positive on a user's RSL 1 shader | a different error message, same exit 3 | patterns key only on syntax RSL 1 cannot parse; the 137-shader corpus and near-miss fixtures; `-std=rsl1` forces the RSL 1 front end |
| LLVM-internal fatal errors still end the process | an embedder dies on an LLVM out-of-memory or an internal assertion | documented in the header, the guide and FR-019; IR verification failures are values; `Compiler_OutOfMemory` covers the library's own allocations |
| The once-per-process notices of the shadeop scan (R10) make a second compile's diagnostics differ from the first | "a compile is a function of its inputs" holds for the object and the compiler's own records only | documented; the tests compare objects and compiler records |
| The help-text reference change (O-4) and the two FR-032 transcript cases are read as widened references | review friction | one reviewed task each (`oshader_help.txt`; the transcript on macOS; the transcript on Linux), alone, with the diff in validation.md |
| A shipped or test shader reports a preprocessor error today (FR-032 would stop it compiling) | shaders missing from the build, byte guards red | Phase 0 counts them (expected 0) and reports a non-zero count before Phase 2 changes the behaviour |
| Disk: an FHS second tree (about 1.2 GB) plus `build-nojit` (about 0.5 GB) beside the worktree's tree (about 0.9 GB) | 8.4 GB free is enough, not plentiful | opt-in, one at a time, work directories removed after a pass |
| Spec 035 edits `src/libshader/tests/CMakeLists.txt` | textual merge conflict | whoever merges second resolves; 043's edits there are target renames only |

## Complexity Tracking

No constitution violation. Two additions are listed because they enlarge Infra's API:

| Addition | Why needed | Simpler alternative rejected because |
|---|---|---|
| `installThreadDiagnosticSink` (libRIBCommon) | FR-017: the shadeop scan reports through the process sink during a compile | swapping the process sink steals other threads' messages; leaving it is a documented FR-017 exception (O-10 lets the maintainer choose that) |
| a quiet `checkPluginVersion` overload (libRIBCommon) | FR-007 (one version routine) and FR-017 (no print) | an inline MAJOR compare is a second check (forbidden); the existing entries print and cache |

## Extension hooks

`before_plan` (optional, `speckit.git.commit`) and `after_plan` (optional, `speckit.git.commit`) were not run: the agent rules
forbid commits. The maintainer commits.
