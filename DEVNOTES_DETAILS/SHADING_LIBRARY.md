# Shading runtime library (`libRSLShade`)

`libRSLShade` runs the shading engine of openRender in a program that is not a renderer. A program loads a compiled shader (`.rslo` or `.slo`) from a path or
from memory, binds instances of it, sets their parameters, and evaluates surface, displacement and light shaders over a batch of points, getting the colours,
the displaced points or the light values back as arrays. `libRSLCompile` compiles a shader to memory, so a tool can compile and run in one process. The
library is a C API, `RSLShade.h` (strict C17), with a C++20 wrapper, `RSLShade.hpp`. The contract is
`specs/052-shading-runtime-library/contracts/c-api.md`; this guide says what it says and no more. Where a figure is a measurement and not part of the
contract, the guide says so and names the record.

## Version

This is RSLShade API 1.0.0. The table is the version history of the header `src/libshader/shade/public/RSLShade.h`, which is its single source.

| Version | Change |
|---|---|
| 1.0.0 | first version (spec 052): sessions, loading .rslo/.slo from a path or memory, instances, scenes of light instances, grid and point-set evaluation of surface, displacement and light shaders, the host table (attributes, options, renderer information, coordinate systems, texture files and images). |

The interface is unstable within 1.x until the openRender 026-055 milestone closes, as the compiler API is: until then a MINOR step may break source or binary
compatibility, and its row says so. A bug fix steps PATCH. The API version is independent of the library's SOVERSION, of the RSL language level and of the
`.rslo` and `.slo` format versions. A caller passes the version it was built against in `OrRslsSessionDesc.apiVersion`: a different MAJOR is refused with
`OR_STATUS_VERSION` and a record naming both versions, and a newer MINOR than the library's is accepted with one warning record.

## The rule for a program that also renders

One process, one at a time: in a program that also renders with openRender, destroy every session before RiBegin. Every shader, instance and scene of a
session must be released before `RiBegin` too, on every thread and in every build of openRender. No session may exist between `RiBegin` and `RiEnd`; create a
new one after `RiEnd`. The library cannot detect a breach, and the behaviour is then undefined. Sessions do not limit each other: any number may exist and
run at once while no renderer session is active. The rule is also in the header, in `INSTALL.md`, in `NEWS.md` and in `ChangeLog.md`.

## Linking

The headers install with the other public headers, into the layout's include directory (`INSTALL_ARTIFACTS.md` lists them). With CMake:

```cmake
find_package(openRender CONFIG REQUIRED)
target_link_libraries(mytool PRIVATE openRender::RSLCompile openRender::RSLShade)
```

`openRender::RSLShade` is a shared library only. It loads `libRSLRuntime` and `libRIBCommon` itself, so they are not on the link line, and the package adds no
`find_dependency` for it: the image libraries it uses are private to it. Only the `orRsls*` functions are exported. `libRSLShade` is never linked with
`libRSLInfo`; `Link_InfoRuntimeNotCoLinked` checks it, and `Link_ShadeInfoMutation` shows the check catching a link that joins them.

## Compile, then run

The shortest complete use: compile a shader from memory with the compiler library, load the object, bind an instance, run a batch. This is an excerpt of the
consumer `tests/rslshade/consumer/consume.c`, which `Shade_PackageConsumer` builds against an installed copy; error handling is left out here.

