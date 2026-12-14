# Data Model: Shading Runtime Library (spec 052)

The public types are in [contracts/c-api.md](contracts/c-api.md). This page lists the entities, what they own, how they relate, the rules
that validate them and their states. Internal types are in *italics*.

## Entities

### Session (`OrRslsSession`)

- **Owns**:
  - the host service table, copied at creation, with its `user` context;
  - the preview settings (shutter, image plane, projection, clipping, world bound);
  - the shadeop directories;
  - `maxGridSize`, `maxConcurrentEvaluations`, `textureMemory`, `seed`;
  - the diagnostic callback and the stored-diagnostics cap.
- **Internal parts**:
  - *`CShadeServices`*, the adapter (research R7);
  - *the evaluation slot pool* (R9): `maxConcurrentEvaluations` slots, each a `CShadingContext(slot)` plus a texture per-thread index;
  - *the session's `CTextureSystem`* (R5);
  - *a reference on the private `CDeclarations`*, the once-per-process hooks installation and *one reference on the arena* (`globalArena.init()`), all taken at create under the library's process mutex; the arena reference is released (`tini()`) when the session object is freed, not at `orRslsSessionDestroy`;
  - *the light-category table*.
- **Validation**:
  - `structSize` at least 8 bytes (`structSize` and `apiVersion`); a smaller `structSize` than the library's struct is read only up to it, and members past it are absent or take their defaults;
  - the API MAJOR is 1, otherwise `OR_STATUS_VERSION`;
  - `maxGridSize` is in 128..100000;
  - `maxConcurrentEvaluations` is in 1..256;
  - every host function pointer is optional.
- **State**: `Open` until `orRslsSessionDestroy`, then `Closed`. Children then fail with `OR_STATUS_BAD_ARGUMENT`, except their release functions. The memory is freed with the last child.
- **Beside a renderer**: every session must be destroyed, with its last child released, before `RiBegin`, in every build (O-11). None exists between `RiBegin` and `RiEnd`.

### Host service table (`OrRslsHostServices`)

- A `structSize` and a `user` pointer, then optional function pointers:
  - `getAttribute(user, scope, name, expected, OrRslsValue *out)`, where scope is attribute, option or renderer information;
  - `getMatrix(user, name, OrRslsMatrixAnswer *out)`, for named coordinate systems the library does not answer itself;
  - `resolveTexture(user, name, char *path, size_t capacity)`;
  - `describeImage(user, name, OrRslsImageInfo *out)` and `readImage(user, name, void *dest, size_t rowStride)`, the memory texture route (the whole level-0 image; `texture()` only, each name read once per session, O-3);
  - reserved slots for rays, which must be NULL in 1.0 (O-4).
- **Rules**:
  - an answer's pointers are valid until the evaluation call that asked returns;
  - a callback may be called from any thread that calls the library, at the same time from several threads;
  - a callback must not call back into the library. Re-entry is detected per thread and refused with `OR_STATUS_ERROR` plus a record;
  - an answer that cannot be stored safely in the destination is `TypeMismatch` (spec 026's rule), so nothing is written and the builtin returns 0.

### Loaded shader (`OrRslsShader`)

- **Made by** `orRslsShaderLoadFile` or `orRslsShaderLoadMemory`.
- **Holds**:
  - its session;
  - *one `ShadingSystem` with the adopted `CShader`* (R8);
  - for `.slo`, *the JITDylib handle*;
  - the logical name, the type (surface, displacement, light; other types are refused at load), the format, the 64-bit content hash, and the parameter list.
- **Parameter** (`OrRslsParameter`): name, type (float, color, point, vector, normal, matrix, string), storage (uniform or varying), array size (0 for a scalar), output flag, space name, default values (floats with an explicit count, or strings).
- **Validation at load**:
  - a `.rslo` must begin with `#!version` and pass `formatVersionReadable`;
  - a `.slo` must yield a JIT entry;
  - the format must be available in this build;
  - every shadeop the shader uses must resolve.
- **State**: immutable once loaded, released with `orRslsShaderRelease`.

### Instance (`OrRslsInstance`)

- **Made by** `orRslsInstanceCreate(shader, role, const OrRslsBindOptions *)`.
- **Role**: surface, displacement or light. The role must equal the shader's type.
- **Holds**: its shader, *the bound `CShaderInstance`* (through `ShadingSystem::bind`), *its private `CAttributes` and `CXform`*, its instance key and its parameter values.
- **Setting a parameter** (`orRslsInstanceSetFloats`, `SetString`, `SetStrings`):
  - checks the name, the type, the channel count and the array length;
  - refuses an output parameter;
  - changes the next evaluation with no reload.
- **State**: `Idle` or `InUse`, an atomic flag. An evaluation that finds `InUse` fails with `OR_STATUS_BAD_ARGUMENT` (an instance is not shared).

### Preview scene (`OrRslsScene`)

- An ordered list of light instances (role `LIGHT`), each with a transform: `from` at shutter open and an optional shutter-close key.
- An evaluation names one scene or none. With none, `illuminance` runs no light.

### Batch (`OrRslsBatch`)

- **Shape**: `GRID` (`gridU x gridV`, u fastest) or `POINTS` (independent points, no derivatives).
- **Per point, structure of arrays** (each with a stride, as `ShaderGlobals::Strided`):
  - `P`, `N`, `Ng`, `I`: 3 floats each, camera space;
  - `u`, `v`, `du`, `dv`, `s`, `t`, `time`: 1 float each;
  - `dPdu`, `dPdv`, `dPdtime`: 3 floats each;
  - `Cs`, `Os`: 3 floats each;
  - `sampleKey`: 64-bit.
- **Presence**: `P` is required. Everything else is optional. An absent field is not invented by the library: it is left as the engine's `shade()` leaves a field that the point source does not sample. Phase 3 reads spec 026's presence rules and `shade()`, and the guide states the resulting value per field, pinned by `Shade_PresenceDefaults`.
  - *The protocol (settled at the Phase 7 test review).* A primitive's `sample()` clears from the `parameters` reference the bits of what it supplies and `complete()` fills the rest, so the library's batch source clears the bit of every field the batch gives: an omitted `s`, `t`, `Cs`, `Os` is the engine's own (`s = u`, `t = v`, the attributes' colour and opacity) and `N` is derived from `Ng`; `I`, `du` and `dv` are `shade()`'s to compute unless the source names them (`IPointSource::providedParameters`, engine change E9): given, they are shown as given; omitted, they are the engine's own (`I = P`; `du`, `dv` the footprint rule on a grid, 0 on a point set). Both `N` and `Ng` given: both are seen as given; only `N`: `Ng = N`; neither: `Ng` is zero and `N` is (0, 1, 0). `u`, `v` omitted: the grid position (0 on a point set); `time`, `dPdu`, `dPdv`, `dPdtime` omitted: zero. The library's source is the oracle's (validation.md section 20).
