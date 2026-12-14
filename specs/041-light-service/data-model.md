# Data Model: Light Service (spec 041)

All positions and directions are in **camera space**, the space every shading global is in. All colours are `Spectrum` (D18,
`common/spectrum.h`, `kSpectrumChannels = 3`); at the C boundary they are an array of `numChannels` floats.

`R*` points to research.md and `C:` to a contract.

## Entities

### Light kind (`OrLightKindTable`, C: light-abi.md)

A registered, versioned C table: one per kind, static, defined in the kind's own source file.

| Field | Meaning |
|---|---|
| `header` | `OrTableHeader { structSize, abiVersion }`. The host checks `structSize >= offsetof(evalEmission) + sizeof(evalEmission)` and the MAJOR through `checkPluginVersion` |
| `name`, `aliases`, `numAliases` | Exact and case-sensitive. A collision refuses the whole table (`kindRegistry.h`) |
| `create(params) -> OrLightInstance *` | Builds an instance from a parameter list (`OrLightParam`: name, type, count, values); returns null with one diagnostic on a bad parameter |
| `destroy(instance)` | |
| `prepare(instance, host, frame)` | Once per frame. Receives the frame's world bound (`OrLightFrameView`) |
| `classify(instance, host, ref, out)` | The class per point (`OrLightClass`) |
| `sampleDirect`, `pdfDirect` | Batched direct queries (C: light-service.md) |
| `sampleEmission`, `pdfEmission`, `evalEmission` | Batched emission queries; status `UNSUPPORTED` where the kind has none |

**Built-ins:** `point`, `spot`, `distant`, `rect`, `sphere`, `mesh`, `environment`, `classic`, `boundarea` and `rsl2` (the last
refuses at create).

**Validation rules:**
- a table with an unsupported MAJOR, or with `structSize` below the floor, is refused and nothing of it is registered;
- a newer MINOR registers with one warning;
- a name or alias collision refuses the whole table.

### Light handle (`OrLightHandle`)

An index into the per-call eligible list, or into `LightFrame::lights`, plus a pointer to the kind. It is valid for one shading call
(direct queries) or one frame (emission queries). It names the light in every sample. It is never a pointer a consumer dereferences.

### Light key

A `uint64_t`:
- `mix(shaderNameKey(name), instanceKey)` for a classic or bound light (the key `iterateBoundAreaLight` already uses);
- the key the seam gave, for a seam light.

It keys the 2D draws and the probe rays (R5, R6).

### Light class (`OrLightClass`)

| Class | From | Sample |
|---|---|---|
| `DELTA_POSITION` | `point`, `spot`, a classic `illuminate` entry | delta, `measure DELTA` |
| `DELTA_DIRECTION` | `distant`, a classic `solar(axis, 0)` entry | delta, distance +∞ |
| `AREA` | `rect`, `sphere`, `mesh` (`SOLID_ANGLE`); `boundarea` (`AREA`, geometry term included) | density |
| `INFINITE` | `environment` | density `SOLID_ANGLE`, distance +∞ |
| `AMBIENT` | a classic light without `SHADERFLAGS_NONAMBIENT` | none: named class, never selected |
| `CONE` | a classic `solar()` or `solar(axis, angle > 0)` entry | none: named class, never selected; L, Cl and Ol filled for inspection |
| `NOT_WIRED` | the `rsl2` slot | none: refusal |

### Reference batch (`OrLightRefBatch`)

| Field | Per point | Notes |
|---|---|---|
| `n` | | For the `classic` and `boundarea` kinds it MUST equal the current shading state's `numVertices`, because those kinds run over the state. `referenceFromState()` builds such a batch |
| `P` | 3 floats | the receiving point (`Ps` of the light run) |
| `Ns` | 3 floats | the shading normal: the axis of the light's cone test (`ss->Ns`) |
| `Ng` | 3 floats or null | read by kinds that need a geometric normal (none of the built-ins today) |
| `wo` | 3 floats or null | the outgoing direction (reserved for later kinds) |
| `cosAngle` | 1 float or null | the `illuminance` cone's cosine (`costheta`). Null means 0: the hemisphere about `Ns`, as `illuminance(P, N, PI/2)` |
| `time` | 1 float | the point's shutter fraction (`ss->shutterFraction`) |
| `keys` | `SampleKey` | the points' identities (spec 039) for the keyed helpers |

