# The shader compiler library (spec 043)

`libRSLCompile` is the RSL compiler as a library: the code `oshader` used to be, behind a small public C API
(`RSLCompile.h`, strict C17) and a C++20 wrapper over it (`RSLCompile.hpp`, namespace `openrender::rslc`). A program
compiles a `.sl` source from a file or from memory to a `.rslo` or a `.slo`, in a file or in memory, and gets the
diagnostics as records, the compile-time metadata and the detected language level back as values. `oshader` is now one
more consumer of this API and nothing else. This page is the developer guide; the contract is
`specs/043-compiler-library/contracts/c-api.md`.

The compiler API is versioned: compiler API 1.2.0. The version-history table in `RSLCompile.h` is the single source of
the numbers; this page quotes it, and `Compiler_DocPaths` compares them.

| Version | Change |
|---|---|
| 1.0.0 | First version (spec 043): sessions, compile from a path or memory to a path or memory, `.rslo` and `.slo`, language detection (RSL 1 compiles, RSL 2.0 is detected and refused), diagnostics, metadata. |
| 1.1.0 | Spec 044: `OrRslcCapabilities` gains `rsl2Layers` (which layers of RSL 2.0 compile; 0 until the structs and resizable arrays of layer 1 do). Appended at the end, so a 1.0.0 caller is unaffected. The RSL 2.0 refusal text names the construct and its spec; an object records the language level with a marker. |
| 1.2.0 | GitHub #405: every object records its language level, so `OrRslcShaderMetadata.languageVersion` is `"1.0"` for an object that stays within RISpec 3.2 (it was `""`) and `"2.0"` for one that uses anything beyond. |

The API stays 1.x through the openRender 026-055 milestone and after it, until a real breaking change. 1.x is unstable
until the milestone closes: until then a MINOR step may break source or binary compatibility, and its row says so.
The API version is independent of the library's SOVERSION, of the RSL language level and of the `.rslo` and `.slo`
format versions. It is not a plug-in family (`DEVNOTES_DETAILS/PLUGIN_ABI.md` names it as a versioned interface that
is not one): nothing loads a module through it.

## The C API in one page

| Call | What it does |
|---|---|
| `orRslcApiVersion`, `orRslcCapabilities` | The library's API version and what it can do: the object formats (`rslo` always, `slo` only with LLVM), the languages it compiles (RSL 1, and RSL 2.0 layer 1: `rsl2Layers`) and detects (RSL 1 and RSL 2.0). A caller asks this instead of guessing. |
| `orRslcSessionCreate`, `orRslcSessionDestroy` | A session holds the default options and an optional diagnostic callback. It is reusable for many compiles. A MAJOR version the library does not support is `OR_STATUS_VERSION`; a newer MINOR is accepted with one warning record. |
| `orRslcCompile` | One compile: input a path or a memory buffer (with a logical name for diagnostics and `#line`), output a path or memory. `OR_STATUS_OK` means an object exists. |
| `orRslcDetectLanguage` | Preprocesses and classifies the source (RSL 1 or RSL 2.0) without compiling it. |
| `orRslcResult*` | The outcome: status, which phase aborted, the object bytes (memory output), shader name and type, format, language, counts, the stored diagnostics, the metadata and its parameters. |
| `orRslcResultRelease` | Releases a result. A result outlives its session. |

The C++ wrapper (`openrender::rslc`) is header-only over the C calls: `Session`, `Result`, `Options`, `Diagnostic` and
`Parameter` are plain values and RAII handles, and `Session::compileFile`, `compileFileToFile`, `compileMemory`,
`compileMemoryToFile` and `detect` take the same arguments the C calls do. An exception a caller's callback throws is
dropped by the wrapper: it never unwinds into the library.

Every struct the caller fills carries a `structSize` first member; the library reads at most that many bytes and writes
at most that many, so a caller built against an older header keeps working (`Compiler_ApiStructSize`).

## Failure is a value

The library never ends the process, writes to stdout or stderr, reads an environment variable or a configuration file,
or depends on the working directory except to resolve a relative path the caller gave it. The 13
`CScriptContext::fatal()` sites and the preprocessor's usage and `exit` paths are failures of the call: the status is
`OR_STATUS_ERROR` (or `UNSUPPORTED`, `BAD_ARGUMENT`, `OUT_OF_MEMORY`), `orRslcResultAborted` says which phase ended the
compile early, there is no object, and the session is usable at once (`Compiler_NoExitCorpus`, `Compiler_NoExitGrep`).
A path output is written atomically (a temporary in the same directory, then a rename) and never left partial.

