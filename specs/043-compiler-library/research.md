# Research: Shader Compiler Library (spec 043)

**Date**: 2026-11-23 | **Spec**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md)

Method. Static reading of the worktree at `b9dec4e5` (no build tree exists in the worktree). Symbol-table figures come
from `nm` over the main checkout's build of master `4bfaebb6` (`/Users/.../openrender/build`, macOS, JIT on); master
moved only by the #199/#198 bug fixes since `b9dec4e5`, neither of which touches `src/libshader/compiler` or `src/oshader`.
The spec's "plan stage re-measures with a build on macOS and on Linux" is deferred to implement Phase 0 (the
coordinator asked for no build in the plan stage): see plan.md, open item O-18.

Each entry: **Decision**, **Rationale**, **Alternatives considered**. Entries marked **(ASK)** were recommendations that
need the maintainer's answer; they are repeated as open items in plan.md. Decision IDs of
`DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` are cited as D-numbers.

---

## Measured starting point (additions to the spec's)

| Fact | Evidence |
|---|---|
| The shared `libshader_compiler.1.dylib` exports 10,438 global symbols; 9,810 of them are also exported by `libRSLRuntime` and 6,429 by `libRSLInfo`. Apart from the 37 `rslo*` parser globals, the overlap is LLVM (each library embeds its LLVM components statically and exports them all) and the logging globals (`_log_init_done`, ...). | `nm -gU`, comm |
| The static `libshader_compiler.a` defines 837 globals; 38 collide with `libRSLRuntime`'s exports: the 37 `rslo*` globals and `_log_init_done` (plus the weak `std::piecewise_construct`). It holds `llvmEmitter.o` but carries no LLVM link interface, so a static JIT consumer today gets undefined LLVM symbols. | `nm -gU`, `src/libshader/compiler/CMakeLists.txt:155-160` |
| `CScriptContext::fatal()` ends in `exit(-1)`, so `oshader` exits **255** on a fatal compile error, not 3. | `rslo.cpp:1773-1786` |
| The preprocessor's `fatal()` ends in `exit(TRUE)`: `oshader missing.sl` exits **1** with `FATAL: Failed to open input filemissing.sl` (no space), and that text is pinned by `src/libshader/tests/reference/macos/oshader_help.txt`, which `Shaders_BytesUnchanged` compares. | `pp7.c:82-85`, the reference |
| `preprocess()` returns TRUE even when it counted errors (`non_fatal`: `#error`, a missing `#include`, an unterminated `#if`); FALSE is unreachable (every failure path calls `fatal()` first). So a missing `#include` or a `#error` today does **not** end the process: it prints, and the compile continues (it usually fails later in the parser). `ERR_PREPROCESS` (2) is never returned. The spec's US2 scenario 3 assumes otherwise. | `pp1.c:156-537`, `oshader.cpp` |
| Hidden inputs of today's compiler: `getenv("OPENRENDER_DUMP_IR")` twice (`rslo.cpp`, `llvmEmitter.cpp`), the preprocessor's `getenv("PPINC")` with the default include directory `/usr/include` (`pp3.c:692`, `pp.h:183`), the logging layer's lazy `orender_log_init()` reading `ORENDER_INSTR_LEVEL`/`ORENDER_INSTR_OUTPUT` (26 `LOG_DEBUG` traces in the preprocessor, `logging.h:118`), `__DATE__`/`__TIME__` (`pp1.c:653`), `tmpfile()` in the JIT path (`rslo.cpp:1531`). | grep |
| Process output of today's compiler: stderr from `CScriptContext::error/warning/fatal`, the preprocessor's `prmsg`/`fatal`/bad-option lines, 13 `llvmEmitter:` lines (14 on master since #200) and the `[IR]` pass trace; stdout from `printDefine` (`-ri`), the preprocessor's `#message` (`%s(%u): MESSAGE: %s`) and its verbose lines (off: `oshader` passes the `-v` toggle). At least four line formats. | grep |
| The preprocessor reads files with `open()`/`read()` (`PP_SYSIO`), not `FILE *`; the parser reads a `FILE *` (`rsloin`); the `.rslo` emitter writes a `FILE *`; `emitLLVMBitcode` writes a path through `llvm::raw_fd_ostream`. The `.slo` module identifier is the shader name, and no emitter writes `sourceFile` or `defFileName`: no path reaches either object format. | `pp3.c:586`, `rslo.y:2827`, `rslo.cpp:1507`, `llvmEmitter.cpp:3580` |
| `--jit` without `-o` writes only `<shader>.slo` (the `.rslo` header goes to an anonymous `tmpfile()`). | `rslo.cpp:1525-1540` |
| The DSO search path `oshader` gives the compiler is `.` with each `-I` directory prepended (last `-I` first), separate from the preprocessor's include order (first `-I` first). | `oshader.cpp` |
| Ten test executables in `src/libshader/tests/CMakeLists.txt` link `libshader_compiler` and call its internals (`CScriptContext`, `emitLLVMBitcode`, the IR passes, `kOpcodeParamTable`, `kAllFunctionMnemonics`). | lines 7-18, 61-76, 169-184, 211-226, 249-264, 284-299, 317-343, 359-374, 402-410, 514-533 |
| The `.rslo` inspection reader converts a default number with `sscanf("%f")` (`runtime/rslo.l:46-47`); the `.rslo` reader leaves `usedParameters` at -1 and `formatVersion` empty, the `.slo` reader fills both and `defaultText` (no typed defaults). | `metadata/*.cpp` |
| Spec 035 (`035-closure-tree-bsdf`, planning) states the compiler, the interpreter and the JIT are not touched and no `.sl`/`.rslo`/`.slo` byte changes (its FR-027, A3). | its spec.md |

---

## R1. Library layout: one OBJECT set, three archives

**Decision.** `src/libshader/compiler/` builds:

- `libRSLCompile_obj` (OBJECT): today's compiler sources plus the new API implementation (`api/*.cpp`), compiled with
  hidden visibility on Linux (both `CXX_VISIBILITY_PRESET` and `C_VISIBILITY_PRESET hidden`: `pp_all.c` is C).
- `libRSLCompile` (SHARED, `OUTPUT_NAME RSLCompile`, SOVERSION `OPENRENDER_COMPAT_SOVERSION`): the objects plus LLVM,
  exporting only the C API (R4).
- `libRSLCompile_static` (STATIC, `OUTPUT_NAME RSLCompile`): see R5 for its contents (approved, O-1).
- `libRSLCompile_internal` (STATIC, not installed, not exported): the same objects as the shared library, for the
  white-box tests that call `CScriptContext`, the passes and `emitLLVMBitcode` (the ten executables above). It is the
  only target that gives access to internals.

The public headers live in their own directory, `src/libshader/compiler/public/` (`RSLCompile.h`, `RSLCompile.hpp`), which
is the only `BUILD_INTERFACE` include directory `libRSLCompile` and `libRSLCompile_static` export (INSTALL_INTERFACE: the
layout's include directory). The objects keep `src/libshader/include` (for `ShaderMetadata.h`) as a PRIVATE include.

**Rationale.** Matches spec 033's pattern (an OBJECT library feeding shared and static targets, `libRSLInfo`). The export
list (FR-026) makes the shared library useless for white-box tests, so an internal archive is the least invasive way to
keep them. A separate `public/` directory means a consumer of the targets can reach only the public headers (the old
PUBLIC include `src/libshader/include` would have given `oshader` `ShaderMetadata.h` and `RSLShading.h`), and it sits
under `src/libshader/compiler`, which `Compiler_IncludeBoundary` already allows.

**Alternatives.** Tests link the OBJECT library directly (works, but each test then repeats the LLVM link line the
shared library owns); tests keep linking the shared library with internals exported (contradicts FR-026); move the public
headers into `src/libshader/include` (exposes internal headers through the target's include path).

## R2. Names

**Decision.**

| Thing | Name |
|---|---|
| Library | `libRSLCompile` / `libRSLCompile_static` (FR-025), exported `openRender::RSLCompile`, `openRender::RSLCompile_static` |
| Public C header | `RSLCompile.h` (installed flat into the layout include directory, beside `rslo.h`, `orplugin.h`) |
| C++ wrapper | `RSLCompile.hpp` (header-only, the `orplugin.h`/`orplugin.hpp` pairing of spec 037) |
| C symbols | functions `orRslc*`, types `OrRslc*`, constants `OR_RSLC_*` (the `Or*`/`OR_*` house style of spec 037) |
| C++ namespace | `openrender::rslc` |
| Bison/Flex prefix | `rslc` (no symbol of `src/` uses it today) |
| Test labels | `rslcompile` (everyday), `rslcompile-package` (opt-in, builds a second tree) |

Confirmation requested (O-19).

**Rationale.** The header name follows the library name and cannot collide with the loader's installed `rslo.h`
(FR-004); `PluginAbi_InstallList` is extended to enforce uniqueness. `rslc` is short, distinct from `rslo`, `rib`, `if`
and `var` (the other flex prefixes in the tree).

**Alternatives.** `orcompiler.h`; prefix `orc` (reads as an ORC JIT name in an LLVM context); `rslcomp`.

## R3. The parser prefix rename and its byte proof

**Decision.** `flex_file(rslo.l ... rslc)` and `bison_file(rslo.y ... rslc)`, and the grammar sources' own references
(`rslotext`, `rsloin`, `rslorestart`, `rsloparse`, `rsloerror`, `rslolval`, ...) renamed accordingly; the generated files
become `lex.rslc.cpp`/`rslc_generated.cpp`. The `thread_local CScriptContext *rslo` context pointer keeps its name (it
is not a parser symbol and becomes hidden with R4). The rename is its own task, done first in the library phase and
validated alone: build, then `Shaders_BytesUnchanged` and `ShaderCompilerImmutability` must pass unchanged before any
other compiler change.

**The reference for the pre-rename bytes (item 2)**: the guards already pin the master set:
`src/libshader/tests/reference/{macos,linux}/shaders.sha256` (137 `.rslo` + 137 `.slo` + the probes, per platform) and
`tests/shaders/references/*.rslo`. A one-off pre-rename build would be a frozen baseline, which FR-030 rejects (the
acceptance is against the master 043 syncs with, #200 included). **No one-off build is made.**

**Rationale.** A prefix changes symbol names only, never a byte the emitters write; the existing guards, run right after
the rename and before anything else changes, are the proof the spec asks for, on both platforms.

**Alternatives.** `%define api.prefix` in the grammar file (equivalent; the tree uses the CMake macro's
`--name-prefix`/`--prefix` everywhere, so it stays the one mechanism); a captured pre-rename set (rejected above).

## R4. Export mechanism and the symbol-table check (item 1)

**Decision.**

- **macOS**: `LINKER:-exported_symbols_list,src/libshader/compiler/exports.txt` with `_orRslc*` only, plus
  `LINKER:-dead_strip`, as `libRIBImageIO` does (spec 048).
- **Linux**: `CXX_VISIBILITY_PRESET hidden`, `C_VISIBILITY_PRESET hidden`, `VISIBILITY_INLINES_HIDDEN ON` on
  `libRSLCompile_obj`, `LINKER:--exclude-libs,ALL` on `libRSLCompile` (hides the static LLVM archives), and the public
  functions declared `OR_RSLC_API` (= `OR_VISIBLE`, `orplugin.h`).
- The logging globals leave the library: `libshader_compiler_init.cpp` (`LOGGING_IMPLEMENTATION`) is deleted and the 26
  preprocessor `LOG_DEBUG` traces are removed (R11), so neither archive defines `_log_init_done`.
- **`Compiler_SymbolTable`** (label `rslcompile;link`), a `cmake -P` script over `nm`:
  1. shared: every exported (defined, external) symbol of `libRSLCompile` matches `^_?orRslc` (macOS leading
     underscore), and the list is not empty (an unreadable library or an empty `nm` output is a `FATAL_ERROR`, gotcha 43);
  2. static: the strong defined globals of `libRSLCompile.a` intersected with the exported symbols of `libRSLRuntime` and
     of `libRSLInfo` are empty, except a named list of C++ weak/vague-linkage symbols (`std::piecewise_construct`, inline
     template instantiations: `nm` type `W`/`V` on Linux, weak definitions on macOS), which the script reads from `nm`'s
     type column, never from a hand list;
  3. the static archive's strong globals also do not meet the exports of `libRIBCommon` and `libRIBShadeop`, which it links
     (O-2): measured on master, only the weak `std::piecewise_construct` meets `libRIBCommon`, nothing meets `libRIBShadeop`;
  4. a mutation run (`-DMUTATE=...` on a scratch copy of the export list) must fail, recorded in validation.md.

**Rationale.** The 9,810-symbol overlap is not only the parser: LLVM is exported twice. On ELF, two exported LLVM copies
interpose; LLVM's `cl::opt` registry then sees each option registered twice at load time (a known abort,
"Option ... registered more than once"). The export list is what makes `libRSLCompile` + `libRSLRuntime` in one
program safe; the prefix rename is what makes the static archive safe.

**Alternatives.** A Linux version script (`--version-script`, `global: orRslc*; local: *;`) mirroring `exports.txt`
exactly (equivalent and arguably simpler; the spec names the ImageIO mechanism, so it is kept, and the version script is
noted as the fallback if hidden visibility breaks a test); hiding with visibility only (does not hide the LLVM archives).

## R5. The static archive and LLVM (approved, O-1)

**Decision (recommended).** `libRSLCompile_static` is **`.rslo` only**: it leaves out `llvmEmitter.cpp` and
`builtinTables.cpp` and compiles the API's format dispatch (`api/formats.cpp`) a second time with
`RSLCOMPILE_WITH_SLO=0`, so `orRslcCapabilities` reports no `slo` and a `.slo` request answers `OR_STATUS_UNSUPPORTED`
naming the format. The shared library has `RSLCOMPILE_WITH_SLO=1` when `OPENRENDER_HAVE_LLVM`. (`OPENRENDER_HAVE_LLVM`
lives in the global `config.h`, but no compiler source except `llvmEmitter.cpp` tests it, so a per-target definition on
one file is enough.)

**Rationale.** It is the precedent of `libRSLInfo_static` (spec 033: "the `.rslo` half: no LLVM, a `.slo` request answers
Unsupported"). A static LLVM in a consumer that also loads `libRSLRuntime` (which exports its LLVM) would interpose on ELF
(R4). It satisfies US3 scenario 2's first branch ("a no-LLVM install reports the `.slo` format as unavailable") for every
static install, and the consumer never has to find LLVM.

**Alternatives.** (b) the static archive keeps the emitter and the package's `Static` component does
`find_package(LLVM)` and adds the component libraries to `RSLCompile_static`'s interface (the "or says exactly what to
find" branch). Costs: the consumer needs the same LLVM development files (vcpkg's static LLVM, hundreds of MB); a
self-contained install ships none, so `Static` would be unavailable there; the interposition risk above. FR-027's text
("and LLVM when the install has the JIT") reads as (b); the recommendation changes that sentence, hence the question.

## R6. The static archive's infrastructure (approved, O-2)

**Decision (recommended).** `libRSLCompile_static` links the **shared** `openrendercommon` and `openrendershadeop`, as
`ribRender_static` does (gotcha 22, `INSTALL_ARTIFACTS.md` line 89).

**Rationale.** A program that links the static compiler and the shared runtime (FR-026's case) would otherwise hold two
copies of libRIBCommon's state (sink, arena, tokens): `Common_StateOwnership`'s rule. Today's
`libshader_compiler_static` links the static ones; the change is documented in `INSTALL_ARTIFACTS.md`.

**Alternatives.** Keep the static ones (a fully static standalone tool needs no shared library at run time; a mixed
program gets two copies, harmless for the compiler only if the thread-local capture of R10 lives in the copy the shadeop
code reports to, which a mixed link cannot guarantee).

## R7. In-memory input and output, and no partial output (FR-010, FR-011)

**Decision.**

- **Compatibility**: `CScriptContext::compile(FILE *, char *)` and `generateCode(const char *)` stay as thin internal wrappers over the new stream entry points (`compile(FILE *)` without output-name logic, `generateCode(FILE *)`), so no existing caller changes.
- **Input**: the preprocessor's file stack gets a memory-backed entry: `struct file` gains a buffer pointer, length and
  position, and the one read routine (`PP_SYSIO` `read()`) reads from it when set. A path input keeps `open()`. Includes
  are always read from the file system.
- **Preprocessed text**: the preprocessor's `Output` is an `open_memstream` stream; the parser reads it through
  `fmemopen` (`rslcrestart(in)` as today); a zero-length buffer goes through a dedicated empty stream (macOS and older
  glibc refuse `fmemopen` of size 0).
- **Output**: the `.rslo` emitters write to an `open_memstream` stream (same `fprintf` calls, same bytes); the `.slo`
  emitter gets a buffer entry, `emitLLVMBitcodeToBuffer`, writing through `llvm::raw_svector_ostream` (the same
  `WriteBitcodeToFile`). A file output is written **after** the object is complete and the status is OK: the bytes go to
  `<path>.tmp-<pid>-<n>` in the same directory and are renamed over `<path>`; any failure removes the temporary. The JIT
  path's `tmpfile()` becomes a discarded memory stream.
- `open_memstream`/`fmemopen` are POSIX 2008: available on macOS since 10.13 (the floor is 13.3) and in glibc.

**Rationale.** The emitters keep their `FILE *` code paths, so the bytes cannot change; there is no temporary file on any
path (FR-011's first option), and a failed compile never leaves a partial or stale output (edge case).

**Alternatives.** Feed the parser with `rslc_scan_bytes` (changes flex's buffer path; `fmemopen` keeps `rslcrestart`'s
reset); write the input to a temporary file in a caller-named directory (FR-011's second option, more failure modes);
rewrite the emitters on a sink abstraction (a larger diff for the same bytes).

## R8. Failure is a value (FR-019)

**Decision.**

- `CScriptContext::fatal()` throws a private `CCompileAbort` after recording its diagnostic; the API's compile entry
  catches it. The parser is compiled as C++, so the throw unwinds through `rslcparse`; after every compile, success or
  not, the lexer is reset with `rslclex_destroy()` (the precedent of gotcha 20) and the next compile starts with
  `rslcrestart`.
- The flex skeleton's fatal path is overridden: `rslo.l` defines `YY_FATAL_ERROR(msg)` to record a diagnostic (category `internal`) and throw `CCompileAbort`, and sets `yyin` and `yyout` explicitly (`yyout` a discarded stream), so the generated lexer never prints or exits; the Bison skeleton's `YYABORT`/out-of-memory paths already return to `rslcparse`'s caller. The preprocessor (C) arms a `jmp_buf' in a wrapper around `preprocess()`; its `fatal()`, `usage()` and
  `out_of_memory()` `longjmp` there; a new `ppReset()` closes every open descriptor, frees the file stack, the macro
  table and the include path list, and is called after every preprocess, success or not. The dead `exit()` after
  `return TRUE` in `pp1.c` is deleted.
- Every C entry point is `noexcept` in effect: a `try { ... } catch (const std::bad_alloc &) { OUT_OF_MEMORY }
  catch (...) { ERROR + an internal diagnostic }` wrapper.
- `Compiler_NoExitGrep` (label `rslcompile;architecture`; the generated flex and bison skeleton keeps text the test cannot remove, so the test carries a text-matched allow-list: `tests/rslcompile/noexit_allowlist.txt` holds `<file-glob> | <regex>` entries, matched on text and never on line numbers (a Homebrew and an Ubuntu generator print the skeleton differently). Initial entries: for `lex.rslc.cpp`, `yyin = stdin;`, `yyout = stdout;`, the skeleton's `fprintf( stderr, "%s\n", msg )` line and its `exit( YY_EXIT_FAILURE )` line; for `rslc_generated.cpp`, `YYFPRINTF (stderr`, `YYDPRINTF ((stderr` and `yy_symbol_print (stderr` (the compiled-out `YYDEBUG` code); for `api/diagnostics.cpp`, the legacy helper's own lines (a regex of its function). An entry may be marked `optional`. An entry is stale, and fails the test, only when its file exists and the entry matches nothing on the platform being run; every other hit fails): these word-boundary regexes, applied after comments and string literals are stripped, match nothing in the library sources (the generated parser and lexer included; `assert` is not counted and is documented: Release builds define `NDEBUG`): `\b(exit|_exit|abort|quick_exit)\s*\(`, `\b(stdin|stdout|stderr)\b`, `\b(printf|vprintf|puts|putchar|perror|fputs|fputc|putc)\s*\(`, `std::(cout|cerr|clog)\b`, `llvm::(errs|outs|dbgs)\s*\(`; no write to stdout or stderr outside the legacy text-rendering helper in `api/diagnostics.cpp`. That helper is internal and unexported, and only the internal default sink calls it. `oshader` prints each record's `text` itself, from its own callback. Each pattern gets a mutation run (a scratch file with one violation per pattern, plus one `fprintf(out, ...)` that must not be reported). Mutation run required.
- **Out-of-memory injection** (`Compiler_OutOfMemory`): for allocation n = 1, 2, ..., N the test fails the n-th allocation (a replaced global `operator new` for the C++ part; a test hook of `libRSLCompile_internal`'s preprocessor allocator wrapper for the C part, whose `out_of_memory()` `longjmp`s); every outcome is `OR_STATUS_OUT_OF_MEMORY` (or `ERROR` with an internal record) or an OK result with the fresh-process bytes, never a crash or a hang, and the next compile in the same session succeeds.
- **Known limit, documented**: an LLVM-internal fatal error (`report_fatal_error`, an allocation failure inside LLVM)
  still ends the process; LLVM is built without exceptions, so a handler cannot unwind through it. IR verification
  failure is already a returned `false` and becomes a diagnostic.

**Rationale.** C++ exceptions in the C++ part and `setjmp`/`longjmp` in the C part are the native mechanisms of each;
`longjmp` through C++ frames with destructors would be undefined behaviour, and throwing through C frames compiled
without unwind tables is not portable.

**Alternatives.** Compile `pp_all.c` with `-fexceptions` and throw through it (portable only with unwind tables
everywhere); return codes threaded through 13 + 3 call sites and the grammar actions (large diff, every caller of
`fatal()` assumes it does not return).

## R9. Diagnostics: records that carry today's text (FR-017, FR-018)

**Decision.** Every message becomes a record created where the message is formatted today:
`{severity, category, stream, sourceName, line, column, message, text}` where `text` is **exactly** today's line without
its newline (the four formats are not rebuilt from fields), and `stream` says where `oshader` prints it (`stderr` for
errors, warnings and `FATAL:` lines; `stdout` for `-ri` resolution lines, `#message` and the verbose preprocessor
lines). The fields are filled from what the site knows (`sourceFile`, `lineNo`; the preprocessor's `f_name`, `LLine`;
column 0 everywhere today). Categories: `io`, `preprocess`, `syntax`, `semantic`, `emit`, `usage`, `internal` (FR-017),
plus `resolution` (`-ri`) and `message` (`#message`) and `language` (the RSL 2.0 refusal).

- Delivery: an optional callback, called on the compiling thread as each record is made (so `oshader` prints in today's
  order), and a stored list in the result, capped (default 1,000 records, an option; the callback still sees every
  record; the dropped count is in the result).
- Formatting uses a growing buffer (`vsnprintf` twice): no 1 KiB truncation. Lines under 1 KiB are byte-identical; a
  longer line, which today is cut at 1,023 bytes (possibly inside a UTF-8 sequence), is now whole (documented).
- `-nw`, `-ne` and `-ri` stay display filters of the CLI: the library records every warning and error and counts them
  exactly as `CScriptContext::error/warning` do today (the count is taken before the suppression test). `-ri` maps to
  the option flag `OR_RSLC_FLAG_RESOLUTION_INFO`, because resolution records are only made when asked for (today's
  `COMPILER_SUPPRESS_DEFINITIONS` default).
- `orRslcFormatDiagnostic` returns `text`; `oshader` writes `text` + `\n` to the record's stream.
- `--diagnostics=json` (approved, O-5): an `oshader` option printing one JSON object per record on stderr instead of `text`.

**Rationale.** Carrying the legacy text is the only way to keep `oshader`'s stderr and stdout byte-identical across four
message formats (and the pinned `FATAL: Failed to open input filemissing_file.sl`) without re-deriving each.

**Alternatives.** Render the text from the structured fields (would have to reproduce four formats and their quirks);
store no text and let `oshader` format (same problem, moved).

## R10. Messages raised by the shared libraries during a compile (approved, O-10)

**Decision (recommended).** `libRIBCommon` gains a **thread-local** diagnostic override:
`CDiagnosticSink *installThreadDiagnosticSink(CDiagnosticSink *)` (returns the previous one; consulted before the
process sink by `error`/`warning`/`info`). The compile installs a capturing sink for its duration on its own thread, so the
shadeop scan's messages (`libRIBShadeop`: "Failed to load DSO", "shadeop ...: ... not found", and `checkPluginVersion`'s
module verdicts) become records with category `io`, and their `text` is what `diagnosticsPrintDefault` would have
printed, on the stream it would have used (error: stderr, warning: stdout). Other threads, and a renderer in the same
process, are unaffected.

**Rationale.** FR-017 forbids the library to write to stdout or stderr; these messages are raised by Infra and Shader DSO
Operands code the compiler calls, through a process-wide sink the compiler must not replace (a host renderer installs
its own). A thread-local override is additive, Infra-owned (Shading may depend on Infra) and invisible when unused.

**Alternatives.** Leave them on the process sink and document them as the one exception (smallest change; FR-017 then
does not hold for DSO messages); swap the process sink during a compile (steals other threads' messages).

Note: the shadeop scan reports a module once per process (`reportUnresolvedExec`'s set, the verdict cache); a second
compile does not repeat the message. The edge case "a compile is a function of its inputs" therefore holds for the object
and for the compiler's own diagnostics, not for these once-per-process notices (documented).

## R11. Hidden inputs leave the library (FR-012, FR-013)

**Decision.**

| Input | Becomes |
|---|---|
| `getenv("OPENRENDER_DUMP_IR")` (2 sites) | the option flag `OR_RSLC_FLAG_DUMP_IR`; the dump and the `[IR]` lines are records (category `internal`, severity info, stream stderr). `oshader` sets the flag when its environment has the variable, so its output is unchanged. |
| `getenv("PPINC")` and the default include directory `/usr/include` | (approved, O-8) the library's search path is exactly the caller's include list; `oshader` appends `PPINC`'s entries, or `/usr/include` when it is unset, after the `-I`/`SHADERS_INCLUDE` entries, reproducing today's order. |
| 26 preprocessor `LOG_DEBUG` traces, `orender_log_init`, `libshader_compiler_init.cpp` | removed (approved, O-9): developer traces of include opening, visible only with `ORENDER_INSTR_LEVEL=debug` (macOS: the library's own logging copy; Linux: also through `oshader -d debug`, by ELF interposition). |
| `__DATE__`, `__TIME__` | kept (standard predefined macros): a source that uses them is not a function of its inputs; no shipped shader does (documented). |
| `tmpfile()` (JIT path) | a discarded memory stream (R7) |
| the working directory | used only to resolve a relative path the caller gave, and a quoted `#include` of a memory input whose logical name has no directory part (the preprocessor looks in the including file's directory; for such a name that is the working directory). Documented in the header. |

**Rationale.** FR-012 and FR-013 forbid environment and process-global options in the library; every replacement keeps
`oshader`'s observable behaviour.

**Alternatives.** Keep `PPINC` and `/usr/include` inside the library (violates FR-012 for `PPINC`; `/usr/include` alone
could stay as a documented built-in default, at the price of the library depending on the host's file system layout).

## R12. Concurrency (FR-020, item 4)

**Decision.** One process-wide `std::mutex`, a function-local static inside `libRSLCompile` (in `api/compileLock.cpp`,
hidden; one per image, so the shared library and the static archive each have one, which is correct because each has
its own parser and preprocessor globals). It is held from the start of preprocessing to the end of IR construction and
the `.rslo` emission, i.e. while any `CScriptContext`, flex or preprocessor global is live. The `.slo` bitcode emission
from the retained `IRModule` (its own `LLVMContext`) and the file write run outside the lock. The diagnostics callback
may run while the lock is held: calling `orRslcCompile` or `orRslcDetectLanguage` from inside it returns
`OR_STATUS_BAD_ARGUMENT` (a `thread_local` re-entry flag), never deadlocks. A session is not shared between threads without
the caller's lock (documented); independent sessions may compile at once and give results identical to serial ones
(`Compiler_Concurrency`: 4 threads x the 137 shaders, both formats, compared with the serial bytes).

**Rationale.** The contract of the clarify session; the narrowest lock that covers every non-re-entrant global.

**Alternatives.** Hold the lock for the whole compile (simpler, serialises LLVM emission too; the fallback if the
concurrency test shows any shared state in the emitter); per-session locks (do not protect the globals).

## R13. Session, options and results (FR-006, FR-010, FR-013)

**Decision.** See [contracts/c-api.md](contracts/c-api.md). In short: an opaque `OrRslcSession` created from a
`structSize`-led descriptor (caller's API version, default options, callback); per-compile options (`NULL` = the
session's) in a growing `OrRslcOptions` struct (include directories, defines, shadeop directories, language level,
format, flags, diagnostic cap, a reserved include-provider slot for FR-013's seam); an input descriptor (path or
memory + logical name) and an output descriptor (memory or path); an opaque `OrRslcResult` read through accessors and
released with `orRslcResultRelease`. Whoever allocates frees: every pointer a result hands out is valid until that release.

**Rationale.** Opaque results with accessors can grow within MAJOR 1 without a layout promise; `structSize`-led
in-structs follow spec 037.

**Alternatives.** A result struct filled by the library (fixes the layout; growth then needs `structSize` negotiation in
both directions); options only at session level (an editor varying defines per compile would need one session per
variant).

## R14. Version check (FR-007; approved, O-11)

**Decision (recommended).** `orRslcSessionCreate` passes the descriptor's `apiVersion` (the caller's `OR_RSLC_API_VERSION`) to
the one version routine. `src/common/pluginAbi.{h,cpp}` gains a **quiet overload of `checkPluginVersion`**,
`SPluginVersionVerdict checkPluginVersion(const SPluginFamily &, uint32_t declaredVersion, EPluginReport::Quiet)` (verdict
only: no diagnostic, no cache), sharing the existing `computeVerdict` code; the existing entries keep their behaviour. The
family is `{"rslcompile", "orRslcApiVersion", OR_RSLC_API_VERSION, {1.0.0}, 1, false}` (`warnWhenUnversioned` is false: `apiVersion == 0` returns `OR_STATUS_BAD_ARGUMENT`). A `Reject` returns
`OR_STATUS_VERSION` and gives the callback (if any) an error record naming both versions; `AcceptNewerMinor` (caller built
against a newer MINOR) proceeds with one warning record. `PluginAbi_SingleCheckRoutine` lists `libRSLCompile` as a REFERENCER
(it must reference, not define, the routine), moving it out of OTHERS.

**Rationale.** FR-007 names `checkPluginVersion` as the deciding routine, "extended only if a family needs it"; the existing
entries print through the process sink and cache per process, both against FR-017. An overload keeps one routine name.

**Alternatives.** A separately named `evaluatePluginVersion` (works; a second name for the same decision); compare MAJORs inline
in the library (a second check, forbidden); call `checkPluginVersion` as is (prints to the process sink).

## R15. Compile-time metadata (FR-022, FR-023; approved, O-14)

**Decision (recommended).** The compiler fills the internal `openrender::shading::ShaderMetadata` (header-only struct of
`ShaderMetadata.h`; no link to `libRSLInfo`) from its own data, per format exactly as that format's reader fills it:

- `.rslo`: `format` "rslo", `typeName`, `name`, the parameters in emission order, `storage`, `typeName` as written, array
  size, output, and the typed defaults parsed from the **default text the emitter writes**, with `sscanf("%f")` per number
  as the inspection lexer does, `space` from the leading string; `usedParameters` -1, `formatVersion` empty,
  `hasTypedDefault` true, `defaultText` empty, `hasJitEntry` false.
- `.slo`: from the values the emitter writes into the module metadata (`formatVersion`, `usedParameters`, the default
  text, `hasTypedDefault` false), `hasJitEntry` as the module has the entry.
- `languageVersion` empty for RSL 1 (FR-015). `locals` empty (as the readers).

The C mirror (`OrRslcShaderMetadata`, `OrRslcParameter`) is filled from it. Guards: `Compiler_MetadataEqualsReader`
(SC-005: 137 shaders x 2 formats, the result's metadata against `describeShaderFile` of the produced object, field for
field, in one program linking `libRSLCompile` and `libRSLInfo`, which FR-026 allows) and `Compiler_MetadataMirror` (a
`cmake -P` script that extracts the member names of `ShaderParameterMetadata`/`ShaderMetadata` and of the two C structs
and compares them through `src/libshader/compiler/public/metadata-mirror.txt`; a member on one side only fails).

**Rationale.** Linking `libRSLInfo` into the compiler would put the `RSLInfo` owner into the closure of every program that
links the compiler, so a program with the compiler and the runtime would break the narrowed `Link_InfoRuntimeNotCoLinked`
(RSLRuntime against RSLInfo); embedding the inspection parser would re-introduce `rslo*` globals into the static archive.

**Alternatives.** Compute typed defaults from the compiler's constant expressions (risk: the text is a `%g`-style rendering;
a value computed before rendering can differ from `sscanf` of the text in the last bit); a second copy of the inspection
grammar under another prefix (a duplicate grammar to maintain).

## R16. RSL 2.0 detection and refusal (FR-014, FR-015, item 6; approved, O-6 and O-7)

**Decision (recommended).**

- Detection runs on the **preprocessed** text (so a construct in an included header counts), on a token stream that skips
  comments, string literals and preprocessor lines, and reports the first construct found with its line (mapped through
  the `#line` markers to the original file and line).
- The construct list (D11 layers 1 and 2, issue #83's "structs and resizable arrays", the class shader of §3.1):

| Construct | Token pattern | Diagnostic phrase |
|---|---|---|
| struct definition | `struct` IDENT `{` | "a struct definition" |
| class shader | `class` IDENT `(` at file scope | "a class shader" |
| shader method | `public` or `private` followed by a type keyword or `void` | "a public/private shader method" |
| resizable array local | a type keyword, IDENT, `[` `]`, then `;`, `=` or `,`, inside a function body (brace depth > 0, not inside a formal parameter list) | "a resizable array" |

  Not keyed: builtin names (`resize`, `push`, `pop`, `reserve`, `arraylength`), which RSL 1 code may define itself;
  `name[]` in a function formal parameter list or as a shader instance variable, both of which RISpec 3.2 section 11.6 allows
  ("arrays can be of indeterminate length for shader instance variable and function formal parameter declarations";
  `rslo.y:551-585`); none of the four constructs is in RISpec 3.2's grammar (Appendix B.1); `shader`-typed variables (co-shaders,
  layer 3, after 044).
- The refusal: status `OR_STATUS_UNSUPPORTED`, no object, one error record, category `language`, text
  `<file>(<line>) Error: RSL 2.0 not supported by this library version: <phrase>` (today's error-line format).
- `oshader -std=auto|rsl1|rsl2` (default `auto`); with `auto` an RSL 2.0 source gets the refusal and exit 3 (O-7: today it
  gets the RSL 1 parser's "Parse error before ..." lines and exit 3).
- Guards: `Compiler_Detection` (all 137 shipped shaders and `shaders/includes` are RSL 1: zero false positives; one
  fixture per construct under `tests/rslcompile/fixtures/rsl2/` is RSL 2.0 with the right line; the near misses
  (`name[]` parameters, `class` in a comment or string, a user function named `push`) are RSL 1), `Compiler_Rsl2Refused`,
  `Compiler_ForceRsl1` (US5 scenario 3: the RSL 1 parser's own error, no crash).

**Rationale.** Pattern-based detection keyed on syntax that RSL 1's grammar cannot parse keeps the shipped corpus at zero
false positives; the phrase list is what spec 044 will start from.

**Alternatives.** Detect on the raw source (misses included headers, and the `#line` mapping is then trivial); key on bare
keywords (`class` appears in comments of three shipped shaders); let `oshader` default to `rsl1` (keeps today's parse error
text for RSL 2.0 sources, hides the new diagnostic from the CLI).

## R17. `oshader` as a thin CLI (FR-024, US6; approved, O-3 and O-4)

**Decision.** `oshader.cpp` keeps the argument loop, wildcard expansion (`osEnumerate`), `SHADERS_INCLUDE`, `PPINC` and
`OPENRENDER_DUMP_IR` (R11), the output-name rules, the progress lines, help/version, and maps results to exit codes; it
includes `RSLCompile.h` (or `.hpp`), `common/global.h`, `common/os.h` and the standard library, and links
`libRSLCompile` and `openrendercommon` only. Exit codes **as today** (O-3, recommended): 0 success (and "No input files"),
1 usage/`-o` misuse/unknown log level/`--jit` without LLVM/**a preprocessor fatal error** (today's `exit(TRUE)`),
3 compile errors (and an RSL 2.0 refusal), **255 a compiler fatal error** (today's `exit(-1)`); **2 a compile whose preprocessor reported an error** (O-21, spec FR-032: `ERR_PREPROCESS`, unreachable on master,
returned by 043 together with `orRslcResultPreprocessErrors() > 0`). The result carries `orRslcResultAborted()` (which phase aborted: none, preprocess, compile) so the
CLI can map exactly. After a fatal error the CLI stops (today the process ended), so later files are not compiled.

`--help` and the help reference (O-4): adding `-std=` (and `--diagnostics=json`, O-5) changes `oshader --help`, which
`Shaders_BytesUnchanged` compares with `reference/macos/oshader_help.txt`. Recommended: add the options and update that one
reference in one reviewed task, the only reference change of the spec, stated in validation.md.

**Rationale.** SC-007 asks for byte-identical exit codes against master; master's real codes for fatal paths are 1 and 255.
The spec's earlier "1 file, 2 preprocess, 3 compile" described an intended mapping, not today's; FR-019 now states the real codes and gives 2 to a preprocessor error.

**Alternatives.** Normalise fatal paths to 2 and 3 (changes SC-007's corpus results and the pinned `missing_file.sl` exit
status); keep `-std=` out of `--help` (Principle IV: help must be comprehensive).

## R18. Packaging and the out-of-tree consumer (FR-027, FR-028; disk)

**Decision.**

- Install rules as `libRSLInfo`'s; `openRenderConfig.cmake.in` lists `RSLCompile`/`RSLCompile_static` and adds the aliases
  `openRender::shader_compiler` and (in `Static`) `openRender::shader_compiler_static`; compatibility symlinks
  `libshader_compiler.{dylib,so,a}` through `CMake/createCompatAlias.cmake`; ALIAS targets `libshader_compiler`,
  `libshader_compiler_static`.
- `Compiler_PackageConsumer` (label `rslcompile`, everyday): `DESTDIR=<build>/or043-install cmake --install <build>` (the
  spec 048 `ImageIO_SingleCopyInstall` pattern; never `--prefix`, GitHub #23), then a consumer project under
  `tests/rslcompile/consumer/` configured against that prefix, built as C17 and C++20, shared and static
  (`COMPONENTS Static`), run: memory-to-memory and file-to-file compiles compared with `oshader`'s bytes. **No second build
  tree**: about 100 MB for the install (the deploy tree measures 99 MB) and a few MB for the consumer.
- `Compiler_PackageConsumerFHS` (label `rslcompile-package`, opt-in through `-DOPENRENDER_RSLCOMPILE_PACKAGE_TEST=ON`):
  a scratch configure with `INSTALL_SELFCONTAINED=OFF` under the build tree, built and installed, then the same consumer.
  **A second build tree**: estimated 0.9 to 1.2 GB (the main tree's `src` + `tests` measure 0.87 GB, without `Testing/`),
  plus about 0.1 GB installed. It fits the 8.4 GB free; it is opt-in and its work directory is removed after a pass.
- The no-JIT check (item 5) is a validation step, not a ctest: a `build-nojit` tree with `-DOPENRENDER_ENABLE_JIT=OFF`, built
  with `-Werror` for the targets 043 adds and changes (`libRSLCompile`, `libRSLCompile_static`, `libRSLCompile_internal`,
  `oshader`, the `rslcompile` test executables), then `ctest -L rslcompile`. Estimated 0.3 to 0.5 GB. After the
  re-sync that brings the #16/#201 fix, the whole JIT-off tree is built too. Run on macOS and Linux.

**Rationale.** The everyday test proves SC-002 for the default layout without a second build; the FHS layout, which needs a
different configure, runs once per validation (SC-002 says "both layouts at least once").

**Alternatives.** Run both layouts every day (two extra builds per run); restrict the scratch tree to the compiler targets
(the export set names every target, so an install of a partial build fails).

## R19. Re-sync with the bug-fix work (item 3)

**Status 2026-11-23**: #200 is on master (merge `b12b4811`): `llvmEmitter.cpp` emits `op_illuminance_begin_v3` for the 4- and
6-operand `illuminance()` forms and adds one `fprintf(stderr, ...)` ("the category operand of 'illuminance' does not resolve").
It changes no `shaders.sha256` line, no `scriptFunctions.h`/`scriptOpcodes.h` and no reference (checked with `git diff
b9dec4e5 master --name-only`), so `builtinTables.cpp` needs no regeneration. 043's `llvmEmitter.cpp` edits still fit: the
illuminance case is not touched except that one print, converted in Phase 3. #197 (merged, 732e68eb) touches only
`src/libshader/shading/`, outside 043's files. Sync 1 brings both in; #209 (uniform lifting of other message builtins) may land before sync 2.

**Decision.** Two merges of master into `043-compiler-library`, both tasks of the plan, neither depending on 043's merge:

1. **Before implement Phase 1**: after the #16/#201 fix (one branch, D-spec-5; a hard gate unless the maintainer waives it in writing), #200, #115 (`d5eb3d13`: `llvmEmitter.cpp` message branch, `passes/passUniformLifting.cpp`, four `.slo` lines of each `shaders.sha256`: inherited) and #204 are on master. Sync 1 merges into a branch with no code edits, so no textual conflict is expected.
   Then `Shaders_BytesUnchanged` is run on the synced tree before any 043 change: its result is the starting point.
2. **Before the closing validation**: whatever landed since (at least #200 if it was not in sync 1).

Conflict surface: #200 adds `op_illuminance_begin_v3` and edits `llvmEmitter.cpp`'s illuminance case; 043 edits
`llvmEmitter.cpp` only in the `fprintf(stderr, ...)` sites (to records; 13 at `b9dec4e5`, 14 since #200), the `getenv` (to a flag) and the output entry
(a buffer variant), all in one phase (Phase 3). A new `fprintf(stderr, ...)` that #200 adds is converted at the merge. If
#200 changes `scriptFunctions.h` or `scriptOpcodes.h`, `builtinTables.cpp` is regenerated with
`test_libshader_compiler_table_drift --emit` at the merge. #16 (`oshader.cpp`'s `emitJIT`) conflicts trivially with the
rewritten `oshader.cpp`: the rewrite wins. #200's `.slo` bytes and `shaders.sha256` lines are inherited, not re-captured.

## R20. Memory bound (SC-008; approved, O-12)

**Decision (method; the number is open).** At implement Phase 0, measure today's `oshader` compiling one shader 1,000 times in
one process (`oshader` accepts a repeated path; the resident-set high-water mark with `/usr/bin/time -l` on macOS and
`/usr/bin/time -v` on Linux, against 10 compiles). Proposed bound for the library: the growth of resident memory between
compile 100 and compile 1,000 of one session under 4 MB, or twice the measured growth of today's `oshader` if that is larger;
the maintainer fixes the number from the measurement.

## R21. Spec 035 and other overlaps

`035-closure-tree-bsdf` touches no compiler file and no shader byte (its FR-027). Shared files: possibly
`src/libshader/tests/CMakeLists.txt` (043 moves ten targets to `libRSLCompile_internal` and renames `libshader_compiler`
there) and the project docs. If 035 adds an RSL builtin after all, `builtinTables.cpp` is regenerated by whoever merges
second (D-spec-7).

## R22. RISpec 3.2 review (maintainer constraint, 2026-11-23)

Skipped groups (O-24, approved): B.4 asks for ANSI C behaviour, under which only the conditional directives are processed inside a skipped group; `pp1.c` guards the identifier branch of "Invalid directive" with `Ifstate` but not the `else if (t != '\n')` branch (`#` followed by a non-identifier), which is now guarded with `Ifstate == IFTRUE`.

Every decision was checked against `docs/references/RISpec3_2.md`; the table is plan.md's "RISpec 3.2 conformance". One
conflict: Appendix B.4 (ANSI C preprocessor behaviour) against O-16's "keep a missing `#include` and `#error` non-fatal", raised
as O-21 and approved: every preprocessor `Error:` fails the compile (spec FR-032; GitHub #206). B.4's directive list
does not name `#error`: its case rests on "identical to that expected from an ANSI C compiler" plus C99 §4¶4. Everything else either conforms (preprocessor directives, include search,
predefined macros, `#line`, `#pragma`, object naming by shader name, `"searchpath" "shader"` staying the renderer's, the
RSL 2.0 refusal) or is not defined by RISpec 3.2 (the C API and its version, library and target names, packaging, diagnostics
of the compiler, `oshader`'s options and exit codes, object formats, concurrency, the shadeop search path).