The category of `saveCat` semantics (0 is every light, a positive value is the lights in that category, a negative value is those outside it) is not a field of the batch: `CLightService::eligibleLights(ref, category = 0)` takes it as an argument.

### Direct light sample (`OrDirectSample`, SoA in `OrDirectAnswer`)

| Field | Type | Measure and unit |
|---|---|---|
| `status` | `OR_LIGHT_STATUS_OK`, `_NO_SAMPLE`, `_UNSUPPORTED`, `_UNAVAILABLE`, `_NOT_WIRED` | |
| `light` | `OrLightHandle` | |
| `lightClass` | `OrLightClass` | |
| `wi` | 3 floats | a unit vector from the reference point toward the light |
| `contribution` | `Spectrum` | Area and infinite C++ kinds: radiance `Le` (W m⁻² sr⁻¹). Delta C++ kinds: `I / r²` or `E` (the RISpec standard-shader forms). `classic`: the light's `Cl`. `boundarea`: the shader's `Cl` with its emitter cosine and 1/r² (geometry term included) |
| `opacity` | `Spectrum` | the light's `Ol` (spec 059); (1, 1, 1) for the C++ kinds |
| `distance` | float | the distance to the light point; +∞ for distant and environment |
| `pdf` | float | see `measure`; 0 when `measure` is `DELTA` or `NONE` |
| `measure` | `DELTA`, `SOLID_ANGLE`, `AREA`, `NONE` | |
| `pdfSelect` | float | the probability of having chosen this light; never folded into `pdf` |
| `flags` | bits: `DELTA`, `GEOMETRY_IN_CONTRIBUTION`, `TRACES_OWN_VISIBILITY` | |
| `lightPoint` | `OrLightPoint` | the point on the light, for the visibility segment, `pdfDirect` and emission. `classic`: `P = Ps + savedState[0]` (`savedState[0]` is -L of the light block, the vector toward the light), the other eight globals zero; `boundarea`: the nine globals of the sampled emitter point |
| `ordinal` | int | `classic`: the entry's position in execution order; 0 otherwise |
| `category`, `nonDiffuse`, `nonSpecular` | the light's | `classic` only (FR-016); 0 otherwise |

`OrDirectAnswer` holds `numPoints` and, per point, `first` and `count` into a samples array. `count` is 1 for every kind except
`classic`, where it is the number of entries the light left (R8). The answer is allocated in the calling thread's arena and is valid
until the shading call ends.

### Light point (`OrLightPoint`)

`P`, `N`, `Ng`, `dPdu`, `dPdv` (3 floats each) and `u`, `v`, `s`, `t`: the nine light-surface globals of spec 057. The C++ kinds fill
`P` and `N` and leave the rest zero. `boundarea` fills all nine from the sampler. The emission evaluations take this record (FR-002:
the caller names the point on the light, with no intersection inside the service).

### Emission sample (`OrEmissionSample`)

| Field | Measure |
|---|---|
| `status`, `light`, `lightClass` | |
| `origin`, `direction` | camera space; `direction` is a unit vector |
| `lightPoint` | `OrLightPoint` |
| `Le` | Area C++ kinds: radiance. Delta C++ kinds: intensity (W/sr) for a point or spot, irradiance-carrying for a distant light, per the convention table. `boundarea`: the shader's `Cl` with `Ps = P + direction` (unit distance), so it carries the emitter cosine (`GEOMETRY_IN_CONTRIBUTION`, as the photon pass, R9) |
| `pdfPosition` | m⁻² (area), or `DELTA` for a point or spot |
| `pdfDirection` | sr⁻¹, or `DELTA` for a distant light |
| `positionMeasure`, `directionMeasure` | `AREA` or `DELTA`; `SOLID_ANGLE` or `DELTA` |
| `pdfSelect` | uniform over the frame's lights that support emission |
| `flags` | |

### Emission pdfs (`OrEmissionPdfs`)

`pdfPosition`, `pdfDirection`, both measures, and the status.

### Visibility query and result (C: visibility.md)

| Query | Result |
|---|---|
| per (point, sample): `from` (the reference point), `to` (the light point, or the world-bound exit for an infinite sample), `time`, `quality` (`EXACT` or `APPROXIMATE`) | `transmittance` (`Spectrum`, 0 or 1 per channel, A2), `valid` (bool), `quality` (what it is) |

### `LightFrame` (Shading, per frame)

