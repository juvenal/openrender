# Contract: `RSLShade.h`, the C API (API 1.0.0)

- **Language.** Strict C17 with C linkage.
- **Includes.** `orplugin.h` (`OrStatus`, `OR_ABI_VERSION`, `OR_VISIBLE`, `OR_DECLARE_HANDLE`), `<stddef.h>` and `<stdint.h>`, and nothing else.
- **Types named.** No openRender-internal type is named (FR-004, FR-007).
- **Exports.** Every function is `OR_RSLS_API` (`OR_VISIBLE`) and is exported. Nothing else of the library is exported (`Shade_SymbolTable`).

The names below are the contract. Field order inside a struct is the ABI: `structSize` comes first, and new fields are only appended within a MAJOR.

**Structs (decided at the Phase 5 test approval).**
- A caller sets `structSize` to the size of the struct it compiled against. The library reads a caller's struct and writes a library-filled one only up to `min(structSize, its own size)` bytes, for every such struct (`OrRslsCapabilities`, `OrRslsDiagnostic`, and the structs the caller fills), and never rewrites the caller's `structSize`.
- A member past the caller's `structSize` is absent (a host function) or has its documented default (the preview settings). A `structSize` of 0 is refused with `OR_STATUS_BAD_ARGUMENT`, and so is one that cannot hold what the call needs: a session description needs `structSize` and `apiVersion` (8 bytes); a nested table needs its own `structSize` (4 bytes).
- `OrRslsField` and `OrRslsOutput` are the one exception: they are element types of arrays the caller lays out, have no `structSize`, and are fixed within a MAJOR. The header says so.
- Enumerations are plain C enums, 4 bytes wide (open: a value newer than the header may come back). A field that holds bits is a `uint32_t`.
- `tests/rslshade/test_api.cpp` pins the size of every struct and the offset of the members of the three nested ones (LP64, macOS arm64 and Linux x86_64 agree).

## Version

```c
#define OR_RSLS_API_VERSION_MAJOR 1
#define OR_RSLS_API_VERSION_MINOR 0
#define OR_RSLS_API_VERSION_PATCH 0
#define OR_RSLS_API_VERSION OR_ABI_VERSION(OR_RSLS_API_VERSION_MAJOR, OR_RSLS_API_VERSION_MINOR, OR_RSLS_API_VERSION_PATCH)
/* Version history (single source; the developer guide quotes it, Shade_DocPaths compares):
 *   1.0.0  first version: sessions, loading .rslo/.slo from a path or memory, instances, scenes of light
 *          instances, grid and point-set evaluation of surface, displacement and light shaders, the host table
 *          (attributes, options, renderer information, coordinate systems, texture files and images).
 *   Unstable within 1.x until the milestone closes (as the compiler API): a MINOR step may break, and says so. */
OR_RSLS_API uint32_t orRslsApiVersion(void);
```

The header's opening comment states the one rule about the process as a whole, in these words (the full text is at `orRslsSessionDestroy`, below):

```c
/* One process, one at a time: in a program that also renders with openRender, destroy every session before RiBegin. */
```

`orRslsSessionCreate` checks the caller's `apiVersion` with `checkPluginVersion`'s quiet overload (spec 043, R14 there). No second check is written.
- A different MAJOR gives `OR_STATUS_VERSION` and a record naming both versions.
- A newer MINOR than the library's gives `OR_STATUS_OK` and one warning record.

## Capabilities

```c
typedef struct OrRslsCapabilities {
    uint32_t structSize;
    uint32_t apiVersion;
    uint32_t formats;        /* OR_RSLS_FORMAT_RSLO (always) | OR_RSLS_FORMAT_SLO (JIT build only) */
    uint32_t shaderTypes;    /* OR_RSLS_TYPE_SURFACE | _DISPLACEMENT | _LIGHT */
    uint32_t batchShapes;    /* OR_RSLS_SHAPE_GRID | OR_RSLS_SHAPE_POINTS */
    uint32_t features;       /* bits of OrRslsFeature that are offered: 1.0 offers none of the reserved ones */
    int32_t  hasJit;
    uint32_t maxGridSizeLimit;   /* 100000 */
    uint32_t defaultMaxGridSize; /* 256 */
} OrRslsCapabilities;
OR_RSLS_API OrStatus orRslsCapabilities(OrRslsCapabilities *out); /* fills min(out->structSize, sizeof) bytes */

typedef enum OrRslsFeature {          /* open enumeration; a reserved feature asked for is OR_STATUS_UNSUPPORTED naming it */
    OR_RSLS_FEATURE_NETWORKS   = 1u << 0,  /* Pattern nodes, reference parameters (spec 034): reserved */
    OR_RSLS_FEATURE_CLOSURES   = 1u << 1,  /* closure trees, Bxdf (spec 035): reserved */
    OR_RSLS_FEATURE_RAYS       = 1u << 2,  /* a host ray service: reserved */
    OR_RSLS_FEATURE_VOLUME     = 1u << 3,  /* volume, imager, transformation shaders: reserved */
    OR_RSLS_FEATURE_AREALIGHTS = 1u << 4,  /* AreaLightSource emitters: reserved */
    OR_RSLS_FEATURE_ENV_MEMORY = 1u << 5   /* environment and shadow maps from memory: reserved */
} OrRslsFeature;
```