One limit is documented, not removed: an LLVM-internal fatal error (`report_fatal_error`, an allocation failure inside
LLVM, a `.slo` build only) ends the process, because LLVM offers no way to recover from it.

## Diagnostics

Every message the compiler produces is a record: severity (error, warning, info), a category (`io`, `preprocess`,
`syntax`, `semantic`, `emit`, `usage`, `internal`, `resolution`, `message`, `language`), the source name, the line and
column, the message and the `text`, which is today's line format (`<file>(<line>) Error: <message>`), so a front end
that prints `text` prints what `oshader` always printed. Records go to the session's callback as they happen and are
kept in the result, up to `maxStoredDiagnostics` (1000 by default); the count of the ones dropped past the cap is in the
result and the callback sees every record. A callback must not call back into the library.

Messages that other libraries raise during a compile (the shadeop scan of `libRIBShadeop`) reach the same records
through a thread-local sink of `libRIBCommon`. The scan reports an unresolvable module once per process, so a second
compile in the same process does not repeat that notice: it is a notice about the process, not about the compile.

## Options and flags

`OrRslcOptions` holds the ordered include directories (searched after the including file's directory for a quoted
include; no built-in directory, no environment variable), the defines (`OPENRENDER` is always defined), the shadeop
directories, the language level (`AUTO`, `RSL1`, `RSL2`), the object format (`RSLO`, `SLO`), the flags and the storage
cap. The flags are:

| Flag | Effect |
|---|---|
| `OR_RSLC_FLAG_RESOLUTION_INFO` | Records the symbol-resolution lines (`oshader -ri`), category `resolution`. |
| `OR_RSLC_FLAG_DUMP_IR` | Records the IR pass trace and dumps (what `OPENRENDER_DUMP_IR` printed), category `internal`. |

`oshader` reads `SHADERS_INCLUDE`, `PPINC` (a `;`-separated include list, otherwise `/usr/include`) and
`OPENRENDER_DUMP_IR` itself and passes the result in; the library never does.

## Concurrency

One internal lock covers the preprocessor, the parser and the IR construction through to the `.rslo` emission: the
Bison and Flex parser is not pure and not re-entrant (its state, and the preprocessor's, are process-wide, and only the
current-context pointer is thread-local). A session is not shared between threads without the caller's own lock;
independent sessions may be used from different threads at once and give the results a serial run would give
(`Compiler_Concurrency`). The n-th compile in a process equals the first of a fresh process (`Compiler_OrderIndependence`,
`Compiler_RepeatMemory`). Spec 044 reworked the front end area by area for RSL 2.0 layer 1 and did not make the parser or the preprocessor re-entrant:
the compile lock stays, and removing it is a spec of its own.

## Language level and RSL 2.0

Detection runs on the preprocessed token stream (comments, string literals and preprocessor lines are skipped, and a
`#line` marker maps the line and file, so a construct in an included header is reported where it is). Constructs of RSL 2.0 are
a `struct` definition, a `class` shader, a `public` or `private` shader method, a resizable array local (`float v[];` in a function
body; `name[]` in a parameter list is RSL 1), and the struct constructs of spec 045 (a member function, inheritance, `this`,
`::`, a `private` member). Since spec 044 **RSL 2.0 layer 1, structs and resizable arrays, compiles** (`OrRslcCapabilities::rsl2Layers` bit 0, and the RSL2 bit of `compilableLanguages`); a class shader, a method and the
spec 045 struct constructs are refused: `OR_STATUS_UNSUPPORTED`, no object, one record of category `language`,
`<file>(<line>) Error: not supported by this library version yet: <construct> (planned for spec 045)`. Forcing `-std=rsl2` on an RSL 1
source compiles it at the RSL 2.0 level; forcing `rsl1` runs the RSL 1 front end whatever the source says. An object that uses
a layer-1 construct records `.rslo` format 2.1.0 or `.slo` format 2.3.0 and the language marker `2.0`; every other object is
what it always was, so the shipped objects keep their bytes. The language itself, its limits and its formats are
`DEVNOTES_DETAILS/RSL2_LAYER1.md`.