| Field | Meaning |
|---|---|
| `lights`, `numLights` | the classic and bound light instances bound since the previous frame ended, and those already active at the frame's `WorldBegin`, each once, in binding order (R7) |
| `worldAttributes` | a counted reference to the attributes at `WorldBegin`: what a bound light's emission run reads (R9) |
| `worldMin`, `worldMax` | the world bound in camera space (the bound passed in, F7) |
| `seamLights`, `numSeamLights` | from the seam provider; empty in production (R11) |
| `frame`, `seed` | copies of the frame's `CSamplingConfig` (for the subpath keys) |

The core builds it on the main thread in `renderFrame()` before the render threads start, sets it on every context with
`setLightFrame()`, and releases it in `endFrame()`. A context with none answers every emission query
`UNAVAILABLE`, and every direct query over the attributes' lights as usual (with no seam lights).

### `CLightService` (Shading, one per hider thread)

It is owned by `CHider` (declared **after** the `context` member, which is declared first, `hider.h`: the service is constructed with a reference to it and destroyed before it) and installed with `CShadingContext::setLightService()`; null for a context with none (doubles, the imager).

State:
- a per-frame cache from a classic or bound `CShaderInstance *` to its `OrLightInstance` (the wrapper), cleared when the `LightFrame`
  changes;
- the buffers of its last emission answer (valid until the next emission query);
- no draw counter;
- no global.

### New fields on existing types

| Type | Field | Written by | Read by |
|---|---|---|---|
| `CShader` | `bool lightVisibilityEvidence`, initialised `false` in `CShader::CShader` next to `timeGlobals = 0` (`shader.cpp:57`) | `rslo.y` (function names), `sloLoader.cpp` (from `declaresVisibilityBuiltin`) | the `classic` kind, the visibility rules |
| `SLOShaderInfo` | `bool declaresVisibilityBuiltin` | `llvmJitMetadata.cpp`, for every module | `sloLoader.cpp` |
| `CShadedLight` | `bool cone` | every save site, fresh and recycled entries (R8) | the `classic` kind only |
| `CShadingState` | `bool solarCone`, initialised `false` where `newState()` initialises the state's other flags (`shading.cpp:1840` ff.) | `SOLAR1`, `SOLAR2` and the JIT `jitSolar0Begin`/`jitSolarBegin` | the solar end sites |
| `CShadingContext` | `lightServiceObject`, `lightFrameObject` (+ setters and getters) | `CHider`, the core | the service |
| `CRenderer` | `static int frameLightsMark` (declared in `renderer.h`, **defined in `rendererStatics.cpp`**, with the other statics) | `endFrame()` (every path), `beginRenderer()` | `renderFrame()` |
| `CRenderer` | `static` list `frameActiveLights`: **raw, non-owning** pointers (`allLights` owns the instances until `endRenderer()`), defined in `rendererStatics.cpp` | `beginFrame()` (the active lights at `WorldBegin`); cleared in `beginRenderer()` and `endFrame()` | `renderFrame()` |
| `CRenderer` | `static CAttributes *frameWorldAttributes` (counted: `attach()` in `beginFrame()` from its argument, the attributes at `WorldBegin`), defined in `rendererStatics.cpp` | `beginFrame()`; released in `endFrame()` and, as a backstop, `endRenderer()` before `stats.check()` | `renderFrame()` (copied into `LightFrame::worldAttributes`) |

## State transitions

- **Frame.** `beginRenderer`: the mark is 0. `beginFrame` (at `WorldBegin`): the core snapshots the active lights and attaches the world's attributes. `renderFrame` (near `installFrameShadingTime()`): the core builds `LightFrame`, calls `prepare` of each seam instance once on the main thread, sets it on the contexts, starts the
  threads and joins them; `endFrame()` (every path, a refused frame's included) releases it and sets the mark to
  `allLights->numItems`.
- **Classic adapter call** (inside one shading call): `beginLightRun` (save) → per light `runClassicLight` → read the entries →
  `LightRunScope::restore()`. The state after the call equals the state before it, byte for byte, for every field R8 lists.
- **Bound-light direct call**: the same save and restore around one sample's 0-D run.
- **Bound-light emission call** (inside a shading call or outside): a 0-D state from the free list becomes the current one → one run per
  chunk → the guard's destructor makes the previous state current again and returns the other to the free list, on every exit.