## Diagnostics

```c
typedef enum OrRslsSeverity { OR_RSLS_ERROR = 0, OR_RSLS_WARNING = 1, OR_RSLS_INFO = 2 } OrRslsSeverity;
typedef enum OrRslsCategory {
    OR_RSLS_CAT_LOAD, OR_RSLS_CAT_BIND, OR_RSLS_CAT_PARAMETER, OR_RSLS_CAT_EVALUATE, OR_RSLS_CAT_SERVICE,
    OR_RSLS_CAT_TEXTURE, OR_RSLS_CAT_VERSION, OR_RSLS_CAT_USAGE, OR_RSLS_CAT_INTERNAL, OR_RSLS_CAT_ENGINE
} OrRslsCategory;
typedef struct OrRslsDiagnostic {
    uint32_t structSize;
    OrRslsSeverity severity;
    OrRslsCategory category;
    int32_t engineCode;      /* the engine's EErrorCode for category ENGINE, else 0 */
    const char *object;      /* logical name of the shader or instance concerned, or "" */
    const char *message;     /* the engine's text unchanged for ENGINE; the library's own otherwise */
} OrRslsDiagnostic;          /* strings valid for the duration of the callback, or as long as the result that stores it */
typedef void (*OrRslsDiagnosticFn)(void *user, const OrRslsDiagnostic *diagnostic);

OR_DECLARE_HANDLE(OrRslsResult);   /* per call: the stored diagnostics (capped) and the dropped count; the status is the call's return value */
OR_RSLS_API size_t   orRslsResultDiagnosticCount(const OrRslsResult *r);
OR_RSLS_API OrStatus orRslsResultDiagnostic(const OrRslsResult *r, size_t index, OrRslsDiagnostic *out);
OR_RSLS_API size_t   orRslsResultDroppedCount(const OrRslsResult *r);
OR_RSLS_API void     orRslsResultRelease(OrRslsResult *r);  /* NULL is a no-op */
```

- Every call with an `OrRslsResult **result` parameter takes it optional. When the pointer is non-null, the call stores a result that the caller releases, also when the call failed. The status of a call is its return value: the result has no status accessor, only its records and the count dropped.
- The scene calls (`orRslsSceneCreate`, `orRslsSceneAddLight`, `orRslsSceneClear`, `orRslsSceneRelease`) have no `result` parameter: their failures reach the session's callback, and their status is the return value.
- For category `ENGINE` the message is the engine's text unchanged, a trailing newline included. (The engine cuts a report at 512 bytes before it reaches any sink; the library's own records have no limit.)
- The session callback sees every record as it happens.
- The library never writes to stdout or stderr.

### Output of the engine and of shaders (approved by the coordinator at Phase 10, with E12; `Shade_NoStdStreams`)

The engine prints from three places that no `error()` call reaches: a shader's `printf()` (the engine writes the formatted line to stdout), a shader's `debug()` (the engine writes the text `Debug` and a newline to stderr) and the JIT's `llvm::errs()` ("JIT session error", reached when LLVM refuses a module). FR-024 says nothing of the library reaches stdout or stderr, so the rule is:

