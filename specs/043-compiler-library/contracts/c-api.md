# Contract: the C API header `RSLCompile.h` (API version 1.0.0)

Source: `src/libshader/compiler/public/RSLCompile.h`. Installed through `OPENRENDER_PUBLIC_HEADERS` into the layout's include
directory. Strict C17, C linkage, includes only `<stddef.h>`, `<stdint.h>` and `orplugin.h`. Names are proposals (plan.md
O-19). The text below is the contract: implement may reword comments, not change a name, a type, a value or an ownership
rule without updating this file.

Rules every declaration follows (FR-006, spec 037):

- every struct the caller fills (`OrRslcSessionDesc`, `OrRslcOptions`, `OrRslcInput`, `OrRslcOutput`) and every struct the
  library fills for the caller (`OrRslcCapabilities`, `OrRslcDiagnostic`, `OrRslcShaderMetadata`, `OrRslcParameter`) starts
  with `uint32_t structSize`; the library reads or writes no byte past the caller's `structSize`, and a struct only grows at
  its end within MAJOR 1;
- whoever allocates frees: the library allocates a session and a result; every pointer a result returns (object bytes,
  strings, arrays) stays valid until `orRslcResultRelease`; the caller never passes library memory to `free`;
- no function writes to stdout or stderr, reads an environment variable or ends the process; no exception leaves a
  function;
- `NULL` for an optional pointer means "the default"; a required `NULL` is `OR_STATUS_BAD_ARGUMENT`.

