# CLAUDE.md draft for spec 043 (the maintainer applies it; no task edits `CLAUDE.md`)

Rebased on master's CLAUDE.md as of the second sync (master f2239f76: gotchas 1 to 50, the 847-entry determinism sweep, the `-L closures`, `-L closuremode`, `-L bxdf` and `-L cellshading` lines). The gotcha number is 51 (48 is #236, 49 spec 035, 50 spec 054);
the final number is fixed at merge. Every change below is an addition or an amendment of an existing paragraph; "was" lines show the text they replace. Nothing of master's gotchas 46 and 47 or of the REYES-versus-sampling paragraph is touched.

Reconciliation note (coordinator, 2026-11-29): spec 059 also edits `CLAUDE.md` in its own worktree (gotchas 12, 36, 46 and 48, the sweep count 915, new Active Technologies and Recent Changes entries; it adds no gotcha). This draft does not copy any of that text and does not touch the sweep line. Two places can collide at merge time, whichever spec lands first: section 7 (the end of Active Technologies) and section 8, which goes first in Recent Changes; both are additions, so the reconciliation is to keep both entries.

## 1. Repository layout (the `libshader/compiler/` line)

Was: `compiler/        RSL compiler (formerly src/oshader) -> libshader_compiler (renamed libRSLCompile by spec 043)`

Now: `compiler/        RSL compiler (formerly src/oshader) -> libRSLCompile (shared and static): the public C API public/RSLCompile.h and the C++20 wrapper public/RSLCompile.hpp, the implementation of the API in api/, the parser and emitters`

and for `src/oshader/`: `oshader/            RSL->.rslo/.slo compiler CLI: a front end over RSLCompile.h and nothing else (oshader, oshader --jit)`.

## 2. "Library names (spec 033)" paragraph: add after its last sentence

The shader compiler library is `libRSLCompile` (it was `libshader_compiler`; spec 043). The old names resolve for one release in the same three forms: the
CMake ALIAS targets `libshader_compiler` and `libshader_compiler_static`, the exported aliases `openRender::shader_compiler` and `shader_compiler_static`
(defined in `openRenderConfig.cmake.in`), and the compatibility symlinks `libshader_compiler.{dylib,so,a}`; a binary linked against
`libshader_compiler.1.dylib`/`.so.1` must be relinked. In an incremental tree the OLD real files stay on disk after the rename and `Link_RenameAliases`
fails on them until they are removed. Its public headers are `RSLCompile.h` (strict C17) and `RSLCompile.hpp` (C++20), installed with the other public
headers (`OPENRENDER_PUBLIC_HEADERS`), and the package targets are `openRender::RSLCompile` and `RSLCompile_static`.

## 3. Gotcha 32 amendment (append)

The compiler's builtin tables are still generated and drift-tested. Spec 043 adds that the compiler does not link `libRSLInfo` (its compile-time metadata
is filled from its own data with the header-only `ShaderMetadata.h`, `api/metadata.cpp`) and that `Compiler_MetadataMirror` compares that header's structure
with the C mirror in `RSLCompile.h` member by member (`public/metadata-mirror.txt`).

## 4. Gotcha 42 amendment (replace the first sentence and the co-link rule)

Was: "The inspection parser (`libRSLInfo`), the engine's loader parser (`libRSLRuntime`) and the compiler's parser (`libshader_compiler`) share the flex/bison prefix
`rslo` and define the same 37 globals ..."

Now: The inspection parser (`libRSLInfo`) and the engine's loader parser (`libRSLRuntime`) share the flex/bison prefix `rslo` and define the same 37
globals; on ELF the first image loaded interposes the others', macOS two-level namespaces hide it. The compiler's parser (`libRSLCompile`) has the prefix
`rslc` since spec 043, so it co-links with either (`Link_CompilerCoLink`, `Link_CompilerStaticCoLink`); only `libRSLInfo` and `libRSLRuntime` must never meet
(`Link_InfoRuntimeNotCoLinked` reads every link line and the resolved dependency closure of every image and fails on two owners; the owner list is one
variable). The one `rslo` name the compiler keeps is the `thread_local` `CScriptContext *rslo` pointer.

## 5. New gotcha 51 (the compiler library, spec 043)