```c
OrRslcSession *compiler;  OrRslcResult *cr;  const void *object;  size_t objectSize;
orRslcSessionCreate(&compilerDesc, &compiler);
orRslcCompile(compiler, &options, &in, &out, &cr);          /* in: the source in memory; out: memory */
orRslcResultObject(cr, &object, &objectSize);

OrRslsSession *session;  OrRslsShader *shader;  OrRslsInstance *instance;
orRslsSessionCreate(&desc, &session, NULL);                 /* desc.host: the answers of the host program */
orRslsShaderLoadMemory(session, "mine", object, objectSize, OR_RSLS_FORMAT_AUTO, &shader, NULL);
orRslsInstanceCreate(shader, OR_RSLS_ROLE_SURFACE, NULL, &instance, NULL);
orRslsInstanceSetFloats(instance, "Kd", OR_RSLS_VAR_FLOAT, 1, 0, &kd, NULL);

OrRslsEvaluation what = { sizeof what, instance, NULL, NULL, NULL };   /* surface only */
orRslsEvaluate(session, &what, &batch, &outputs, NULL);                /* outputs.Ci and outputs.Oi get the colours */

orRslsInstanceRelease(instance);  orRslsShaderRelease(shader);  orRslsSessionDestroy(session);
```

## Capabilities

`orRslsCapabilities` reports the API version, the formats (`.rslo` always, `.slo` only in a build with the JIT), the shader types (surface, displacement and
light), the batch shapes (grid and point set), the offered features (none of the reserved ones in 1.0), whether the build has the JIT, the largest
`maxGridSize` (100000) and its default (256). A `.slo` in a build without the JIT is `OR_STATUS_UNSUPPORTED`, naming the format.

## Sessions

A session holds the host's table, the preview settings (shutter 0 to 1, perspective, image plane 1, `dxdPixel` 1/256, the clip range and a world bound of
-1 to 1), the shadeop search directories (the only shadeop search: the library reads no environment), the limits and the diagnostic callback. Every struct the
caller fills starts with `structSize`, and the library reads and writes only up to the smaller of the caller's size and its own.

| Setting | Meaning | Range, default |
|---|---|---|
| `maxGridSize` | points in one batch; a larger batch is refused, never split | 128 to 100000, default 256 |
| `maxConcurrentEvaluations` | evaluations that run at once; a caller beyond that waits | 1 to 256, default 8 |
| `textureMemory` | the texture system's budget in bytes; clamped to INT_MAX | 0 is the renderer's default |
| `seed` | the default sampling seed | any |
| `maxStoredDiagnostics` | records stored in one result (the callback sees all of them) | default 1000 |

Memory per evaluation state is a measurement, not part of the contract (`specs/052-shading-runtime-library/validation.md`, section 10, macOS, Release): one
state allocates 271,312 bytes at `maxGridSize` 256, 3,752,912 bytes at 4096 and 59,786,192 bytes at 65536, about 912 bytes per grid point, linear; of the
largest figure the engine touches 7.5 MB before a shade. A session with `maxConcurrentEvaluations` slots multiplies the allocated figure by the number of
slots it uses. The constructor of a slot's context costs about 2 MB regardless of `maxGridSize`.

## The host's table

`OrRslsHostServices` has five optional functions, `getAttribute`, `getMatrix`, `resolveTexture`, `describeImage` and `readImage`, and four reserved ray members
that must be NULL. The rules of the contract:

1. Every member is optional. A missing member answers `UNAVAILABLE`, and the shader builtin degrades as the engine does with no services: not found, and one
   warning per kind per process, as a record.
2. An answer is valid until the evaluation call that asked returns.
3. Callbacks run on the thread that called the library, possibly on several threads at once.
4. A callback must not call the library. A call from a callback that could take a lock or change state gets `OR_STATUS_ERROR` and a record, and the outer call
   continues; a release function called there is refused and does nothing. The status-free readers (`orRslsApiVersion`, `orRslsCapabilities`, the
   `orRslsResult*` readers and the shader accessors) take no lock and are allowed. A C++ exception thrown by a callback does not unwind through the library.
5. A stored type the shader cannot take is `TYPE_MISMATCH`; for `getAttribute` a float destination takes one float and a string destination one string, and a
   `FOUND` answer with a count of 0 or a null pointer is `NOT_FOUND`.
