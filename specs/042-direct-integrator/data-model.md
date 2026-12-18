# Data Model: Direct Integrator (spec 042)

The entities of the spec ("Key Entities") with their fields, owners, lifetimes and rules. Interfaces are in `contracts/`; the reasons are in
`research.md` (R-numbers).

---

## 1. `direct`, the integrator (Transport)

| Field | Type | Rule |
|---|---|---|
| table | `OrIntegratorTable`, `structSize` of 2.1.0 | name `direct`, no alias; `required` = `light-sampling`, `ray-occlusion`, `surface-closures` at 1.0.0; `optional` none |
| `lightSamples` | int | from `"int lightsamples"`, default 1; a value below 1 makes `configure` refuse the parameter (the existing "parameter not accepted" error, 030) |
| per-frame state | set by `prepare` | the frame view (section 6), the notice keys; **no per-point state** |

Lifecycle: `create -> configure -> prepare -> render* -> finish -> destroy` (030's, plus `render`, called from any render thread,
concurrently, each call on the calling thread's context only). `render` reads the frame state read-only.

## 2. Visibility sample batch (`OrRenderWork`, Transport, C17)

One call's work: `n` visibility samples of **one** shaded object (one attribute scope), `1 <= n <= maxGridSize`.

| Field | Per | Notes |
|---|---|---|
| `structSize` | | 2.1.0 size |
| `n` | | |
| `P`, `Ng`, `I` | sample, 3 floats | camera space; `Ng`, `I` unit length; `wo = -I` |
| `time` | sample | shutter fraction in [0, 1]; zbuffer 0 (the emitter query places a moving leaf at the ray's time, `contracts/mis-pdf.md` section 4) |
| `keys` | sample | `OrSampleKey` (C mirror of `sampling::SampleKey`: `path`, `full`, `pixelSampleIndex`, `kind`) |
| `trees` | sample | `const OrClosureNode *`, after the corner rule; null = no material (renders black, emission 0) |
| `Os` | sample, 3 floats | the opacity the hider composites with (`Os * presence`; presence is the `transparent` weight when the tree has one and 1 when it has none, FR-015, R2) |
| `object` | batch | opaque handle of the shaded object (`ObjectHandle`) |
| `origin` | batch | `CameraVisibility` or `TracedRay` (058's `BatchOrigin`) |
| `pathDepth`, `rayType` | batch | from the batch (`Camera` for every camera sample, 058) |
| `scope` | batch | `IN_STATE` (the consumer path: the calling state is the batch's) or `OPEN_SCOPE` (the hider path: `render` opens the 0-D scope, section 7) |
| `film` | batch | `const OrTransportFilm *` (section 5) |

Validation: `n` in range, every pointer non-null except `trees[i]`; a batch that fails is refused with `OR_STATUS_ERROR` and one `CODE_BUG`.

## 3. Deferred fragment reference (`CDeferredRef`, Hiders)

| Field | Type | Notes |
|---|---|---|
| `grid` | `CRasterGrid *` | pinned until the resolve (section 4) |
| `vertex` | int | index of the quad's `v0` vertex in the grid (a point grid: the point) |
| `cu`, `cv` | float | the rasterizer's `flatUV()` values |
| `t` | float | the sample's shutter time (`pixel->jt` before `strataSetup()`; 0 on zbuffer) |

Where it lives: `CStochastic::CFragment::deferred` (a new pointer, null unless the grid has `RASTER_DEFERRED_LIGHTING`), records from a
bucket-local pool in the thread memory; `CZbuffer`: a per-sample array of pointers beside `fb`. Pool and array are allocated only in a
direct frame. Lifetime: one bucket.

State: written by `drawPixel()`/`recordPixel()`; overwritten when a nearer fragment replaces the sample; read once by the resolve; released
with the bucket's thread memory.

## 4. Tree field (`CTreeField`, Hiders)

| Field | Per | Notes |
|---|---|---|
| `numVertices`, `numKeys` | | `numKeys` = 1, 2 or 17 (R3.4) |
| `keyTime[k]` | key | the shutter fraction of key `k` |
| `trees` | vertex x key | copies made with `closureTreeCopy()` into the field's own arena |
| `P`, `Ng`, `I` | vertex x key, 3 floats | camera space, from the `ClosureBatch` |
| `Os` | vertex x key, 3 floats | `Os * presence` (R2; presence 1 when the tree has no `transparent` component) |
| arena | key | one page per key sized from the first tree (`closureTreeCopyBytes` x vertices, never the zone's megabyte; a tree that does not fit chains an exact page): converge, 2026-12-17, the memory of the cost gate |
| `holdout` | vertex x key | `closureTreeHoldout()` |

Owner: a `CRasterGrid` (reyes, zbuffer) or a `CCellShader::Entry` (raytrace cells). Filled by the capture consumer (section 9) inside
`shadeGrid`/`shadeStrata`/`ensure`, under the grid's or entry's existing lock; read-only afterwards. Freed with its owner. Grid pinning:
`CReyes::render` increments `refCount` (under `grid->mutex`) the first time a bucket draws a deferred grid and records it in the bucket's
pin list; `flushObjects(pinList)` after the resolve. Invariant: a `CDeferredRef` never outlives its grid's pin.

Size (R3.7): about `numVertices x numKeys x (tree bytes + 52)`.

## 5. Film record (`OrTransportFilm`, Transport, C17)

| Field | Notes |
|---|---|
| `structSize` | 2.1.0 size; spec 064 appends (commit, layout query, filter) |
| `context` | the writer's |
| `writeSamples(context, first, n, radiance, opacity)` | 3 + 3 floats per sample, `first + n <= work->n`; called once or more per `render`, every sample written exactly once |

Implementers in 042: the reyes/zbuffer resolve and the cell shader, whose writers are **staging buffers** (colour and opacity per sample): the hider
runs the atmosphere on the staged values inside the sample-point scope, then writes the final colour, opacity and `Ci`-fed channel slots (the
fragments) or the hit's `Ci`/`Oi` (the primary bundle's varyings); and the consumer path (`ClosureBatch::Ci`/`Oi`, the atmosphere after the copy).

## 6. Integrator frame view (`OrIntegratorFrame` 2.1.0)

| Field | Notes |
|---|---|
| `structSize` | |
| `hiderName` | the resolved hider |
| `numCiChannels`, `ciChannelOffset[16]` | the extra-sample offsets of the display channels fed by `Ci` (filled by the core from its channel order) |
| `numExtraSamples` | the per-sample extra floats |
| `shutterOpen`, `shutterClose` | |
| `worldMin[3]`, `worldMax[3]` | the world bound (camera space) |
| `samplingFrame`, `samplingSeed` | spec 039 |
| `surfaceFallbackOption` | the option's value (section 10) |

Filled once by the core in `beginFrame`, read-only during the frame; the hiders receive the same view through `attachTransport`.

## 7. Sample-point scope (`CShadingContext::SamplePointScope`, Shading)

Input record `SamplePointBatch`: `n`, `P`, `N` (the tree's shading normal, or `Ng` when the tree has none), `Ng`, `I`, `time`, `keys`,
`batchKey`, the shaded object (opaque surface, `ObjectHandle`, attributes). Effect: a 0-D state from the free list with those globals, every
other global zero; on destruction the previous state, `inShadow`, the draw cursor and the free list are restored on every exit (exceptions
included). Nesting: allowed (a probe traced from inside it shades in its own state). Invariant (`Direct_SampleScope_StateRestored`): the
fields 041's `LightAdapter_StateRestored` checks are byte-identical before and after. The scope also offers `runAtmosphere(Ci, Oi)`: the shaded object's atmosphere shader over the `n` points on the caller's staged colour and
opacity, camera rays only (`pathDepth == 0`), `L`, `Cl`, `Ol` zeroed first, a no-op with none bound.

## 8. Cell tree field and the corner rule

Input: `m` corner trees (4, or 8 with two time keys), weights `w_k >= 0` summing to 1, a number `u` in [0, 1). Output: one tree.
Rules in research R9: same shape -> parameter blend by the component's blend descriptor; otherwise the corner whose cumulative-weight slot holds
`u`. `u = get1D(kDirectCornerSite, sampleKey)`. A pure function: the same inputs give the same bits on any thread.

Blend descriptors (internal, Shading): for each built-in component (`diffuse`, `oren_nayar`, `microfacet`, `reflection`, `refraction`,
`transparent`, `holdout`, `uniform_edf`), the parameter block's fields as `LERP` (floats, colours), `NORMAL` (lerp, renormalise) or `PICK`
(the corner of greatest weight: `eta`, distribution, flags).

## 9. Consumers

| Consumer | Installed | Consumes | Output |
|---|---|---|---|
| capture (Hiders) | by `CHider::shadeSurface` on the hider's own context while a `DeferredCapture` guard is open (armed by `CReyes::shadeGrid`'s grid and point branches, `shadeStrata`, `CCellShader::ensure`), under `direct` only | `Bxdf` batches of those passes | `Ci = 0`, `Oi = Os * presence` (outputs); the owner's `CTreeField`; sets `RASTER_DEFERRED_LIGHTING` (grids) |
| `direct`'s (Transport) | the frame slot, `beginFrame` to `endFrame`, under `direct` only | every other delivered batch (per-hit camera, fallback hits, raytrace point hits, secondary hits); an unarmed camera `Grid` batch is refused (`CODE_BUG`, black) | `ClosureBatch::Ci`, `Oi` through the estimator; the atmosphere runs after the copy (`shade()`'s own step) |

`ClosureBatch` (Shading) gains `const float *Os` and the outputs `float *Ci, *Oi` (null = no output; `deliverClosures` copies a written output
into `VARIABLE_CI`/`VARIABLE_OI` before the arena is released).

## 10. Fallback mode and the cell rules

`SurfaceFallback` (`stateVocabulary.h`): `Emission` (0, default), `Hybrid`, `Error`. Stored as `uint8_t` in `COptions::surfaceFallback` and
`CAttributes::surfaceFallback` (`Unset` in the attributes means "the option's"). Resolution: attribute if set, else the option.

Cell rules (FR-020), evaluated in `planSurfaceStep` with `ClosureFrame::transport` (`Classic` or `Direct`, set per frame):

| Transport | Governing | Plan |
|---|---|---|
| Classic | any | 035's rows, unchanged (IR-017, IR-018, IR-026 become the rules of these cells) |
| Direct | none | the no-shader path |
| Direct | Surface | the colour path whatever `closuremode` says; `Error`: one `CODE_INCAPABLE` per shader name per frame (`RiLastError` set) and the default surface (`ClosureFrame` keeps the world's defaultsurface as for IR-026) |
| Direct | Bxdf | trees built, delivered to the capture or the frame consumer |

## 11. Sample sites

`kDirectBsdfSite` 0xFF50, `kDirectCornerSite` 0xFF51, `kDirectMisProbeSite` 0xFF52 (reserved, unused: the BSDF strategy's probe uses 041's `kLightVisibilitySite` through the visibility service), `kDirectLayerSite` 0xFF53 (the `childKey` site of a transparent layer's key; no draw), `0xFF54`-`0xFF5F` reserved
for 042, `0xFF40`-`0xFF4F` reserved for 062 (#324). Every key a function of the visibility sample's key, the light's key and the sample
index: no counter, no thread index.

## 12. The MIS contract record

Per light sample or BSDF sample: `p_l` (sr^-1, after `solidAngleFromArea` for `AREA`), `p_b` (sr^-1, or `DELTA`), the strategy, the weight.
Rules: `w_l + w_b = 1` for finite positive densities; delta light `w_l = 1`; delta lobe `w_b = 1`; a zero density contributes 0. The measure
table in `contracts/mis-pdf.md` is the single source; `Direct_DocPaths` compares the guide with it and with `misContract.h`.

## 13. The `emissive` Bxdf

Registered name `emissive`; parameter `color emittance` (default 1 1 1, range [0, inf), connectable); tree `uniform_edf(emittance)` with
weight 1. No BSDF lobe: lit by nothing, emits `emittance` (times `Os`).

## 14. Names as built (converge, 2026-12-17)

`plan.md` "Converge notes" lists the implementation names that the sections above do not use (`lightKindHasEvalDirect`, `emissiveBxdfTable`, the `ClosureFrame` setters, `resolveSurfaceFallback`, `CAreaHit`, `SDirectLifecycleCounts`, `SRenderFailureReport`, the `OrTransport*` records, `STransportCall`, `attachFrameTransport`, `renderDispatch`, `defaultSurfaceOfWorld()`) and the standing decisions #3, #7, #8, #10, #13 and #14 as built. Two entities were refined in the code: the blend descriptor of section 8 is `ClosureBlendDescriptor` (fields typed `ClosureBlendKind`, `ClosureBlendField`, reached by `closureBlendDescriptor(id)`), and the scratch the deferred lighting needs (`resolveVisibilitySamples`, the cell hits) is one page chain per hider for the hider's life, rewound at every chunk (`CHider::rewoundDirectScratch`), not a page per chunk.