51. **The compiler is a library: failure is a value, one lock serialises it, and its parser symbols are private (spec 043).**
   `libRSLCompile` exports only the `orRslc*` functions of `RSLCompile.h` (`exports.txt` on macOS, `OR_RSLC_API` visibility elsewhere: `Compiler_SymbolTable`); the Bison and Flex
   prefix is `rslc` (`rslcparse`, `rslclex`, ...), distinct from `rslo` (the runtime's and the inspection reader's), `rib` and `if`. White-box tests link `libRSLCompile_internal`, the shared library's exact
   objects as a static archive (not installed): never link a test against the shared library for a symbol the export list hides. A compile **never ends the process, writes to
   stdout or stderr, reads an environment variable or the working directory except for a path the caller gave**: the 13 `CScriptContext::fatal()` sites throw `CCompileAbort`, the preprocessor's
   fatal paths return, the status is `OR_STATUS_ERROR` with `orRslcResultAborted` naming the phase, and `Compiler_NoExitCorpus` and `Compiler_NoExitGrep` (a text-matched allowlist
   for the generated skeleton, `tests/rslcompile/noexit_allowlist.txt`) pin it: a `fprintf(stderr, ...)` or `exit(` in a library file is a failure; convert it to a record. The one limit is an
   LLVM-internal fatal error (`report_fatal_error`), which ends the process. The parser and the preprocessor are not re-entrant (non-pure `rslc` prefix, process-wide state): one internal
   lock (`api/compileLock.*`, `CFrontEndLock`) covers preprocessing through IR construction and `.rslo` emission, so independent sessions are safe from several threads and a session is not shared
   without the caller's lock (`Compiler_Concurrency`). Spec 044 rewrites the parser and removes the lock. **Every preprocessor `Error:` fails the compile** (RISpec 3.2 Appendix B.4, GitHub #206):
   `OR_STATUS_ERROR`, no object, `orRslcResultPreprocessErrors` counts them, and the parser still runs so every diagnostic is reported; `oshader` exits 2. RSL 2.0 is **detected, never compiled**:
   detection runs on the preprocessed text (`api/detect.cpp`: a struct definition, a class shader, a public or private method, a resizable local array) and a refusal is `OR_STATUS_UNSUPPORTED` with
   a record of category `language`; a forced `-std=rsl2` gives the same status and the O-23 text; no language stamp is written into an RSL 1 object (`Compiler_Bytes137` pins the 137 shaders'
   bytes in both formats). Compile-time metadata is the readers' view of the object just produced (`Compiler_MetadataEqualsReader`, 137 shaders x 2 formats and two synthetic ones, bit for bit). The
   **static archive `libRSLCompile_static` is `.rslo` only** (no LLVM; `orRslcCapabilities` reports no `slo`) and links the shared `libRIBCommon` and `libRIBShadeop`; a name in an anonymous namespace that two
   translation units share (`SToken` in two files) made the macOS static co-link check count a symbol twice: give such helper types distinct names. The environment is `oshader`'s, not the library's
   (`SHADERS_INCLUDE`, `PPINC` and `OPENRENDER_DUMP_IR` are read in `src/oshader/oshader.cpp`). `oshader` exit codes: 0; 1 usage error or a preprocessor fatal error; 2 a preprocessor error; 3 a compile error
   or an RSL 2.0 refusal; 255 a compiler fatal error. The messages other libraries raise during a compile (the shadeop scan) reach the records through a thread-local sink of `libRIBCommon`, and the scan
   reports an unresolved module once per process. The installed package is tested from outside the tree by `Compiler_PackageConsumer` (a `DESTDIR` install, never `--prefix`: GitHub #23, the consumer in
   `tests/rslcompile/consumer/` four ways, the loader's own list asserted to name only DESTDIR images) and, opt-in, `Compiler_PackageConsumerFHS` (a scratch tree with the opposite layout). See
   `DEVNOTES_DETAILS/COMPILER_LIBRARY.md`.

## 6. Testing section: two lines for the list (after the `-L cellshading` line; the everyday full run grows by the `rslcompile` tests, no other line of the section changes)

```bash
ctest --test-dir build -L rslcompile                    # spec 043: oshader's characterised output, the bytes of the 137 shaders, the API contract, concurrency, detection, metadata, the package consumer, Compiler_DocPaths
ctest --test-dir build -L '^rslcompile-package$'        # opt-in (configure with -DOPENRENDER_RSLCOMPILE_PACKAGE_TEST=ON): the consumer from a scratch second tree with the layout opposite to the build tree's
```

## 7. Active Technologies entry (after spec 054's)

- C++20 and C17 (`RSLCompile.h` is strict C17), CMake >=3.19, `-Werror`; no new dependencies: `libRSLCompile` (the public C API and C++20 wrapper over the compiler, one internal compile lock, the `rslc`
  parser prefix and an export list, failure as a value, compile-time metadata), `oshader` as a front end over it, the installed package and the out-of-tree consumer (043-compiler-library)
- Storage: N/A; memory only (the `oshader` transcript and help references and the 137-shader byte references are recorded files) (043-compiler-library)

## 8. Recent Changes entry (first, above spec 054's)

- 043-compiler-library: the shader compiler is a library: `libRSLCompile` (formerly `libshader_compiler`, the old names for one release) with a public C API (`RSLCompile.h`,
  compiler API 1.0.0) and a C++20 wrapper; compile from a path or memory to a path or memory, failure as a value (no `exit`, no stdout or stderr, no environment), diagnostics as records whose text is
  `oshader`'s line, language detection (RSL 2.0 is detected and refused), compile-time metadata equal to the readers', one internal compile lock, the `rslc` parser prefix and an export list so the
  library co-links with `libRSLRuntime` and `libRSLInfo`, a `.rslo`-only `libRSLCompile_static`, the installed package and `tests/rslcompile/consumer/`. `oshader` is a front end over the API
  (`-std=`, `--diagnostics=json`, exit status 2 for a preprocessor error, RISpec 3.2 Appendix B.4: a missing `#include` and `#error` now fail the compile, GitHub #206). The reference changes are the
  two named in FR-030 (`oshader_help.txt` and the two preprocessor-error cases of the `Oshader_Transcript` reference, on both platforms); no threshold was widened, no test disabled, and every `.rslo` and
  `.slo` of the 137 shaders is byte for byte what it was. See `specs/043-compiler-library/`.