```c
#ifndef OPENRENDER_RSLCOMPILE_H
#define OPENRENDER_RSLCOMPILE_H

#include <stddef.h>
#include <stdint.h>

#include "orplugin.h" /* OR_ABI_VERSION, OrStatus, OR_DECLARE_HANDLE, OR_EXTERN_C_*, OR_VISIBLE */

/*
 * Version history of the openRender shader compiler C API (the single source; the developer guide and the site page
 * quote it, and Compiler_DocPaths compares them):
 *
 *   | Version | Change                                                                                               |
 *   |---------|------------------------------------------------------------------------------------------------------|
 *   | 1.0.0   | First version (spec 043): sessions, compile from a path or memory to a path or memory, .rslo and .slo, |
 *   |         | language detection (RSL 1 compiles, RSL 2.0 is detected and refused), diagnostics, metadata.          |
 *
 * The API stays 1.x through the openRender 026-055 milestone and after it, until a real breaking change. 1.x is UNSTABLE
 * until the milestone closes: until then a MINOR step may break source or binary compatibility, and its row says so. A bug fix steps PATCH; a comment-only change steps nothing. The API version is
 * independent of the library's SOVERSION, of the RSL language level and of the .rslo/.slo format versions (D22).
 */
#define OR_RSLC_API_VERSION_MAJOR 1
#define OR_RSLC_API_VERSION_MINOR 0
#define OR_RSLC_API_VERSION_PATCH 0
#define OR_RSLC_API_VERSION \
    OR_ABI_VERSION(OR_RSLC_API_VERSION_MAJOR, OR_RSLC_API_VERSION_MINOR, OR_RSLC_API_VERSION_PATCH)

#define OR_RSLC_API OR_VISIBLE

OR_EXTERN_C_BEGIN

/* ---- handles ---- */
OR_DECLARE_HANDLE(OrRslcSession); /* options + callback; reusable; not shared between threads without a lock */
OR_DECLARE_HANDLE(OrRslcResult);  /* one compile's or one detection's outcome; owned by the library            */

/* ---- open enumerations: values are never reused; a library may return a value newer than the header knows ---- */
typedef enum OrRslcFormat {
    OR_RSLC_FORMAT_NONE = 0,
    OR_RSLC_FORMAT_RSLO = 1, /* interpreter bytecode, .rslo                         */
    OR_RSLC_FORMAT_SLO = 2   /* LLVM bitcode, .slo (a build with LLVM)               */
    /* 3 is reserved for OSL .oso (spec 049, D25)                                    */
} OrRslcFormat;

typedef enum OrRslcLanguage {
    OR_RSLC_LANGUAGE_AUTO = 0, /* detect from syntax (D12)                          */
    OR_RSLC_LANGUAGE_RSL1 = 1, /* classic RSL                                       */
    OR_RSLC_LANGUAGE_RSL2 = 2  /* RSL 2.0: detected; refused by this version         */
} OrRslcLanguage;

typedef enum OrRslcSeverity {
    OR_RSLC_SEVERITY_INFO = 0,
    OR_RSLC_SEVERITY_WARNING = 1,
    OR_RSLC_SEVERITY_ERROR = 2
} OrRslcSeverity;

typedef enum OrRslcCategory {
    OR_RSLC_CATEGORY_IO = 0,          /* files, modules, output                     */
    OR_RSLC_CATEGORY_PREPROCESS = 1,  /* the preprocessor                           */
    OR_RSLC_CATEGORY_SYNTAX = 2,      /* lexer and parser                           */
    OR_RSLC_CATEGORY_SEMANTIC = 3,    /* types, scopes, shader contexts             */
    OR_RSLC_CATEGORY_EMIT = 4,        /* the .rslo or .slo emitter                  */
    OR_RSLC_CATEGORY_USAGE = 5,       /* API misuse, version, options               */
    OR_RSLC_CATEGORY_INTERNAL = 6,    /* a bug, an IR dump (OR_RSLC_FLAG_DUMP_IR)   */
    OR_RSLC_CATEGORY_RESOLUTION = 7,  /* symbol resolution (OR_RSLC_FLAG_RESOLUTION_INFO) */
    OR_RSLC_CATEGORY_MESSAGE = 8,     /* the preprocessor's #message                */
    OR_RSLC_CATEGORY_LANGUAGE = 9     /* the language level (the RSL 2.0 refusal)   */
} OrRslcCategory;

typedef enum OrRslcStream { /* where a command-line front end prints the record's text (today's oshader) */
    OR_RSLC_STREAM_STDERR = 0,
    OR_RSLC_STREAM_STDOUT = 1
} OrRslcStream;

typedef enum OrRslcAbort { /* which phase ended a compile early (a "fatal" error) */
    OR_RSLC_ABORT_NONE = 0,
    OR_RSLC_ABORT_PREPROCESS = 1, /* the preprocessor's fatal error (oshader: exit 1)     */
    OR_RSLC_ABORT_COMPILE = 2     /* the compiler's fatal error (oshader: exit 255)       */
} OrRslcAbort;

typedef enum OrRslcShaderType { /* the RSL shader kind of the produced object */
    OR_RSLC_SHADER_NONE = 0,
    OR_RSLC_SHADER_SURFACE = 1,
    OR_RSLC_SHADER_LIGHT = 2,
    OR_RSLC_SHADER_DISPLACEMENT = 3,
    OR_RSLC_SHADER_VOLUME = 4,
    OR_RSLC_SHADER_TRANSFORMATION = 5,
    OR_RSLC_SHADER_IMAGER = 6,
    OR_RSLC_SHADER_GENERIC = 7
} OrRslcShaderType;

/* The parameter type of the metadata: values equal common/rendererc.h's EVariableType (static_assert in the library). */
typedef enum OrRslcVariableType {
    OR_RSLC_TYPE_FLOAT = 0,
    OR_RSLC_TYPE_COLOR = 1,
    OR_RSLC_TYPE_VECTOR = 2,
    OR_RSLC_TYPE_NORMAL = 3,
    OR_RSLC_TYPE_POINT = 4,
    OR_RSLC_TYPE_MATRIX = 5,
    OR_RSLC_TYPE_QUAD = 6,
    OR_RSLC_TYPE_MPOINT = 7,
    OR_RSLC_TYPE_DOUBLE = 8,
    OR_RSLC_TYPE_STRING = 9,
    OR_RSLC_TYPE_INTEGER = 10
} OrRslcVariableType; /* the order of rendererc.h at b9dec4e5; a static_assert per value in the library pins it */

/* ---- option flags ---- */
#define OR_RSLC_FLAG_RESOLUTION_INFO 0x1u /* record symbol-resolution lines (oshader -ri)                  */
#define OR_RSLC_FLAG_DUMP_IR 0x2u         /* record the IR pass trace and dumps (oshader: OPENRENDER_DUMP_IR) */

/* ---- capabilities (FR-009) ---- */
typedef struct OrRslcCapabilities {
    uint32_t structSize;
    uint32_t apiVersion;           /* the library's OR_RSLC_API_VERSION                           */
    uint32_t formats;              /* bit (1u << OrRslcFormat): RSLO always; SLO with LLVM          */
    uint32_t compilableLanguages;  /* bit (1u << OrRslcLanguage): RSL1 only in 1.0.0                */
    uint32_t detectableLanguages;  /* RSL1 | RSL2                                                   */
    int32_t hasLLVM;               /* 1 when this image was built with the LLVM emitter            */
} OrRslcCapabilities;

OR_RSLC_API uint32_t orRslcApiVersion(void);
OR_RSLC_API OrStatus orRslcCapabilities(OrRslcCapabilities *out); /* fills min(out->structSize, sizeof) bytes */

/* ---- diagnostics (FR-017, FR-018) ---- */
typedef struct OrRslcDiagnostic {
    uint32_t structSize;
    OrRslcSeverity severity;
    OrRslcCategory category;
    OrRslcStream stream;
    const char *sourceName; /* the file or logical name the message refers to; "" if none       */
    uint32_t line;          /* 1-based; 0 when unknown                                         */
    uint32_t column;        /* 1-based; 0 when unknown (always 0 in 1.0.0)                     */
    const char *message;    /* the message alone                                               */
    const char *text;       /* the full line as oshader prints it, no trailing newline          */
} OrRslcDiagnostic;

/* Called on the compiling thread as each record is made, possibly while the library's internal lock is held.
 * The record and its strings are valid only during the call. The callback must not call orRslcCompile or
 * orRslcDetectLanguage (they return OR_STATUS_BAD_ARGUMENT if it does). */
typedef void (*OrRslcDiagnosticFn)(void *user, const OrRslcDiagnostic *diagnostic);

/* Copies diagnostic->text and a NUL into buffer (at most capacity bytes) and sets *needed to strlen(text) + 1. */
OR_RSLC_API OrStatus orRslcFormatDiagnostic(const OrRslcDiagnostic *diagnostic, char *buffer, size_t capacity,
                                            size_t *needed);

/* ---- options (FR-011, FR-013, FR-014, FR-016) ---- */
typedef struct OrRslcOptions {
    uint32_t structSize;
    const char *const *includeDirs;  /* searched in this order for #include (after the including file's directory   */
    size_t numIncludeDirs;           /* for a quoted include); no built-in directory, no environment variable        */
    const char *const *defines;      /* "SYMBOL" or "SYMBOL=VALUE"; OPENRENDER is always predefined                  */
    size_t numDefines;
    const char *const *shadeopDirs;  /* searched in this order for DSO shadeop modules; none when 0                  */
    size_t numShadeopDirs;
    OrRslcLanguage language;         /* AUTO (default), RSL1 (force), RSL2 (force: refused)                          */
    OrRslcFormat format;             /* RSLO (default when NONE) or SLO                                              */
    uint32_t flags;                  /* OR_RSLC_FLAG_*                                                               */
    uint32_t maxStoredDiagnostics;   /* records kept in the result; 0 = 1000; the callback sees every record         */
    const void *reserved0;           /* must be NULL: room for a host include provider (FR-013's seam)              */
} OrRslcOptions;

/* ---- session (FR-006, FR-007) ---- */
typedef struct OrRslcSessionDesc {
    uint32_t structSize;
    uint32_t apiVersion;            /* pass OR_RSLC_API_VERSION                                                      */
    const OrRslcOptions *defaults;  /* copied; NULL = all defaults                                                   */
    OrRslcDiagnosticFn callback;    /* optional                                                                      */
    void *callbackUser;
} OrRslcSessionDesc;

/* OR_STATUS_BAD_ARGUMENT when desc->apiVersion is 0. OR_STATUS_VERSION when desc->apiVersion's MAJOR is not one this library supports (the callback, if any, receives
 * one error record naming both versions); a newer MINOR than the library's is accepted with one warning record. */
OR_RSLC_API OrStatus orRslcSessionCreate(const OrRslcSessionDesc *desc, OrRslcSession **out);
OR_RSLC_API void orRslcSessionDestroy(OrRslcSession *session); /* NULL is a no-op; results outlive their session */

/* ---- input and output (FR-010) ---- */
typedef enum OrRslcInputKind { OR_RSLC_INPUT_PATH = 0, OR_RSLC_INPUT_MEMORY = 1 } OrRslcInputKind;
typedef struct OrRslcInput {
    uint32_t structSize;
    OrRslcInputKind kind;
    const char *path;        /* PATH: the source file (relative to the working directory if relative)             */
    const void *data;        /* MEMORY: the source bytes (need not be NUL-terminated)                              */
    size_t size;
    const char *name;        /* MEMORY: the logical name for diagnostics and #line; NULL = "<memory>"              */
} OrRslcInput;

typedef enum OrRslcOutputKind { OR_RSLC_OUTPUT_MEMORY = 0, OR_RSLC_OUTPUT_PATH = 1 } OrRslcOutputKind;
typedef struct OrRslcOutput {
    uint32_t structSize;
    OrRslcOutputKind kind;
    const char *path;        /* PATH: written only on success, atomically (a temporary in the same directory,
                                renamed); never created or left partial on failure                                 */
} OrRslcOutput;

/* ---- compile and detect ---- */
/* Returns OR_STATUS_OK when an object was produced; OR_STATUS_ERROR when the source has errors (the result holds the
 * diagnostics; any preprocessor error fails the compile, RISpec 3.2 B.4: see orRslcResultPreprocessErrors); OR_STATUS_UNSUPPORTED for a format or language level this library cannot produce (RSL 2.0, .slo
 * without LLVM, an unknown format), with a diagnostic; OR_STATUS_BAD_ARGUMENT, OR_STATUS_OUT_OF_MEMORY as named.
 * *out is set whenever the call got far enough to make a result (always, except BAD_ARGUMENT for a NULL out). */
OR_RSLC_API OrStatus orRslcCompile(OrRslcSession *session, const OrRslcOptions *options /* NULL = session's */,
                                   const OrRslcInput *input, const OrRslcOutput *output /* NULL = memory */,
                                   OrRslcResult **out);

/* Classifies the source (preprocessed with the options' includes and defines) without compiling it. *level is RSL1
 * or RSL2; for RSL2 the result holds one info record naming the first construct and its line. */
OR_RSLC_API OrStatus orRslcDetectLanguage(OrRslcSession *session, const OrRslcOptions *options,
                                          const OrRslcInput *input, OrRslcLanguage *level, OrRslcResult **out);

/* ---- result accessors (valid until orRslcResultRelease) ---- */
OR_RSLC_API OrStatus orRslcResultStatus(const OrRslcResult *result);
OR_RSLC_API OrRslcAbort orRslcResultAborted(const OrRslcResult *result);
OR_RSLC_API OrStatus orRslcResultObject(const OrRslcResult *result, const void **data, size_t *size); /* memory output */
OR_RSLC_API const char *orRslcResultShaderName(const OrRslcResult *result);   /* "" when no shader was produced */
OR_RSLC_API OrRslcShaderType orRslcResultShaderType(const OrRslcResult *result);
OR_RSLC_API OrRslcFormat orRslcResultFormat(const OrRslcResult *result);
OR_RSLC_API OrRslcLanguage orRslcResultLanguage(const OrRslcResult *result);  /* the detected level            */
OR_RSLC_API int32_t orRslcResultHasJitEntry(const OrRslcResult *result);       /* .slo only                     */
OR_RSLC_API void orRslcResultCounts(const OrRslcResult *result, uint32_t *errors, uint32_t *warnings,
                                    uint32_t *droppedDiagnostics);
/* The errors the preprocessor reported (included in errors above). Non-zero means the compile failed (OR_STATUS_ERROR) and
 * no object was written, even if the parser succeeded (RISpec 3.2 B.4: ANSI C preprocessor behaviour); oshader exits 2.
 * Preprocessing and parsing still ran to the end, so the diagnostics are complete. Preprocessor warnings never fail. When the parser also reported errors, this count still decides: the status is ERROR and oshader exits 2, not 3. */
OR_RSLC_API uint32_t orRslcResultPreprocessErrors(const OrRslcResult *result);
OR_RSLC_API size_t orRslcResultDiagnosticCount(const OrRslcResult *result);
OR_RSLC_API OrStatus orRslcResultDiagnostic(const OrRslcResult *result, size_t index, OrRslcDiagnostic *out);

/* ---- compile-time metadata (FR-022, FR-023): the content of spec 033's ShaderMetadata, per format ---- */
typedef enum OrRslcMetadataStatus {
    OR_RSLC_METADATA_FOUND = 0,       /* filled                                            */
    OR_RSLC_METADATA_NO_SHADER = 1    /* the compile produced no object: nothing is filled */
} OrRslcMetadataStatus;

typedef struct OrRslcShaderMetadata {
    uint32_t structSize;
    OrRslcMetadataStatus status;
    const char *format;          /* "rslo", "slo"                                                 */
    const char *typeName;        /* "surface", "light", ...                                       */
    const char *name;
    const char *formatVersion;   /* "" when the format's reader leaves it empty (.rslo)           */
    const char *languageVersion; /* "" for RSL 1 (FR-015)                                          */
    int32_t usedParameters;      /* -1 when the format's reader leaves it unset (.rslo)           */
    int32_t hasJitEntry;
    size_t numParameters;
    size_t numLocals;            /* 0 in 1.0.0 (the readers report none)                          */
} OrRslcShaderMetadata;

typedef struct OrRslcParameter {
    uint32_t structSize;
    const char *name;
    OrRslcVariableType type;
    const char *typeName;            /* as the file spells it                                     */
    const char *storage;             /* "uniform", "varying", ...                                 */
    int32_t arraySize;               /* 1 for a scalar                                            */
    int32_t output;
    const char *space;               /* "" when the format records none                           */
    const float *defaultFloats;      /* typed defaults, item after item (.rslo)                   */
    size_t numDefaultFloats;
    const char *const *defaultStrings; /* string defaults, "NULL" for an item with no string     */
    size_t numDefaultStrings;
    int32_t hasTypedDefault;         /* .rslo 1, .slo 0                                           */
    const char *defaultText;         /* .slo: the stored text; .rslo: ""                          */
} OrRslcParameter;

OR_RSLC_API OrStatus orRslcResultMetadata(const OrRslcResult *result, OrRslcShaderMetadata *out);
OR_RSLC_API OrStatus orRslcResultParameter(const OrRslcResult *result, size_t index, OrRslcParameter *out);
OR_RSLC_API OrStatus orRslcResultLocal(const OrRslcResult *result, size_t index, OrRslcParameter *out);

OR_RSLC_API void orRslcResultRelease(OrRslcResult *result); /* NULL is a no-op */

OR_EXTERN_C_END

#endif /* OPENRENDER_RSLCOMPILE_H */
```