- **Validation**:
  - `numPoints` is in 1..`maxGridSize`;
  - for a grid, `gridU * gridV == numPoints` and `gridU, gridV >= 1`;
  - a stride is 0 (one value for all points) or at least the field's width (3 or 1, 1 for `sampleKey`; more for padded vectors), counted in the field's own elements; a stride shorter than the width, a stride with no data and a required field with no data are refused with a record naming the member (`Shade_BatchFields`); `numPoints` is checked, and `gridU * gridV` computed in 64 bits, before any array is read.
- **Keys**: `seed` and `batchId` give the sample and batch keys when `sampleKey` is absent (R12).

### Evaluation (`orRslsEvaluate`)

- **Inputs**: the session, the instance(s) by role (a surface and/or a displacement, or one light alone), an optional scene, the batch, and the outputs wanted.
- **Outputs** (`OrRslsOutputs`, caller-allocated arrays):
  - surface: `Ci`, `Oi`;
  - displacement: `P`, `N`;
  - light: `L`, `Cl`, `Ol`;
  - plus any output parameter by name.
- **Steps**:
  1. take a slot;
  2. install the thread services and the diagnostic sink;
  3. build `ShaderGlobals` (`rayType = Camera`, `hitMode = Shade`, `pass = Full`, or `DisplaceOnly` for a displacement-only call; batch origin camera visibility);
  4. `shade()`;
  5. copy the outputs;
  6. restore and release the slot.
- **Result**: `OR_STATUS_OK` with records (warnings) or a failure status. The diagnostics are in the per-call result list and go to the session callback.

### Diagnostic record (`OrRslsDiagnostic`)

- `severity` (error, warning, info), `category` (`load`, `bind`, `parameter`, `evaluate`, `service`, `texture`, `version`, `usage`, `internal`, `engine`), the object concerned (shader or instance logical name, or empty), the engine's `EErrorCode`, and `message` (the engine's text, unchanged).
- Stored up to `maxStoredDiagnostics` (default 1000) per result. The callback sees all of them.

### API version

- `OR_RSLS_API_VERSION` = `OR_ABI_VERSION(1, 0, 0)`. The history table in `RSLShade.h` is its single source.
- It is independent of `kRendererServicesVersion` (2.9.0), the closure ABI, the RSL level and the SOVERSION.

## Relationships

```text
Session 1 ──< LoadedShader 1 ──< Instance
   │                                   │
   └──< Scene ──<(ordered) Instance(role LIGHT) + transform
Evaluation: Session x {Instance by role} x Scene? x Batch -> Outputs + Diagnostics
```

- Each child holds a reference on its parent, so release order is free.
- An instance belongs to exactly one session (through its shader). A scene may only hold instances of its own session: a foreign one is refused.

## State transitions

| Handle | States | Transition |
|---|---|---|
| Session | Open → Closed → (freed) | `orRslsSessionDestroy`; freed when the last child is released |
| LoadedShader | Loaded → (freed) | `orRslsShaderRelease` and no instance left |
| Instance | Idle ⇄ InUse → (freed) | an evaluation takes it and returns it; `orRslsInstanceRelease` |
| Scene | Editable → (freed) | `orRslsSceneAddLight`/`Clear`; `orRslsSceneRelease` |

## Engine-side entities (internal, for the reviewer)

| Entity | Where | Change |
|---|---|---|
| *thread services override* | `CShadingContext` (Shading) | new static pair, E1 |
| *`parseShaderBuffer`* | `rslo.y` (Shading) | new entry, E6 |
| *`parseSloShaderBuffer`, `compileShaderFromBuffer`, the per-load JITDylib* | `sloLoader.cpp`, `llvmJit.{h,cpp}` (Shading) | new entries, E7; E5 lock on two reads |
| *`ShadingSystem::adopt`* | `shadingSystem.{h,cpp}` (Shading) | new member, E8 |
| *the `.rslo` parse lock* | `rslo.y` (Shading) | E2 |
| *`globalArenaMutex()`, reference-counted `CArena::init`/`tini`* | `src/common/memory.{h,cpp}` (Infra) | E3 (approved, O-2) |
| *`CTextureFileResolver::provideImage`, `buildSynthesizedPyramidFromMemory`* | `textureResolver.h`, `texture.cpp` (Texturing) | T1 |

See [contracts/engine-changes.md](contracts/engine-changes.md).
