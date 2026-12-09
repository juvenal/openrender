# Data model: Shader Compiler Library (spec 043)

The entities of the spec, as they exist in the library. Public names are those of [contracts/c-api.md](contracts/c-api.md);
internal names are proposals for implement.

## Compiler session (`OrRslcSession`, internal `CRslcSession`)

| Field | Type | Notes |
|---|---|---|
| `apiVersion` | `uint32_t` | the caller's header version, checked at creation (R14) |
| `defaults` | owned copy of `OrRslcOptions` | strings and arrays copied; used when a compile passes `NULL` options |
| `callback`, `callbackUser` | function pointer, `void *` | optional; called on the compiling thread |

Rules: holds no process-global state; destroying it does not invalidate results already returned; one thread at a time
(the caller's lock). Lifecycle: `create` → any number of `compile`/`detect` → `destroy`.

## Options (`OrRslcOptions`)

| Field | Validation |
|---|---|
| `includeDirs[]` | each a non-empty string; order kept; no implicit entry (R11) |
| `defines[]` | `SYMBOL` or `SYMBOL=VALUE`, non-empty `SYMBOL`; `OPENRENDER` always predefined |
| `shadeopDirs[]` | order kept; empty list = no shadeop modules (no implicit `.`) |
| `language` | `AUTO`, `RSL1`, `RSL2`; another value is `BAD_ARGUMENT` |
| `format` | `NONE` (= `RSLO`), `RSLO`, `SLO`; `SLO` without LLVM or an unknown value is `UNSUPPORTED` with a record |
| `flags` | `OR_RSLC_FLAG_RESOLUTION_INFO`, `OR_RSLC_FLAG_DUMP_IR`; unknown bits are `BAD_ARGUMENT` |
| `maxStoredDiagnostics` | 0 = 1,000 |
| `reserved0` | must be `NULL` (`BAD_ARGUMENT` otherwise) |

## Compile request

| Part | Kinds | Notes |
|---|---|---|
| Input | path; memory (bytes + size + logical name, default `"<memory>"`) | the logical name is used for diagnostics and the preprocessor's `#line`, never in the object (US1 scenario 3) |
| Output | memory (default); path | a path output is written only on success, atomically (R7) |

## Compile result (`OrRslcResult`, internal `CRslcResult`)

| Field | Type | Filled when |
|---|---|---|
| `status` | `OrStatus` | always |
| `aborted` | `OrRslcAbort` | `NONE`, or the phase whose fatal error ended the compile |
| `object` | byte vector | memory output and `status == OK` |
| `shaderName`, `shaderType` | string, `OrRslcShaderType` | parse reached the shader declaration |
| `format` | `OrRslcFormat` | the format produced (`NONE` on failure) |
| `language` | `OrRslcLanguage` | the detected level (always, after preprocessing) |
| `hasJitEntry` | bool | `.slo` |
| `errors`, `warnings` | counts | always; counted exactly as `CScriptContext` counts today plus the preprocessor's errors and warnings |
| `droppedDiagnostics` | count | records not stored past the cap |
| `diagnostics` | list of Diagnostic (stored, capped) | always |
| `metadata` | ShaderMetadata (internal struct) + its C mirror buffers | `status == OK` |

State transitions of one compile:

```
start ─ validate args ──(bad)──────────────────────────────► BAD_ARGUMENT (no result if out == NULL)
  │
  ├─ lock ─ preprocess ──(pp fatal)── unlock ─────────────► ERROR, aborted = PREPROCESS
  │            │
  │            ├─ detect level ──(RSL2 and level != RSL1, and no preprocessor error)─► UNSUPPORTED (language record), no object
  │            │                  (with a preprocessor error: ERROR, preprocessErrors > 0, exit 2; the preprocessor errors win)
  │            │
  │            ├─ parse + semantic ──(compiler fatal)─────► ERROR, aborted = COMPILE
  │            │        ├─(preprocessor errors > 0, after the parse)► ERROR, preprocessErrors > 0, no object (FR-032)
  │            │        │
  │            │        ├─(errors > 0)────────────────────► ERROR
  │            │        │
  │            │        └─ IR + passes (+ .rslo emission) ─ unlock
  │            │                     │
  │            │                     ├─(format SLO, no LLVM)► UNSUPPORTED (checked before the lock in practice)
  │            │                     ├─ .slo emission ─(verify fails)► ERROR (emit record)
  │            │                     └─ object bytes
  │            │                              │
  │            │                              ├─ path output ─(write fails)► ERROR (io record), no file
  │            │                              └─ metadata ──────────────────► OK
```

A compile with preprocessor errors but no fatal error (`#error`, an unopenable `#include`, an invalid directive, an
unterminated `#if`, ...) fails (O-21, spec FR-032, RISpec 3.2 B.4): preprocessing and parsing still run to the end (the same
diagnostics as today, an unopenable `#include` does not stop the preprocessor), then the result is `ERROR` with
`orRslcResultPreprocessErrors() > 0`, no object and no output file. Preprocessor warnings never fail a compile. When the preprocessor errors and the parser or semantic pass errors both occur, the result is the same `ERROR` with `orRslcResultPreprocessErrors() > 0` and `oshader` exits **2**, not 3 (the preprocessor errors win; a fatal abort still wins over both). (Today such a
compile writes the object and `oshader` exits 0: GitHub #206.)

## Diagnostic (`OrRslcDiagnostic`)

| Field | Values | Source |
|---|---|---|
| `severity` | info, warning, error | the site (a preprocessor or compiler fatal is an error) |
| `category` | io, preprocess, syntax, semantic, emit, usage, internal, resolution, message, language | the site (table below) |
| `stream` | stderr, stdout | where today's code printed it |
| `sourceName`, `line` | string, 1-based or 0 | `CScriptContext::sourceFile`/`lineNo`; the preprocessor's `f_name`/`LLine`; "" and 0 for emitter and API records |
| `column` | 0 | no front end tracks columns today |
| `message` | string | the formatted message alone |
| `text` | string | today's whole line, no newline (R9) |

| Today's site | Category | Stream | Text format |
|---|---|---|---|
| `CScriptContext::error` (parser `rsloerror` included) | syntax for parse errors, semantic otherwise | stderr | `<file>(<line>) Error: <msg>` |
| `CScriptContext::warning` | semantic (syntax for the lexer's "Skipping unknown preprocessor directive") | stderr | `<file>(<line>) Warning: <msg>` |
| `CScriptContext::fatal` | semantic or syntax by site | stderr | `<file>(<line>) Error: <msg>` |
| preprocessor `non_fatal`, `warning` (`prmsg`) | preprocess (io for "Failed to open include file") | stderr | `<file>(<line>) Error: <s1><s2>` or `... "<s3>"` |
| preprocessor `fatal` | preprocess (io for "Failed to open input file") | stderr | `FATAL: <s1><s2>` |
| preprocessor bad option | usage | stderr | `FATAL: Bad option: <s>` |
| preprocessor `#message` | message | stdout | `<file>(<line>): MESSAGE: <text>` |
| `printDefine` (`-ri`) | resolution | stdout | `<sym> \t(<file>(<line>)) \t-> <n> in <file>` |
| `llvmEmitter:` lines | emit | stderr | as written |
| `[IR]` pass trace, IR dumps | internal | stderr | as written |
| libRIBShadeop / libRIBCommon messages during the scan (R10) | io | as `diagnosticsPrintDefault` | as the default sink prints |
| API (version, options, unsupported format) | usage | stderr | `oshader`-independent text, documented in the guide |
| RSL 2.0 refusal | language | stderr | `<file>(<line>) Error: RSL 2.0 not supported by this library version: <phrase>` |

## Object format (`OrRslcFormat`)

Open enumeration: `RSLO` = 1, `SLO` = 2, 3 reserved for `.oso` (spec 049). Capability bit `1u << value`. Format versions
(`RSLO_FORMAT_*`, `SLO_FORMAT_*`) are unchanged (FR-031).

## Language level (`OrRslcLanguage`)

`AUTO` (detect), `RSL1`, `RSL2`. Detection: research R16. Compilable in 1.0.0: `RSL1`; detectable: `RSL1`, `RSL2`. Not written
into any object (FR-015).

## Compile-time metadata

Internal: `openrender::shading::ShaderMetadata` (`ShaderMetadata.h`, internal, header-only use). Public: `OrRslcShaderMetadata`
+ `OrRslcParameter` (C mirror) and `openrender::rslc::ShaderMetadata` (C++ wrapper copy). Field correspondence (the content of
`public/metadata-mirror.txt`):

| `ShaderMetadata` / `ShaderParameterMetadata` | C mirror |
|---|---|
| `status` (`Found`) | `status` (`FOUND`; `NO_SHADER` when no object; `NotFound`/`NoMetadata`/`Unsupported` cannot occur at compile time) |
| `format`, `typeName`, `name`, `formatVersion`, `languageVersion` | same names, `const char *` |
| `usedParameters`, `hasJitEntry` | same names, `int32_t` |
| `parameters`, `locals` | `numParameters` + `orRslcResultParameter`, `numLocals` + `orRslcResultLocal` |
| `name`, `type`, `typeName`, `storage`, `arraySize`, `output`, `space` | same names (`type` as `OrRslcVariableType`) |
| `defaultFloats`, `defaultStrings` | pointer + `numDefaultFloats`, pointer + `numDefaultStrings` |
| `hasTypedDefault`, `defaultText` | same names |

Per-format filling: research R15.

## API version

`OR_RSLC_API_VERSION` = `OR_ABI_VERSION(1, 0, 0)`, history table in `RSLCompile.h`; independent of SOVERSION, language level
and format versions (D22). MAJOR stays 1 until a real break after the milestone; a break within 1.x steps MINOR and says so.

## Compatibility names

ALIAS targets `libshader_compiler`, `libshader_compiler_static`; package aliases `openRender::shader_compiler`,
`openRender::shader_compiler_static`; symlinks `libshader_compiler.{dylib,so,a}`. One release; then removed.