## Behaviour the header states (and the tests pin)

| Rule | Test |
|---|---|
| Path/memory in x path/memory out give the same bytes; equal to `oshader`'s and to the guards' | `Compiler_Bytes137` (SC-001) |
| No file is created for memory output; a failed path output leaves no file | `Compiler_NoPartialOutput` |
| `orRslcCompile` never ends the process; a failure is a status + records; the next compile works | `Compiler_NoExitCorpus` (SC-006) |
| The n-th compile equals a fresh-process compile | `Compiler_OrderIndependence` (SC-004) |
| Independent sessions on 4 threads equal the serial results | `Compiler_Concurrency` (FR-020) |
| Capabilities: `slo` only with LLVM; `RSL1` compilable, `RSL2` detectable | `Compiler_Capabilities` (SC-010) |
| MAJOR mismatch refused, newer MINOR accepted | `Compiler_ApiVersion` (SC-009) |
| The header compiles alone as strict C17 and with `-Wall -Wextra -Werror`, names no internal header | `Compiler_HeaderStrictC17` |
| Records' `text` equals `oshader`'s output lines | `Oshader_Transcript` (SC-007) |
| The metadata equals `describeShaderFile`; the mirror has no one-sided field | `Compiler_MetadataEqualsReader`, `Compiler_MetadataMirror` (SC-005) |

## Exported symbols

Exactly the `orRslc*` functions above. `exports.txt` (macOS) lists `_orRslc*`; on Linux the declarations carry
`OR_RSLC_API` and everything else is hidden. `Compiler_SymbolTable` enforces it.