## Compile-time metadata

`orRslcResultMetadata`, `orRslcResultParameter` and `orRslcResultLocal` return the metadata of the object the compile
just produced, in the terms of spec 033's `ShaderMetadata` (`src/libshader/include/openrender/ShaderMetadata.h`, which
stays internal) and filled per format exactly as that format's reader fills it: the typed defaults of a `.rslo`
parameter are the values the inspection parser reads back from the default text, and a `.slo` keeps the default text and
the used-parameters mask. `Compiler_MetadataEqualsReader` compares the 138 shaders in each format, and two synthetic
shaders that cover every parameter form, field by field and bit for bit; `Compiler_MetadataMirror` fails when the C
structures and the internal ones drift (`src/libshader/compiler/public/metadata-mirror.txt` maps every member). The
library does not link `libRSLInfo`.

## RISpec 3.2 Appendix B.4: the preprocessor

Appendix B.4 asks for the behaviour of an ANSI C compiler's preprocessor. Every `Error:` the preprocessor reports
(`#error`, an unopenable `#include`, an invalid directive, an unterminated conditional, an invalid macro) fails the
compile: `OR_STATUS_ERROR`, no object, and `orRslcResultPreprocessErrors` counts them. Preprocessing and parsing still
run to the end, so every diagnostic of a source with several problems is reported. `__DATE__` and `__TIME__` are kept
(they are standard predefined macros): a source that uses them is not a function of its inputs, and no shipped shader
does.

## Libraries, symbols and the package

| Name | What it is |
|---|---|
| `libRSLCompile` | The shared library (formerly `libshader_compiler`; the old name resolves for one release as a CMake ALIAS, an exported alias and a compatibility symlink). Exports only the `orRslc*` functions (`exports.txt` on macOS, hidden visibility elsewhere: `Compiler_SymbolTable`). |
| `libRSLCompile_static` | The static archive: `.rslo` only, no LLVM, its capabilities say so. It links the shared `libRIBCommon` and `libRIBShadeop` (gotcha 22), and the package carries them. |
| `libRSLCompile_internal` | The shared library's exact objects as a static archive, not installed: the white-box tests link it. |

The Bison and Flex prefix is `rslc`, so the compiler's parser symbols no longer collide with the inspection parser's
and `libRSLCompile` can be linked with `libRSLRuntime` or `libRSLInfo` in one program (`Link_CompilerCoLink`,
`Link_CompilerStaticCoLink`); `libRSLRuntime` and `libRSLInfo` still must not meet (`Link_InfoRuntimeNotCoLinked`).
The headers install with the other public ones (`OPENRENDER_PUBLIC_HEADERS`), and `find_package(openRender)` offers
`openRender::RSLCompile` and, with `COMPONENTS Static`, `openRender::RSLCompile_static`, plus the old
`openRender::shader_compiler` and `openRender::shader_compiler_static` for one release. An out-of-tree consumer is in
`tests/rslcompile/consumer/` and `Compiler_PackageConsumer` builds and runs it against a `DESTDIR` install.

## `oshader`

`oshader` parses its options, expands wildcards, reads the three environment variables above, calls
`orRslcCompile` per file and prints the records' `text` as it always did. New options: `-std=auto|rsl1|rsl2` and
`--diagnostics=json` (one JSON object per diagnostic on stderr: severity, category, source, line, column, message).
Exit codes: 0 success; 1 usage error or a preprocessor fatal error; 2 a preprocessor
error (the compile fails and no object is written); 3 a compile error or the RSL 2.0 refusal; 255 a compiler fatal
error. A source with preprocessor errors and parse errors exits 2.

## Compile, then run

A program that wants to run the shader it just compiled in the same process links `libRSLShade` as well: compile to memory with this library, then load the object with `orRslsShaderLoadMemory`. The guide is `DEVNOTES_DETAILS/SHADING_LIBRARY.md` (RSLShade API 1.0.0).

## Tests

`ctest -L rslcompile` (the characterisation of `oshader`'s output, the bytes of the 138 shaders in both formats, the
API contract, concurrency, detection, metadata, the package consumer and this page's paths) and
`ctest -L '^rslcompile-package$'` (opt-in: the consumer from a second, scratch tree configured with the layout opposite
to the build tree's). See `specs/043-compiler-library/validation.md` for the figures.