1. **A record, never a stream.** What the engine prints during a call of the library is delivered as a record of category `OR_RSLS_CAT_ENGINE`, severity `OR_RSLS_INFO` (a shader's `printf()` and `debug()`) or `OR_RSLS_WARNING` (the JIT's own message), message = the printed text unchanged (a `printf` line carries its trailing newline, as an engine `error()` text does), through the session's callback and the call's result like any other record. The engine's three print sites are re-pointed at the thread-local sink of `libRIBCommon`'s diagnostics (E12 in `engine-changes.md`, built on `installThreadDiagnosticSink` where that fits, not beside it: null by default, where the sites write to stdout and stderr exactly as today, so the renderer's every image, file and shader byte is unchanged).
2. **The documented exception**, stated in the guide and `engine-changes.md`: the engine's developer switches, `OPENRENDER_DUMP_JIT_IR` and `ORENDER_INSTR_LEVEL`, still write to stderr when the host sets them; the library's own code reads neither, `Shade_NoEnvironment` scans for it, and `Shade_NoStdStreams` sets neither.
3. A sink is never left installed when a call ends: an RAII guard removes it on every exit, an exception included.
4. A host that wants a shader's `printf()` on its console reads the records; a host that wants none ignores the records of category `ENGINE` and severity `INFO` in its callback (the API has no severity filter).

## Host service table

```c
typedef enum OrRslsQueryStatus { OR_RSLS_FOUND, OR_RSLS_NOT_FOUND, OR_RSLS_TYPE_MISMATCH, OR_RSLS_UNAVAILABLE } OrRslsQueryStatus;
typedef enum OrRslsValueType { OR_RSLS_VALUE_FLOAT, OR_RSLS_VALUE_TRIPLE, OR_RSLS_VALUE_MATRIX, OR_RSLS_VALUE_STRING } OrRslsValueType;
typedef enum OrRslsScope { OR_RSLS_SCOPE_ATTRIBUTE, OR_RSLS_SCOPE_OPTION, OR_RSLS_SCOPE_RENDERERINFO } OrRslsScope;

typedef struct OrRslsValue {          /* filled by the host */
    uint32_t structSize;
    OrRslsQueryStatus status;
    OrRslsValueType type;              /* the type of the stored value */
    uint32_t count;                    /* floats, or strings */
    const float *floats;               /* valid until the evaluation call that asked returns */
    const char *const *strings;
} OrRslsValue;

typedef struct OrRslsMatrixAnswer {   /* filled by the host */
    uint32_t structSize;
    OrRslsQueryStatus status;
    float from[16], to[16];            /* column-major; `from` takes points of the named system into camera space; `to` its inverse */
    int32_t hasShutterClose;           /* 1: from1/to1 are the shutter-close key (a moving system) */
    float from1[16], to1[16];
} OrRslsMatrixAnswer;

typedef enum OrRslsSampleType { OR_RSLS_SAMPLE_U8, OR_RSLS_SAMPLE_U16, OR_RSLS_SAMPLE_F32 } OrRslsSampleType;
typedef struct OrRslsImageInfo {
    uint32_t structSize;
    uint32_t width, height, channels;  /* channels 1..4 (as the engine's synthesized textures) */
    OrRslsSampleType sampleType;
} OrRslsImageInfo;

typedef struct OrRslsHostServices {
    uint32_t structSize;
    void *user;
    void (*getAttribute)(void *user, OrRslsScope scope, const char *name, OrRslsValueType expected, OrRslsValue *out);
    void (*getMatrix)(void *user, const char *name, OrRslsMatrixAnswer *out);       /* named systems the library does not answer */
    int32_t (*resolveTexture)(void *user, const char *name, char *path, size_t capacity); /* 1: path written */
    int32_t (*describeImage)(void *user, const char *name, OrRslsImageInfo *out);       /* 1: the host holds this image */
    int32_t (*readImage)(void *user, const char *name, void *dest, size_t rowStride);   /* level 0, top row first */
    void *reservedRays[4];             /* must be NULL in 1.0 (a non-NULL one is refused at session creation) */
} OrRslsHostServices;
```

**Rules.**
0. **Reserved rays.** A non-NULL `reservedRays` entry is refused at `orRslsSessionCreate`: `OR_STATUS_BAD_ARGUMENT` and a record of category `USAGE` naming `reservedRays`. An entry past the `structSize` the caller gave is not read. With the members NULL every trace misses.
1. Every member is optional. A missing member answers `UNAVAILABLE`, and the shader builtin degrades as the engine does with no services (not found, one warning per kind per process, as a record).
2. Lifetime: an answer is valid until the evaluation call that asked returns (spec 026).
3. Thread safety: callbacks run on the caller's thread and possibly on several threads at once (threading B).
4. No re-entry: a callback (one of the host's five, or a diagnostic callback) that calls any `orRsls*` function that can take a lock or change state on the same thread gets `OR_STATUS_ERROR` plus a record, and the outer call continues. A release (`orRslsShaderRelease`, `orRslsInstanceRelease`, `orRslsSessionDestroy`) is refused and does nothing. The status-free readers (`orRslsApiVersion`, `orRslsCapabilities`, the `orRslsResult*` readers, `orRslsShaderName`, `Type`, `Format`, `ContentHash`, `ParameterCount`) take no lock and are allowed. A host callback that throws a C++ exception does not unwind through the library: the library catches it, answers the service as `UNAVAILABLE` (a read or a path: failed) and records one `OR_RSLS_CAT_SERVICE` warning.
5. Refusal: a stored type the shader cannot take is `TYPE_MISMATCH` (spec 026's rule: Triple against more than 3 floats, Matrix against more than 16, string against non-string). The destination is untouched and the builtin returns 0. For the host's `getAttribute` answers the library is stricter than the renderer where the engine would otherwise write past its destination: a float destination takes one float and a string destination one string, so `count > 1` is a `TYPE_MISMATCH` too, and a `FOUND` answer with a count of 0 or a null pointer is `NOT_FOUND`.
6. Which systems the library answers itself (`OrRslsMatrixAnswer` is a meaning mirror of `MatrixAnswer`, checked by `Shade_MatrixMirror`):
   - `current` and `camera`: identity;
   - `world`, `object`, `shader`, `light`: from the evaluation's transforms and the bound instances;
   - colour spaces: the engine's own.
   The host's `getMatrix` is asked for every other name, at shade time and at bind time.
7. Textures (the description is checked before anything is allocated: a width or height of 0 or above INT_MAX, a channel count outside 1 to 4, an unknown sample type, or a level 0 of more than 1 GiB (the product is computed in 64 bits) is refused with one `OR_RSLS_CAT_TEXTURE` record naming the image, `readImage` is not called and the engine's substitute is used): `describeImage` is asked first. When it answers 1, `readImage` fills a library-owned buffer once, and the engine builds the mip levels and filters as for a decoded PNG or EXR file. Otherwise `resolveTexture` gives a path. Otherwise the name is used as a path.
   - A name is loaded once per session.
   - Environment and shadow maps come from files only in 1.0. A name the host holds in memory and a shader uses as an environment or shadow map gets one `OR_RSLS_CAT_TEXTURE` record naming `OR_RSLS_FEATURE_ENV_MEMORY`, status `OR_STATUS_OK`, and the engine's substitute.
8. Locks: the library calls host callbacks while it holds internal locks (the arena lock during a `.rslo` parse, a bind's init and a texture synthesis; the texture system's load lock), and a diagnostic callback runs under them as well. A callback must therefore not wait for anything that a thread inside an `orRsls*` call holds or will release, and must not call the library (rule 4). The library checks the re-entry flag before it takes any lock, so a re-entering callback is refused, not deadlocked. `describeImage` and `readImage` run before the arena lock is taken.

## Threads (decided at the Phase 5 test approval)

- A **session** and a loaded **shader** may be used from several threads at once; the library serialises what it must.
- An **instance** takes one evaluation at a time: a second, concurrent evaluation of the same instance is refused with `OR_STATUS_BAD_ARGUMENT`.
- A **scene** may be read by concurrent evaluations. Changing a scene that is in use, or releasing any handle that is in use, is the caller's error.
- A **result** belongs to one thread at a time.
- Host callbacks run on the thread that called the library (rule 3 above).

## Handles and allocation failure (Phase 10, T141, T142; approved by the coordinator)

**Handles are opaque values, not addresses.** A session, loaded shader, instance or scene handle packs a kind, a slot index and a generation (`api/handles.h`) and is resolved through a table at every entry: a stale handle is never dereferenced, whatever happens to the memory the object had. A released handle's slot goes back to a free list with its generation bumped, so a handle value is never the value of an earlier handle, and the table grows with the number of LIVE handles, not with the number of create and release cycles. Readers take no lock (slots live in chunks that are never freed; every field read is an atomic); creating and releasing a handle take one mutex. The generation is 32 bits and wraps: after 2^32 reuses of one slot a handle released that long ago names the slot's current object again (a program that holds one handle at a time and cycles it 4 billion times can see it; nothing else can). The library is built for 64-bit targets only (a handle is 64 bits wide). Releasing a handle while another thread uses it stays the caller's error (Threads, above).

**A refused handle is a failure with a record.** A call that gets a handle that is not live (released, never made, of another kind, or a child of a destroyed session) returns `OR_STATUS_BAD_ARGUMENT` and, when it was given a `result` pointer, stores a result with one record (category `USAGE`) that names the entry and says why. The session's diagnostic callback is NOT called for it (the session may be gone, and with it the caller's `user`). A scene call has no result parameter: a scene of a destroyed session has nowhere to put a record, and the status alone says it. A release function given a stale handle does nothing.

**Allocation failure.** The library's own code (`api/`, `adapter/`) reports a failed allocation as `OR_STATUS_OUT_OF_MEMORY`, hands back no handle, and leaves the session usable; no exception crosses the C boundary (every entry catches). Inside the engine's `.rslo` load, bind and evaluation a `std::bad_alloc` unwinds to the library's entry with no library or engine lock held and the arena restored (RAII), and the result is the same status. **LLVM is built without exceptions**: an allocation failure inside LLVM (a `.slo` load, the first evaluation of a `.slo`, which compiles it) ends the process, as `COMPILER_LIBRARY.md` already says of the compiler; the test of allocation failure does not inject while LLVM runs. Engine paths that need more than a small RAII repair are listed in `validation.md` section 27 as limits and are not rewritten.

## Session

**Beside a renderer (O-11).** Every session must be destroyed, with every handle of it released, before `RiBegin`, in every build. The comment at `orRslsSessionDestroy` is the header text.

```c
OR_DECLARE_HANDLE(OrRslsSession);
typedef struct OrRslsPreviewSettings {
    uint32_t structSize;
    float shutterOpen, shutterClose;   /* 0, 1 */
    int32_t perspective;               /* 1 */
    float imagePlane, dxdPixel;        /* 1, 1/256 */
    float clipNear, clipFar;           /* C_EPSILON, C_INFINITY */
    float worldBmin[3], worldBmax[3];  /* (-1,-1,-1), (1,1,1) */
} OrRslsPreviewSettings;
typedef struct OrRslsSessionDesc {
    uint32_t structSize;
    uint32_t apiVersion;               /* OR_RSLS_API_VERSION */
    const OrRslsHostServices *host;    /* copied; NULL = no host answers */
    const OrRslsPreviewSettings *preview; /* copied; NULL = defaults above */
    const char *const *shadeopDirs; size_t numShadeopDirs; /* the only shadeop search; no environment */
    uint32_t maxGridSize;              /* 0 = 256; 128..100000 */
    uint32_t maxConcurrentEvaluations; /* 0 = 8; 1..256 */
    uint64_t textureMemory;            /* bytes; 0 = the renderer's default; clamped to INT_MAX (the texture system's budget is an int) */
    uint64_t seed;                     /* the default sampling seed */
    OrRslsDiagnosticFn diagnostic; void *diagnosticUser;
    uint32_t maxStoredDiagnostics;     /* 0 = 1000 */
} OrRslsSessionDesc;
OR_RSLS_API OrStatus orRslsSessionCreate(const OrRslsSessionDesc *desc, OrRslsSession **out, OrRslsResult **result);
/* NULL is a no-op. The session's shaders, instances and scenes then fail every call but their release function, and its
 * memory is freed when the last of them is released.
 *
 * In a program that also renders with openRender (RiBegin/RiEnd): destroy EVERY session, and release every shader,
 * instance and scene of it, before RiBegin, on every thread and in every build of openRender. No session may exist
 * between RiBegin and RiEnd; create a new one after RiEnd. The library cannot detect a breach, and the behaviour is then
 * undefined. Sessions do not limit each other: any number may exist and run at once while no renderer session is active. */
OR_RSLS_API void     orRslsSessionDestroy(OrRslsSession *s);
```

## Loading

```c
typedef enum OrRslsFormat { OR_RSLS_FORMAT_AUTO = 0, OR_RSLS_FORMAT_RSLO = 1, OR_RSLS_FORMAT_SLO = 2 } OrRslsFormat;
typedef enum OrRslsShaderType { OR_RSLS_TYPE_SURFACE = 1, OR_RSLS_TYPE_DISPLACEMENT = 2, OR_RSLS_TYPE_LIGHT = 4 } OrRslsShaderType;
OR_DECLARE_HANDLE(OrRslsShader);
OR_RSLS_API OrStatus orRslsShaderLoadFile(OrRslsSession *s, const char *path, OrRslsFormat format,
                                         OrRslsShader **out, OrRslsResult **result);
OR_RSLS_API OrStatus orRslsShaderLoadMemory(OrRslsSession *s, const char *logicalName, const void *bytes, size_t length,
                                           OrRslsFormat format, OrRslsShader **out, OrRslsResult **result);
OR_RSLS_API void     orRslsShaderRelease(OrRslsShader *sh);
OR_RSLS_API const char      *orRslsShaderName(const OrRslsShader *sh);
OR_RSLS_API OrRslsShaderType orRslsShaderType(const OrRslsShader *sh);
OR_RSLS_API OrRslsFormat     orRslsShaderFormat(const OrRslsShader *sh);
OR_RSLS_API uint64_t         orRslsShaderContentHash(const OrRslsShader *sh);
```

- **Bytes.** The bytes are copied. No file is created.
- **Format detection.** `AUTO` detects the format from the bytes: `#!version` means `.rslo`, the bitcode magic means `.slo`.
- **Refusals:**
  - a `.slo` in a JIT-less build: `OR_STATUS_UNSUPPORTED`, naming the format;
  - a missing or unreadable `.rslo` stamp: `OR_STATUS_UNSUPPORTED` (unsupported version) or `OR_STATUS_BAD_ARGUMENT` (no stamp);
  - a `.slo` that yields no JIT entry: `OR_STATUS_ERROR`;
  - an unresolved shadeop: `OR_STATUS_ERROR`, with the engine's record;
  - a shader of a type other than surface, displacement or light: `OR_STATUS_UNSUPPORTED`.
- **Reloading.** A second load under the same logical name is a different shader (US1.3).

## Parameters

```c
typedef enum OrRslsVarType { OR_RSLS_VAR_FLOAT, OR_RSLS_VAR_COLOR, OR_RSLS_VAR_POINT, OR_RSLS_VAR_VECTOR,
                             OR_RSLS_VAR_NORMAL, OR_RSLS_VAR_MATRIX, OR_RSLS_VAR_STRING } OrRslsVarType;
typedef struct OrRslsParameter {
    uint32_t structSize;
    const char *name;
    OrRslsVarType type;
    int32_t varying;            /* 1 varying, 0 uniform */
    uint32_t arraySize;         /* 0 scalar */
    int32_t output;
    const char *space;          /* "" when none */
    uint32_t numFloats;         /* default values: channels x max(arraySize, 1) floats, colour channels = 3 today (D18) */
    const float *defaultFloats;
    uint32_t numStrings;
    const char *const *defaultStrings;
} OrRslsParameter;              /* strings valid as long as the shader */
OR_RSLS_API size_t   orRslsShaderParameterCount(const OrRslsShader *sh);
OR_RSLS_API OrStatus orRslsShaderParameter(const OrRslsShader *sh, size_t index, OrRslsParameter *out);
```

The fields are filled from the engine's description of the loaded shader, not through `libRSLInfo`. They equal `RSLCompile.h`'s metadata of the same object for the fields both have (`Shade_ParametersEqualCompiler`).

## Instances

```c
typedef enum OrRslsRole { OR_RSLS_ROLE_SURFACE = 1, OR_RSLS_ROLE_DISPLACEMENT = 2, OR_RSLS_ROLE_LIGHT = 4 } OrRslsRole;
OR_DECLARE_HANDLE(OrRslsInstance);
typedef struct OrRslsBindOptions {
    uint32_t structSize;
    uint64_t instanceKey;       /* 0 = mix(session seed, content hash, role, ordinal): the ordinal is the n-th instance created from this loaded shader */
    uint32_t features;          /* must be 0 in 1.0; a reserved feature is OR_STATUS_UNSUPPORTED */
    float from[16];             /* the instance's "shader" space (shader to camera) at bind time; all zero = identity */
    const float *from1;         /* the shutter-close key, or NULL (static) */
} OrRslsBindOptions;
OR_RSLS_API OrStatus orRslsInstanceCreate(OrRslsShader *sh, OrRslsRole role, const OrRslsBindOptions *options,
                                         OrRslsInstance **out, OrRslsResult **result);
OR_RSLS_API OrStatus orRslsInstanceSetFloats(OrRslsInstance *in, const char *name, OrRslsVarType type,
                                            uint32_t channels, uint32_t arrayLength, const float *values, OrRslsResult **result);
OR_RSLS_API OrStatus orRslsInstanceSetStrings(OrRslsInstance *in, const char *name, uint32_t arrayLength,
                                             const char *const *values, OrRslsResult **result);
OR_RSLS_API OrStatus orRslsInstanceSetTransform(OrRslsInstance *in, const float from[16], const float *from1 /* NULL: static */,
                                               OrRslsResult **result); /* a re-bind: see below */
OR_RSLS_API void     orRslsInstanceRelease(OrRslsInstance *in);
```

- **Binding.** The instance is bound through `ShadingSystem::bind` with a one-layer group.
- **Refused with `OR_STATUS_BAD_ARGUMENT` and a record naming both:**
  - a role that is not the shader's type;
  - an unknown name;
  - a type, channel count (3 for colour, point, vector and normal; 16 for matrix) or array length that is not the parameter's;
  - an output parameter.
- **Transform.** The `from` of the bind options is the instance's `"shader"` space, the `CXform` given to `ShadingSystem::bind`. A light's position and the bind-time defaults written in a named space (for example `point "shader" (0,0,0)`) are evaluated with it at bind.
  - `orRslsInstanceSetTransform` is therefore a **re-bind**: the instance is bound again with the new transform, keeps its instance key, and has its parameter values applied again in the order they were set. It is refused with `OR_STATUS_BAD_ARGUMENT` while the instance is in use.
- **Space of the values.** Point, vector and normal values given to `orRslsInstanceSetFloats` are in the instance's `"shader"` space. They are converted to camera space by the engine's own parameter-list rule, as RIB parameter values are at a shader statement. Matrix values are taken the same way.
- **Categories.** Setting a light's `__category` runs `createCategories()` again, as the renderer does after a light statement's parameters (gotcha 40, GitHub #199).

## Scene

```c
OR_DECLARE_HANDLE(OrRslsScene);
OR_RSLS_API OrStatus orRslsSceneCreate(OrRslsSession *s, OrRslsScene **out);
OR_RSLS_API OrStatus orRslsSceneAddLight(OrRslsScene *sc, OrRslsInstance *light);  /* role LIGHT, same session */
OR_RSLS_API void     orRslsSceneClear(OrRslsScene *sc);
OR_RSLS_API void     orRslsSceneRelease(OrRslsScene *sc);
```

Lights run in the order they were added, through the engine's own light path. The API does not say how the engine runs a light (FR-023).

## Evaluation

```c
typedef enum OrRslsShape { OR_RSLS_SHAPE_GRID = 1, OR_RSLS_SHAPE_POINTS = 2 } OrRslsShape;
typedef struct OrRslsField { const void *data; uint32_t stride; } OrRslsField; /* stride in elements of the field's type: 0 = one value for all, else at least the width (3 or 1) */
typedef struct OrRslsBatch {
    uint32_t structSize;
    OrRslsShape shape;
    uint32_t numPoints, gridU, gridV;
    OrRslsField P, N, Ng, I, u, v, du, dv, s, t, dPdu, dPdv, time, dPdtime, Cs, Os; /* float; P required */
    OrRslsField sampleKey;      /* uint64_t; optional */
    uint64_t seed, batchId;
    float objectToCamera[16];   /* the "object" space; identity when all zero */
    const float *objectToCamera1; /* shutter-close key or NULL */
    float worldToCamera[16];    /* the "world" space; identity when all zero */
} OrRslsBatch;
typedef struct OrRslsOutput { const char *name; float *dest; uint32_t floatsPerPoint; } OrRslsOutput; /* an output parameter */
typedef struct OrRslsOutputs {
    uint32_t structSize;
    float *Ci, *Oi;             /* surface: 3 floats per point */
    float *P, *N;               /* displacement */
    float *L, *Cl, *Ol;         /* light (L points from the light toward the point, as the light shader leaves it) */
    const OrRslsOutput *extra; size_t numExtra;
} OrRslsOutputs;
typedef struct OrRslsEvaluation {
    uint32_t structSize;
    OrRslsInstance *surface;      /* or NULL */
    OrRslsInstance *displacement; /* or NULL; runs first when both are given */
    OrRslsInstance *light;        /* evaluate one light alone; exclusive with surface/displacement */
    const OrRslsScene *scene;     /* lights for the surface; NULL = none */
} OrRslsEvaluation;
OR_RSLS_API OrStatus orRslsEvaluate(OrRslsSession *s, const OrRslsEvaluation *what, const OrRslsBatch *batch,
                                   OrRslsOutputs *outputs, OrRslsResult **result);
```

**Rules.**
- **Size.** `numPoints` is between 1 and the session's `maxGridSize`, refused beyond it (never chunked).
- **Grid.** For a grid, `gridU * gridV == numPoints`, and `Du`/`Dv`/`area` follow from the grid.
- **Point set.** A point set has no derivatives, so filtered lookups have a zero footprint and `calculatenormal` degrades as in the engine.
- **Instances in use.** An instance in use by another concurrent evaluation is refused.
- **What is evaluated.** A surface and/or a displacement (a displacement first when both are given), over a scene of lights (`scene`, `NULL` = none); or one light alone (`light`), which is exclusive with `surface`, `displacement` and `scene` (`OR_STATUS_BAD_ARGUMENT`). A light of another session, an instance that is not a light, a scene of another session and a scene or light that is not a handle are `OR_STATUS_BAD_ARGUMENT`. Nothing is refused as unsupported.
- **Lights run in the order they were added, through the engine's own light path** (`illuminance`; the light shader's `illuminate` and `solar` blocks, `Cl`, `Ol`, `__category`, `__nondiffuse`, `__nonspecular`, `lightsource()` and a traced `shadow()` with no tracer behave as the engine's do). A surface evaluated with no scene runs no light and its `illuminance` body does not run. A light's `__category` set after its other values reaches `createCategories()` again (GitHub #199). A light bound with a transform (`OrRslsBindOptions.from`) has that "shader" space: its default `point "shader" (0,0,0)` is the transform's origin.
- **A light alone** is run through the library's probe surface (`src/libshader/shade/probe/rsls_lightprobe.sl`, embedded): `L`, `Cl` and `Ol` (3 floats a point) where the probe's `illuminance` ran, the light's own values (a light with several illuminate blocks gives the FIRST block: the engine's light path gives the loop one run, measured with the oracle); where it did not (an ambient light: no illuminate block; a point outside a spot's cone) `L` = 0, `Cl` = `ambient()` and `Ol` = (1, 1, 1), the opacity of a light whose shader never sets it.
- **Scenes** (`orRslsSceneCreate`, `AddLight`, `Clear`, `Release`; no result: failures go to the session's callback). A scene holds each light it was given, together with the instance handle it came from: the caller may release its handle and the scene keeps the light (the shader, the engine instance and its transform live until the scene is cleared or released); a value or a transform set on the handle later is seen by the scene. A light may be used by any number of evaluations at once. **Setting a value or the transform of a light while an evaluation uses it is refused** (`OR_STATUS_BAD_ARGUMENT`, a record saying the light is in use), as for a surface instance in use; changing a scene (`AddLight`, `Clear`) while an evaluation uses it is the caller's error. A scene keeps the session's memory alive: releasing it after `orRslsSessionDestroy` is safe.
- **Named outputs** (`extra`, `numExtra`) read `output` parameters of the **surface** after the run: per point, `floatsPerPoint` floats (the parameter's own count: 1, 3 or 16), a uniform output repeated for every point, an output the shader never wrote at its default. A name that is not a parameter of the surface, a parameter that is not an `output`, a string or array output, a `floatsPerPoint` other than the parameter's (a buffer too small or too large for it), a `NULL` buffer or name, `numExtra` with no array, and named outputs asked of a displacement alone or a light alone (they have no surface to read) are `OR_STATUS_BAD_ARGUMENT` with a record naming the output; a refused set writes nothing at all (neither the named buffers nor `Ci`, `Oi`, `P`, `N`, `L`, `Cl`, `Ol`).
- **The descriptors are checked before any array is read.** `numPoints` (1 to `maxGridSize`, `gridU * gridV` in 64 bits), the shape, every field's stride (0, or at least the width) and its data (required for `P`, none with a stride), the outputs asked for (`Ci`/`Oi` need a surface, `P`/`N` a displacement, `L`/`Cl`/`Ol` a light). A refusal is `OR_STATUS_BAD_ARGUMENT` with a record naming the member, and nothing of the caller's arrays is read or written.
- **What a batch omits is the engine's own** (the presence protocol, validation.md section 20): see the comment above `OrRslsBatch` in `RSLShade.h`.
- **Determinism.** The result is a function of the instances' shaders and parameters, the scene, the batch (`seed`, `batchId`, keys) and the host's answers, whatever the thread.

## Status mapping

| Status | When |
|---|---|
| `OR_STATUS_OK` | success, possibly with warning records |
| `OR_STATUS_BAD_ARGUMENT` | a null or malformed argument, a refused parameter, an oversized or empty batch, a stale or closed handle, an instance in use, a foreign light |
| `OR_STATUS_UNSUPPORTED` | an unavailable format, an unsupported object version, a reserved feature, a shader type outside 1.0 |
| `OR_STATUS_VERSION` | the API MAJOR differs |
| `OR_STATUS_OUT_OF_MEMORY` | an allocation failed in the library |
| `OR_STATUS_ERROR` | the engine failed (load, bind, shadeop, no JIT entry); re-entry from a callback |