6. The library answers `current` and `camera` (identity), `world`, `object`, `shader` and `light` (from the evaluation's transforms and the bound
   instances) and the colour spaces itself. `getMatrix` is asked for every other name, at shade time and at bind time.
7. Textures. `describeImage` is asked first; when it answers 1, `readImage` fills a library-owned buffer once and the engine builds the mip levels as for a
   decoded file. Otherwise `resolveTexture` gives a path, and otherwise the name is used as a path. A name is read once per session. The description is checked
   before anything is allocated (a width or height of 0 or above INT_MAX, a channel count outside 1 to 4, an unknown sample type or a first level of more than 1
   GiB is refused with one `OR_RSLS_CAT_TEXTURE` record and the engine's substitute is used). Environment and shadow maps come from files only: a name the host
   holds in memory and a shader uses as one gets one texture record naming `OR_RSLS_FEATURE_ENV_MEMORY` and the substitute.
8. Locks. The library calls host callbacks while it holds internal locks (the arena lock during a `.rslo` parse, a bind's init and a texture synthesis, and the
   texture system's load lock), and a diagnostic callback runs under them as well. A callback must therefore not wait for anything that a thread inside an
   `orRsls*` call holds or will release. The library checks the re-entry flag before it takes any lock, so a re-entering callback is refused, not
   deadlocked.

A non-NULL `reservedRays` member is refused at `orRslsSessionCreate` with `OR_STATUS_BAD_ARGUMENT` and a record naming it; with the members NULL every trace
misses.

## Loading, parameters and instances

`orRslsShaderLoadFile` and `orRslsShaderLoadMemory` load a shader; the bytes are copied and no file is created. With `OR_RSLS_FORMAT_AUTO` the format comes from
the bytes (`#!version` is `.rslo`, the bitcode magic is `.slo`). A second load under the same logical name is a different shader. Refusals: a `.rslo` with no
stamp is `OR_STATUS_BAD_ARGUMENT`, an unsupported version `OR_STATUS_UNSUPPORTED`, a `.slo` that yields no JIT entry or an unresolved shadeop
`OR_STATUS_ERROR` with the engine's record, and a shader that is not a surface, displacement or light `OR_STATUS_UNSUPPORTED`. `orRslsShaderParameter` lists the
shader's parameters (name, type, varying, array size, output, space and defaults), read from the engine's description of the loaded shader.

`orRslsInstanceCreate` binds an instance in a role (surface, displacement or light) that must be the shader's type. `OrRslsBindOptions` carries an instance key
(0 means a value derived from the session seed, the shader's content hash, the role and the number of instances made from the shader), a `from` matrix that is
the instance's `"shader"` space (all zero is identity) and an optional shutter-close key. `orRslsInstanceSetFloats` and `orRslsInstanceSetStrings` set a
parameter; an unknown name, a role mismatch, a wrong type, channel count or array length and an output parameter are `OR_STATUS_BAD_ARGUMENT` with a record
naming both. Point, vector and normal values are in the instance's `"shader"` space. `orRslsInstanceSetTransform` is a re-bind: the instance is bound again with
the new transform, keeps its key and has its values applied again in the order they were set. It is refused while an evaluation uses the instance.

## Scenes and lights

A scene (`orRslsSceneCreate`, `AddLight`, `Clear`, `Release`) is a list of light instances of one session, run in the order they were added through the
engine's own light path. The scene calls take no result: their failures reach the session's callback. A scene holds each light together with the instance it
came from: the caller may release its handle and the scene keeps the light; a value or transform set on the handle later is seen by the scene. Setting a value
or the transform of a light while an evaluation uses it is refused with `OR_STATUS_BAD_ARGUMENT`; changing a scene while an evaluation uses it is the
caller's error. A surface evaluated with no scene runs no light, and the body of its `illuminance` does not run.

A light evaluated alone (`OrRslsEvaluation.light`, exclusive with a surface, a displacement and a scene) is run through the library's embedded probe surface,
`src/libshader/shade/probe/rsls_lightprobe.sl`. The outputs `L`, `Cl` and `Ol` (3 floats a point) are the light's own values where the probe's `illuminance`
ran. Where it did not (an ambient light has no illuminate block; a point outside a spot's cone) `L` is 0, `Cl` is `ambient()` and `Ol` is (1, 1, 1). A light
with several illuminate blocks gives the first block. `L` points from the light toward the point.

## Evaluation

A batch is a set of points in camera space: `numPoints` between 1 and `maxGridSize` and a shape, grid (`gridU * gridV` must equal `numPoints`) or point set.
`P` is required; every other field is optional. A field is a pointer and a stride in elements of its own type; a stride of 0 is one value for every point,
any other value must be at least the field's width. The descriptors are checked before any array is read, and a refusal is `OR_STATUS_BAD_ARGUMENT` with a
record naming the member. What a batch leaves out is the engine's own, as for a primitive of the renderer:

| Field | If omitted |
|---|---|
| `P` | required |
| `N` | derived from `Ng`; with both omitted `N` is (0, 1, 0) |
| `Ng` | the `N` when `N` is given; zero when both are omitted |
| `I` | `P`, for a perspective camera; shown as given when given |
| `u`, `v` | the point's position in the grid (0 for a point set) |
| `du`, `dv` | on a grid they follow from the footprint; shown as given when given; a point set has no derivatives |
| `s`, `t` | `u` and `v` |
| `dPdu`, `dPdv`, `time`, `dPdtime` | zero |
| `Cs`, `Os` | the attributes' colour and opacity, (1, 1, 1) |
| `sampleKey` | `mix(seed, batchId, index)` (a `uint64_t` field) |

`objectToCamera` and `worldToCamera`, all zero, are the identity; each may carry a shutter-close key. `Shade_PresenceDefaults` pins the table in both formats and
both shapes against the engine. The result is a function of the instances' shaders and parameters, the scene, the batch (`seed`, `batchId` and the keys) and the
host's answers, whatever the thread.

The outputs are `Ci` and `Oi` for a surface, `P` and `N` for a displacement (a displacement runs first when both are given) and `L`, `Cl` and `Ol` for a light
alone. Named outputs (`extra`) read `output` parameters of the surface after the run: per point, the parameter's own count of floats (1, 3 or 16), a uniform
output repeated for every point, an output the shader never wrote at its default. A name that is not an output parameter of the surface, a string or array
output, a wrong `floatsPerPoint`, a NULL buffer and a request made of a displacement or a light alone are `OR_STATUS_BAD_ARGUMENT`, and a refused set writes
nothing. A point set has no derivatives, so filtered lookups have a zero footprint.

## Diagnostics, output and failure

Every call with a `result` pointer stores, when the pointer is not NULL, a result with the call's records, which the caller releases also when the call
failed. A record has a severity, a category (`OR_RSLS_CAT_LOAD`, `OR_RSLS_CAT_BIND`, `OR_RSLS_CAT_PARAMETER`, `OR_RSLS_CAT_EVALUATE`, `OR_RSLS_CAT_SERVICE`,
`OR_RSLS_CAT_TEXTURE`, `OR_RSLS_CAT_VERSION`, `OR_RSLS_CAT_USAGE`, `OR_RSLS_CAT_INTERNAL` and `OR_RSLS_CAT_ENGINE`), the object it concerns and a message; for
`OR_RSLS_CAT_ENGINE` the message is the engine's text unchanged and `engineCode` is the engine's error code. The session's callback sees every record as it
happens; a result stores up to `maxStoredDiagnostics` and counts the rest. No function writes to stdout or stderr, reads an environment variable or ends the
process (the one limit, inside LLVM, is below).

What the engine itself prints does not reach the process's streams either. A shader's printf() and debug() become records of category ENGINE and severity INFO
(the text unchanged, a `printf` line with its newline); the JIT's own message is a record of severity WARNING; the characters the `.rslo` reader does not
recognise are one warning record. A host that wants none of the INFO records ignores them in its callback: the API has no severity filter.

| Status | When |
|---|---|
| `OR_STATUS_OK` | success, possibly with warning records |
| `OR_STATUS_BAD_ARGUMENT` | a null or malformed argument, a refused parameter, an oversized or empty batch, a stale or closed handle, an instance in use, a foreign light |
| `OR_STATUS_UNSUPPORTED` | an unavailable format, an unsupported object version, a reserved feature, a shader type outside 1.0 |
| `OR_STATUS_VERSION` | the API MAJOR differs |
| `OR_STATUS_OUT_OF_MEMORY` | an allocation failed in the library |
| `OR_STATUS_ERROR` | the engine failed (load, bind, shadeop, no JIT entry); re-entry from a callback |

An allocation failure in the library's own code, and in the engine's `.rslo` load, bind and evaluation paths the tests reach, is `OR_STATUS_OUT_OF_MEMORY`,
hands back no handle and leaves the session usable. An allocation failure inside LLVM ends the process: LLVM is built without exceptions, and the tests do
not inject a failure while it runs (a `.slo` load, the first evaluation of a `.slo`). The same limit is stated for the compiler library.

## Handles and lifetimes

A session, shader, instance or scene handle is an opaque value that packs a kind, a slot index and a generation; it is resolved through a table at every entry,
so a stale handle is never dereferenced and a handle value is not the value of an earlier handle. The generation is 32 bits and wraps: after 2^32 reuses of one
slot a handle released that long ago names the slot's current object again. The library is built for 64-bit targets only. A call given a handle that is not
live returns `OR_STATUS_BAD_ARGUMENT` and, when it was given a result pointer, a result with one record; a release given a stale handle does nothing.

`orRslsSessionDestroy` closes the session: its shaders, instances and scenes fail every call but their release function, and its memory is freed when the last
of them is released. A shader and a scene each keep the session's memory alive. Releasing a handle while another thread uses it is the caller's error.

## Threads

A session and a loaded shader may be used from several threads at once; the library serialises what it must. An instance takes one evaluation at a time: a
second, concurrent evaluation of the same instance is refused with `OR_STATUS_BAD_ARGUMENT`. A scene may be read by concurrent evaluations. A result belongs to
one thread at a time. The library starts no thread, and every callback runs on the thread that called it (see rule 8 above).

What the tests show is behaviour on the platforms and thread counts they ran on, no more: macOS (Apple silicon) and Linux (Ubuntu 24.04, GCC 13), with up to
eight threads over one session and one shader, two threads over one instance, two sessions on two threads and sessions created and destroyed on four threads
(`Shade_Concurrency*`, `Shade_Sessions*`, `Shade_Determinism`). The guide makes no larger claim. ThreadSanitizer covers only the engine's `.rslo` tests, because
the sanitizer tree is built without the JIT.

## Reserved features

Reserved features are not offered in 1.0. Asking for one is `OR_STATUS_UNSUPPORTED` naming it, and `orRslsCapabilities` reports none of them.

| Feature | Status | What it names |
|---|---|---|
| `OR_RSLS_FEATURE_NETWORKS` | reserved | Pattern nodes and reference parameters |
| `OR_RSLS_FEATURE_CLOSURES` | reserved | closure trees and Bxdf |
| `OR_RSLS_FEATURE_RAYS` | reserved, not offered | a host ray service |
| `OR_RSLS_FEATURE_VOLUME` | reserved | volume, imager and transformation shaders |
| `OR_RSLS_FEATURE_AREALIGHTS` | reserved, not offered | `AreaLightSource` emitters |
| `OR_RSLS_FEATURE_ENV_MEMORY` | reserved | environment and shadow maps from memory |

Area lights are reserved: a light shader of the library's lights is an ordinary light instance, and a scene holds only those. The reserved ray members of the
host table must be NULL.

## Developer switches and flags of the engine

The engine has two developer switches that the library's own code never reads: `ORENDER_INSTR_LEVEL` (with `ORENDER_INSTR_OUTPUT`), which the engine's first bind
in a process reads, and `OPENRENDER_DUMP_JIT_IR`, which the JIT engine reads when it is created. Both do nothing unless a developer sets them, and when set they
still write to stderr: they are the one documented exception to the library writing nothing to the process's streams. The engine's warn-once flags stay per
process, so a once-only warning reaches the first session of a process only.

## Changes to the engine

The library needed these changes to the engine (`specs/052-shading-runtime-library/contracts/engine-changes.md` is the list). None changes an image, a file or a
hash of the renderer: the byte oracle (every file of 1144 scenes) is identical to the starting tree on macOS and Linux. The engine's interface version, `kRendererServicesVersion`, is unchanged by the library (the library was written against 2.9.0; spec 042 steps it to 2.10.0, a MINOR additive step: the new sampler member has a default body returning 0, so the library's host services need no change; GitHub #504 steps it to 2.10.1, a PATCH step: the adapter refuses a host value whose size is not the destination's; GitHub #505 steps it to 2.10.2, a PATCH step: a destination of more than one item of its kind is asked as a float with its exact size, and the adapter's Light source takes a stated size as an array destination).

| Id | Change |
|---|---|
| E1 | a thread-scoped override of the shading services, so a session's services serve one call |
| E2 | the `.rslo` parse takes a process-wide lock |
| E3 | the scratch arena is reference counted and has one process-wide lock |
| E4 | per-load JIT modules that can be released |
| E5 | two JIT lookups take the compile lock |
| E6 | `parseShaderBuffer`: a `.rslo` read from memory |
| E7 | `parseSloShaderBuffer`: a `.slo` read from memory |
| E8 | `ShadingSystem::adopt`: a description loaded elsewhere |
| E9 | `IPointSource::providedParameters`: what the caller wrote before `shade()` |
| E10 | the named space of a parameter default is kept in the description |
| E11 | a shading context forgets caches keyed by the address of an instance that was freed |
| E12 | the engine's own text (printf, debug, the JIT message, the `.rslo` reader's stray characters) goes to the calling thread's sink, and with none installed is written as before |
| E13 | a `.slo` description frees its variable sizes |
| T1 | the texture resolver can provide an image from memory |

## C++ wrapper

`RSLShade.hpp` (namespace `openrender::rsls`) is header only and adds no behaviour: `Session`, `Shader`, `Instance` and `Scene` are move-only objects that own
their handle and release it once; `Batch` and `Outputs` are views over the caller's spans; failures are `Status` values; an exception thrown by a host function
is caught, answers the service as unavailable and records one `OR_RSLS_CAT_SERVICE` error. Every wrapper object must be gone before `RiBegin`, as the handles
must. `Shade_CxxWrapperRun` and the installed consumer `tests/rslshade/consumer/consume.cpp` use it.

## Where the behaviour is checked

`Shade_EngineParity` compares the library with the engine driven directly (0 differing values per type and format); `Shade_BadInputs`, `Shade_UnloadableShaders`,
`Shade_NoStdStreams` and `Shade_OutOfMemory` pin failure as a value; `Shade_Lifetimes*` and `Shade_Handles_*` the handles; `Shade_EditLoopMemory` is SC-007: 1,000
load, instantiate, evaluate and release iterations with alternating bytes grow resident memory, from iteration 100 to 1,000, by 0 KiB for `.rslo` and 432 KiB for
`.slo` (a measurement), against a bound of 4096 KiB that is never raised. `Shade_PackageConsumer` builds the consumer against an installed copy, and
`Shade_DocPaths` checks this guide against the header and the contract.
