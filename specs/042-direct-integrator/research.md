# Research: Direct Integrator (spec 042)

**Date**: 2026-12-15 | **Starting tree**: `3a332e31` (master; the worktree's HEAD `83bbaa6c` adds the spec only) | **Method**: reading the
source and the documents. Nothing was built or rendered at this stage: the machine-wide `cpujob` lock was held by another session's build,
and the worktree has no build tree. Every claim below cites the file it was read from; the costs are an analytic model with a measured gate
written into the tasks (R3.7).

**Maintainer decisions of 2026-12-15** (M1 to M8, each the option this research recommended; the record is in `plan.md`, "Decisions record"):
M1 the deferred design with a 2x stop gate (R3.7), M2 the emitter tables and services 2.10.0 (R10), M3 light ABI 1.1.0 (R10), M4 the consumer
amendment (R5), M5 the C services and film tables (R7, R8), M6 the plastic tolerance at first measurement with a stop (R16), M7 holdout (R2),
M8 the two pre-approved moves (`contracts/tests.md` section 7), to which the tasks stage added three pre-approved pin moves that M2 and M3 cause by construction (`light_layout_c17.c`, `test_light_abi_layout.cpp`, `test_light_no_services_step.cpp`) and the analyze stage four more (`integrator_doubles.cpp`, `light_registry_testkind.cpp`, `test_service_selection.cpp`, `test_light_registry.cpp`, and two further mutations of `check_doc_paths_mutation.cmake`): nine existing files move in all. The alternatives below are kept as the record of what was set aside.

Decisions relied on (`DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md` section 0): D1, D2, D3, D5, D6, D7, D8, D16, D17, D18, D19, D20,
D21, D22, D26, D28, D30. **No D-decision is changed by this plan.** R3 is the proof FR-030 asks for: D20 holds on reyes and zbuffer as written.

---

## R1. Where the integrator runs, and what a hider hands it

**Decision.** The hider keeps visibility and reconstruction (reference section 6.1, steps 1 to 4 and 7). The integrator receives **batches
of visibility samples of one object**, each sample with its geometry (camera-space `P`, `Ng`, `I`), its time, its sample key, its opacity and
**one closure tree** (the corner rule of FR-031 already applied by the hider's generic reconstruction), and writes one radiance and one
opacity per sample through a film record the caller supplies (R8). It is called through a new `render` slot of the integrator table
(integrator interface 2.1.0, R7) from three places, all generic `CHider` code:

| Caller | When | Batch |
|---|---|---|
| `CHider::resolveVisibilitySamples` (new, `src/ri/hiders/visibilitySamples.{h,cpp}`) | reyes and zbuffer, at `rasterEnd` of a bucket, before compositing (R3) | the bucket's visible deferred fragments of one grid, in the bucket's sample order, chunked at `maxGridSize` |
| `CCellShader::shadeHits` | raytrace camera hits served by a cell (054) | the chunk's hits on one surface |
| the consumer's `consume` (R5) | a batch shaded per hit: a raytrace camera hit under `camerahits` `hits`, a cell fallback hit, every secondary hit (a `trace()`, `gather()`, `transmission()` or `environment("raytrace")` hit of a `Bxdf` object) | the shaded batch itself, in its own shading state |

All three reach one estimator (R4); the first two open a 0-D sample-point state (R6), the third lights in the state that shaded it.

**Rationale.** Reference 1.1 and 5.2: hiders schedule work and hand the integrator shading points; integrators never rasterize. FR-032:
one implementation for every hider. The per-object batch is what the light service needs (its eligible set is the shaded object's
attribute scope, `LIGHT_SERVICE.md` "Eligible lights"), and the batch shape is what the classic adapter runs light shaders over.

**Alternatives.** (a) The integrator walks the hider's buffers: rejected (Transport may not include Hiders, `domain-rules.txt:30`). (b) The
integrator drives the hider through a `RenderWork` loop (reference 5.2's `SampleRange`): reserved for progressive integrators; `direct`
needs none.

---

## R2. What is in the tree, and what a `Bxdf` grid's vertices keep

**Decision.** Under `direct`, a `Bxdf`-governed batch shaded for the camera takes spec 035's Bxdf row as it is (`closureStep.cpp`:
`runBxdfStep` builds one tree per real point, `Ci = 0`, `Oi = Os`, no shader runs), with two additions made **at shade time**:

1. **Presence is folded into `Oi`** (D16, FR-015): `Oi = Os * presence(tree)`, presence is the weight of the `transparent` component when the tree has one (`closureTreePresence()`, `closureTree.h`) and **1 when it has none**, told apart by `closureTreeHasTransparent()` (stop S2, maintainer, 2026-12-16: `closureTreePresence()` alone answers 0 for a tree with no `transparent` component, which would make every plain Bxdf invisible; the one hole of a sentinel reading, a `transparent` of weight 0 read as opaque, is closed by the new accessor). This must happen before `CReyes::shadeGrid`'s opacity scan (`reyes.cpp`, the loop that sets
   `RASTER_TRANSPARENT`), or a half-present grid takes the opaque path and culls what is behind it. Under `classic` nothing changes (the step
   is not reached without a consumer).
2. **The vertex record keeps what the lighting needs later**, in a per-grid *tree field* (data-model.md, `CTreeField`): for each vertex and
   each time key the shading made (1, 2 or 17, R3.4), a copy of the tree (`closureTreeCopy()` into the field's own arena), the camera-space
   `P`, `Ng`, `I` and the folded `Oi`. The vertex record itself holds only sample-space positions (`reyes.cpp`, `camera2samples`), which cannot
   be unprojected under a lens offset (DOF) or orthographic projection without the frame's camera, so the camera-space values are copied from
   the batch (`ClosureBatch::P`, `Ng`, `I`, `closureConsumer.h`).

The copy is made by a **capture consumer** that `CHider::shadeSurface` (`shadingProducer.cpp`, the funnel of every hider batch) installs
on its own context when the caller armed a capture (`CReyes::shadeGrid`'s 2-D and 0-D point branches, which reach `shadeSurface` by different
routes, and `CCellShader::ensure`), so the capture is one function for reyes, zbuffer and the raytrace cells. The frame consumer refuses an
unarmed camera `Grid` batch (`CODE_BUG`), and reyes and zbuffer provide `surface-closures` only from the phase that arms their capture, so no
path can light at the vertices silently (FR-030).

**Atmosphere order.** `shade()` runs the atmosphere before `deliverClosures` (`shading.cpp:1741-1749`, `:1768`), which would fog `Ci = 0` of
a `Bxdf` batch. Under `direct` the atmosphere of a `Bxdf` batch runs after the consumer's outputs are copied (per-hit path) or, on the deferred
paths, on a staging buffer the film writer fills, inside the sample-point scope, before the hider writes the final colour, opacity and `Ci` channel
slots (decided at analyze, 2026-12-15, Q3 A). Stated limit: a fog that changes `Oi` does not revisit the depth and opacity decisions already taken
(R3.1), so it never culls or reveals fragments behind it. Classic plans keep today's order (`contracts/estimator-and-cells.md` section 3).

**Holdout** (FR-015, US6 AS3): a grid whose every vertex tree has a holdout weight of at least 1 adds `RASTER_MATTE` to the bits
`shadeGrid` publishes (the hider's matte behaviour, as an attribute `Matte` gives today); a partial holdout `h` scales the radiance by `1 - h`
at lighting and leaves the opacity alone, with one notice per frame (decided, M7, 2026-12-15).

**Alternatives.** Store the Bxdf's per-vertex *parameters* and call `buildPoint` at the sample: smaller, but only for Bxdf trees; spec 036's
closure-capable shaders produce trees that have no parameter record, so the field stores trees (D17: trees are the interchange).

---

## R3. D20 on reyes and zbuffer: lighting per visibility sample (the proof FR-030 asks for)

**Verdict: a sound design exists, and D20 is kept as written.** The design is **deferred lighting at the bucket's end** (a visibility buffer,
reference 8.2): the rasterizer records, per visible fragment, *which material point it is* instead of a lit colour; at `rasterEnd`, before
the transparency composite, the hider builds visibility-sample batches from the surviving fragments, the integrator lights them, and the
colours are written back into the fragments; the composite, the pixel filter and the outputs then run exactly as today.

### R3.1 Why deferral is sound here

Under `direct`, a `Bxdf` object's opacity does not depend on its lighting: `Oi = Os * presence` is fixed at shade time (R2). Everything the
rasterizer decides from a fragment, namely the depth test and its tie key (`rasterTie.h`), the opaque-depth culling of later objects
(`CReyes::render`'s `maxDepth`), `RASTER_TRANSPARENT`, the opacity threshold, the fragment list's depth order and the matte marker, depends
on depth and opacity only. So the set of fragments that survive in a bucket, and their order, are final before any colour is known. **Only
colour is deferred**; nothing the hider decides waits on it. A fragment hidden behind an opaque one is deleted by `updateOpaque()` before the
resolve and is never lit (no overdraw cost).

### R3.2 The hook in the rasterizers (gotcha 47's precedent)

- A new grid flag `RASTER_DEFERRED_LIGHTING` (`1 << 15`, `rasterFlags.h`), **above `RASTER_GLOBAL_MASK`** like `RASTER_CONSTANT_SHADING`
  (`rasterFlags.h:45`): it is not part of the draw dispatch, so the generated `stochasticPrimitives.h` is unchanged (no new function, no
  new switch case). `shadeGrid` sets it with the other shaded bits when the capture consumer stored a tree field for the grid.
- It is read **once per grid** with a plain load, next to `constantShading` (`stochasticQuad.h:52`), in `stochasticQuad.h`,
  `stochasticPoint.h`, `zbufferQuad.h` and `zbufferPoint.h`.
- In `drawPixel()` (both the opaque and the transparent forms, `stochasticQuad.h:228` and `:275`) and in `recordPixel()`
  (`zbufferQuad.h:73`), after `colorOpacityUpdate()`, a deferred grid writes a **material reference** for the fragment: the grid, the index of
  the quad's `v0` vertex, `cu`, `cv` (the `flatUV()` values, so `ShadingInterpolation "constant"` keeps its v0-corner rule, gotcha 47) and,
  for a moving fragment, `jt` before `strataSetup()` rescales it. The colour the macros interpolate is the vertex `Ci`, which is 0 for a
  deferred grid; the opacity is the vertex `Oi` (R2), interpolated as today.
- **Classic arithmetic is untouched**: no expression of `colorOpacityUpdate()`, `drawExtraSamples()`, `checkPixel()` or the depth filters
  changes; the new store sits behind a branch on a per-grid constant that is false for every grid of a frame without `direct`.

### R3.3 Where the reference is kept

- **Stale references.** The opaque path reuses `pixel->last` and the transparent path recycles fragments from a free list, so in a direct
  bucket **every** fragment or sample store writes the reference (null for a grid that is not deferred); otherwise a `Surface` fragment that
  replaces a `Bxdf` fragment would keep the old reference and the resolve would repaint it. The test is a per-bucket constant, false in a classic
  frame (`contracts/visibility-samples.md` section 3, `D20_MixedSurfaceOverBxdf_*`).
- **reyes (`CStochastic`)**: `CFragment` gains one pointer, `deferred` (null unless the grid is deferred), to a `CDeferredRef` taken from a
  bucket-local pool allocated in the thread memory **only in a direct frame**. The 8 bytes per fragment are the only change to classic
  memory; no value read or written by a classic frame changes (the byte oracle proves it, R13). Alternative: a parallel array indexed by the
  fragment, rejected because fragments come from a free list with no stable index.
- **zbuffer (`CZbuffer`)**: a per-sample `CDeferredRef *` array beside `fb`, allocated in `rasterBegin` only in a direct frame. zbuffer
  keeps one opaque sample per position (no transparency), so one reference per sample suffices.
- **The sample key**: `CPixel` stores none today. A direct frame allocates a per-sample key array in `rasterBegin`, filled from the same
  `CSampler::cameraSample(...)` call that sets the jitter (`stochastic.cpp:204`, which returns `CSampleValue::key`, `sampler.cpp:102`). A
  fragment of a transparent stack that is not the front one takes `childKey(sampleKey, 0, kDirectLayerSite, layerOrdinal, 0)`, where the
  ordinal is its position in the depth-sorted list from the front: deterministic, since the order is depth with ties broken by the tie key.

### R3.4 What the resolve needs from the grid, and its lifetime

- **Tree field (R2)**: per vertex and time key. The time keys are the ones the grid was shaded at: 1 for a static grid and for zbuffer (time
  0, spec 054 RQ5); 2 for a moving grid under `camerahits` `hits` (stages 0 and 1); 17 for a grid with strata (stage 0, the 15 slots of
  `shadeStrata`, stage 1; `reyes.h` `hasStrata`). A sample at time `t` uses the two keys that bound it with the weight the rasterizer uses
  (`strataSetup()`: `k = min(floor(16 t), 15)`, `f = 16 t - k`; or `jt` itself for two stages).
- **Lifetime.** `CReyes::render` calls `objectDefer()` and `flushObjects()` right after `rasterDrawPrimitives(grid)` (`reyes.cpp`, the grid
  branch of the bucket loop), and `flushObjects` deletes the grid when its `refCount` reaches 0, which happens in the **last** bucket that
  draws it, **before** that bucket's `rasterEnd`. So a deferred grid must be pinned: when a bucket first draws a deferred grid it takes one
  more reference, under the grid's mutex (the same lock and counter `flushObjects` uses), and appends the grid to a bucket-local pin list;
  after the resolve, the list is released with the existing `flushObjects` macro. The tree field is freed with the grid (`deleteObject`). No
  new synchronisation primitive is added. Without the pin, the design is not sound: a `CDeferredRef` would point at a freed grid.

### R3.5 The resolve

`CStochastic::rasterEnd` and `CZbuffer::rasterEnd` call `CHider::resolveVisibilitySamples(...)` before compositing when the bucket holds at
least one deferred reference (`deepShadowCompute()` is never deferred: a deep-shadow render has no `direct` cell, it needs `deep-shadow-output`
and lighting does not enter it). The resolve:

1. walks the samples of the bucket in raster order and, for each, the fragments from the front to the opaque one, collecting the deferred
   ones (the sample's key, layer ordinal, grid, quad, `cu`, `cv`, `t`);
2. groups them by grid in order of first appearance (a grid is one object, one attribute scope: one light list);
3. for each group, in chunks of at most `geometryFrame().maxGridSize` samples, reconstructs each sample: `P`, `Ng`, `I` by the bilinear blend
   of the quad's four corners at the two time keys (the rasterizer's own lerp shapes), `Ng` and `I` renormalised, the opacity from the
   fragment, and **one tree by FR-031** over the 4 (or 8, with two time keys) corner trees (R9);
4. calls the frame's integrator `render` with the batch and a film record whose `write` stores each sample's radiance into its fragment's
   colour and into the extra-sample slot of every display channel fed by `Ci` (the offsets come from the integrator frame, R8: no new
   `CRenderer::` read in a hider file);
5. releases the pins.

The batch key of the 0-D state the integrator opens is `mix(grid's stable id, bucket x, bucket y, chunk ordinal)`: a function of the
scene and the bucket grid only, the same at any `-t:N` and on a `-P:N` server, which renders the same buckets.

### R3.6 Raytrace (delivered first) uses the same reconstruction

`CCellShader::Entry` gains the same tree field (captured by the same consumer during `ensure`), and `shadeHits` builds the batch from its
hits: `P` from the ray (`origin + t dir`), `Ng` from the hit, `I = P` (perspective) or the camera axis (orthographic), the opacity and the tree
by FR-031 from the cell's corners (`CCellHit::corner`, `s`, `r`) and the hit's two strata. **`wo` is `-normalize(I)` on every hider, never the
lens ray's direction**: the lens affects visibility only (spec edge case), and the hiders then agree on `wo` under depth of field.

### R3.7 Cost model and the measured gate

| Quantity | `classic` | `direct`, deferred |
|---|---|---|
| material evaluations (shader or `build`) | one per grid vertex per time key | the same (unchanged) |
| light evaluations, probes, BSDF evaluations | one light run per grid vertex (inside the shader) | one per **visible fragment** per light per light sample; with MIS a second probe and a BSDF sample per non-delta light sample |
| per pixel, opaque surface | `1 / ShadingRate` vertices | `PixelSamples` (x by y) fragments |

So at `ShadingRate 1` lighting costs `PixelSamples` times as many evaluations as vertex lighting: 4 at `PixelSamples 2 2`, 16 at `4 4`, plus
the transparent layers. The raytrace hider already pays the same ratio for its camera hits under `hits` (spec 054 measured 3.64 s with
`hits` against 1.13 s with `cells` on its static test scene, `RENDER_ARCHITECTURE_REFERENCES.md` 8.1), and every renderer that lights per
sample (RIS) does. This cost is D20's, not this design's: lighting at visibility samples cannot cost less than one evaluation per visible
sample, and the deferral spends exactly that (no overdraw).

Memory, per deferred grid while pinned: `vertices x keys x (tree + 52 bytes)`. A plastic tree is an add node (24 bytes) and two components
(diffuse `16 + 12`, microfacet `16 + 32`, `closureBuiltins.h:74-79`), about 104 bytes with alignment. A 16 x 16 grid (289 vertices) holds about
45 KB with one key and about 760 KB with 17. A bucket pins only the grids it draws, and REYES already keeps every grid alive until its last
bucket. Per fragment: 8 bytes of pointer (classic and direct) plus a 24-byte `CDeferredRef` (direct only).

**Gate (task, Phase 5's first task).** Before the full reyes work, a prototype of R3.2 to R3.5 that lights with a constant colour is
measured through `cpujob` against the raytrace direct render of the same scene (time and peak RSS). Budget (decided, M1, 2026-12-15): if reyes direct is
more than **2x** raytrace direct's time, or its peak RSS more than **2x** classic reyes's, the implementer stops and reports before the rest of
Phase 5.

### R3.8 Alternatives considered

| Option | Verdict |
|---|---|
| **A. Deferred lighting at `rasterEnd` (chosen)** | D20 as written; no overdraw; batched light-shader runs; no dispatch change; classic arithmetic untouched |
| B. Light in `drawPixel` as each fragment lands | rejected: lights hidden fragments (overdraw), and runs a light shader one point at a time inside the inner loop (no batching), from inside the rasterizer, where no shading state can be opened safely |
| C. Light at grid vertices and interpolate (the `classic` frequency) | **amends D20**; not planned. Listed only so the maintainer sees the alternative that was set aside |
| D. Dice at a finer rate under `direct` | changes `ShadingRate`'s meaning (D20: one control for every hider); rejected |

---

## R4. The estimator (FR-010 to FR-016)

For one visibility sample with tree `T`, shading frame from `T` (the tree's own normal per lobe, FR-016's "the shading frame is the tree's own"),
`wo = -normalize(I)`, the eligible lights `E` (the service's `eligibleLights`, the rule `illuminance` uses):

```
Lo = emission(T)                                                  (closureTreeEmission, unscaled: FR-012)
for each light l in E, sampleable:
    if l is delta (DELTA_POSITION, DELTA_DIRECTION):              one sample
        Lo += pi * f(wo, wi) * C * V * |cos theta_i|
    else (AREA, INFINITE): n = lightsamples, j = 0 .. n-1
        light strategy:  wi, C, p_l   (p_l solid angle; boundarea converted, R10)
        Lo += pi / n * w_l * f(wo, wi) * L(wi) * V * |cos theta_i| / p_l
        BSDF strategy:   wi', f, p_b  (OrBsdfTable::sample; a delta lobe has p_b = DELTA)
        hit = the light's emitter along wi' (R10); if hit:
        Lo += pi / n * w_b * f(wo, wi') * L(wi') * V' * |cos theta_i'| / p_b
radiance = Os * presence * (1 - holdout) * Lo                      (premultiplied, FR-015; Oi = Os * presence, R2)
```

- **The factor `pi`** (FR-012, clarification 2): the built-in `diffuse` lobe is `Kd / pi` (`bsdfComponents.cpp`) and RSL `diffuse()` has no
  `1/pi` (`DIFFUSEEXPR`), so `pi * (Kd / pi) * C * cos` equals `matte`'s `Kd * C * cos`. It multiplies every light term, never the emission.
- **`L` for a light strategy**: for a delta or classic light, `C` is its `Cl` (irradiance-carrying, exactly what `illuminance` reads); for a
  `boundarea` sample `C` carries `cos theta_l / r^2` (C-1), so `L = C r^2 / |cos theta_l|` and `p_l = p_A r^2 / |cos theta_l|`: the ratio
  `L / p_l = C / p_A` is the 041 consumer formula, so the two forms agree bit for bit when MIS is off (`w_l = 1`).
- **Selection**: every eligible light is sampled (selection probability 1, FR-013); `pdfSelect` of the service is 1 for a direct query made
  per light with `sampleLight`. Classic lights give one entry per executed construct (`LIGHT_SERVICE.md` "One sample per entry"); every
  entry that keeps the point is summed (exactly what `illuminance` sums).
- **`__nondiffuse` / `__nonspecular`** (FR-014): the answer carries them per entry (`OrDirectAnswer::nonDiffuse`, `nonSpecular`); the
  diffuse-like lobes (`diffuse`, `oren_nayar`) are scaled by `1 - nonDiffuse`, the glossy ones (`microfacet`, `reflection`) by
  `1 - nonSpecular`. This needs the per-lobe split of `f`: the estimator evaluates the flattened lobe list (`closureFlatten`) in two groups
  through the same `OrBsdfTable` (no second BSDF implementation, D19).
- **Notices (once per frame, `ClosureFrame::firstInFrame`)**: an `AMBIENT` light (FR-016, clarification 8), a `CONE` light and the `rsl2`
  slot (one per light per frame), a tree with a delta lobe (planned one per Bxdf name; **built once per frame**, the work record carries no Bxdf name: an open maintainer item), a `Bxdf` object with a volume shader bound (FR-021: once per frame per path, converge 2026-12-17), a
  display channel named after a shader output variable (edge case "AOVs").
- **Visibility** (FR-011): `CLightService::visibility(..., APPROXIMATE, ...)`: a self-shadowing classic light is used as computed, every other
  light is probed with the 057 rule (`ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE`) and its own emitters excluded. A probe at the maximum depth answers
  `APPROXIMATE` with transmittance 1 (`LIGHT_SERVICE.md` "Visibility"), which `direct` takes as unblocked, as `illuminance` does today.
- **Grazing and below the horizon**: `f` is 0 below the tree's hemisphere (OrBsdfTable), `|cos|` never negative; a sample whose `p_l` or
  `p_b` is 0 contributes nothing; nothing divides by 0 (pinned by a unit test with NaN and infinity checks).

---

## R5. The consumer contract (FR-050, C-1)

**Decision (M4 A, decided 2026-12-15).** Amend `IClosureConsumer` rather than replace it:

- `ClosureBatch` gains two optional outputs, `float *Ci, *Oi` (stride 3, `numPoints` entries; null when the caller wants no output), and
  `const float *Os` (the batch's opacity). When a consumer writes them, `deliverClosures` copies them into `VARIABLE_CI`/`VARIABLE_OI` of the
  state before the batch's arena is released, so every hider path that reads `Ci`/`Oi` after `shade()` (the primary bundle, the trace
  bundles, the cells' fallback copy) receives the lit result with no edit.
- The rule "must not call back into the context's shading entry points" stays for `shade`, `iterateLights` and `execute`, and **gains two
  named exceptions**: the light service (`CLightService` queries and `visibility`) and the sample-point scope (R6). Both save and restore the
  state byte for byte (041's `LightRunScope`; R6's scope).
- **Which consumer.** Two are installed under `direct`: the integrator's (a frame slot, below) lights per-hit batches inline (R1, third row);
  the hider's capture consumer, set on its own context only around its camera grid shading (R2), stores trees for deferral. Under `classic`
  neither exists, so `planSurfaceStep` takes today's path (IR-026 for a `Bxdf`).
- **The frame slot.** `CShadingContext` gains a static *frame* consumer, read between the context's own and the process default
  (`closureConsumer()`: context, then frame, then default), and `usedShaderParameters()` (`shaderParameters.cpp:50`) asks "is any of the
  frame or default consumers installed". The core installs the integrator's consumer at `beginFrame` (on the main thread, before the world
  block's statements run) and removes it at `endFrame`. **A `Bxdf` bound before `WorldBegin`** had its `usedParameters` computed with no
  consumer, so `RiWorldBegin` recomputes the current attributes' `usedParameters` once after the install; with no consumer (classic) this is
  a no-op by construction. Tests that install a process-default consumer keep working: under `direct` the frame consumer wins over it.
- The two 035 documents (`consumer-and-backend.md`, `closuremode.md`) and `CLOSURES.md` change in step; `Closure_*` and `ClosureDet_*` keep
  their expectations (no consumer writes an output in them, and no test installs a frame consumer).

**Alternative B.** An integrator-owned interface (`IShadingPointSink`) that replaces the hook for `direct`, leaving `IClosureConsumer` for
tests. Cleaner separation, but two hooks at the same place in `shade()`, and spec 036's capable shaders would have to be wired to both.

---

## R6. Evaluating classic and bound lights at sample points (FR-051, C-2)

**Decision.** A Shading entry point that opens a 0-D state for a set of points and restores the previous one on every exit, the form of
041's `EmissionStateScope` (`LIGHT_SERVICE.md` "Emission"):

```
class CShadingContext::SamplePointScope   // shading.h, RAII
  SamplePointScope(CShadingContext &, const SamplePointBatch &);   // n <= maxGridSize
  ~SamplePointScope();                                              // restores state, inShadow, the draw cursor, the free list
```

It takes a state from the free list, sets `shadingDim` 0-D, `numVertices = numRealVertices = n`, fills `P`, `N` (the tree's shading normal,
for `illuminance`-style cones), `Ng`, `I`, `time` (the sample times as shutter fractions), `pointKeys` (the sample keys, so a classic light's
`random()` draws from the sample's own sub-stream), `batchKey` (R3.5), and the shaded object (`setShadedObject`: the grid's object, its
attributes and handle), so `eligibleLights` lists that object's lights. Inside it a `classic` or `boundarea` query is defined (it is a
shading call); outside it they still answer `UNAVAILABLE`. It is an internal Shading entry point (`CShadingContext` is not versioned); the
**light ABI** steps to 1.1.0 for a different reason (R10).

**Alternative.** Running the lights in the grid's own shading state at shade time and storing the light samples: that is lighting at the
vertices (R3.8 C), rejected.

---

## R7. The integrator interface 2.1.0 (FR-002)

**Decision (M5 A, decided 2026-12-15).** Append to `OrIntegratorTable` one slot, read when `structSize` covers it:

```c
OrStatus (*render)(OrIntegratorInstance *, const OrTransportHost *host, const OrRenderWork *work);
```

`OrTransportHost` and `OrIntegratorFrame` gain their members (data-model.md): the host carries a C table of **transport services**
(`OrTransportServices`: lights, BSDF, tree accessors, sampling, the sample-point scope, the emitter query) bound to the calling thread's
context; the frame carries the frame's settings and the film layout (R8). `classic` takes the 2.1.0 `structSize` with `render = NULL` (the
030 tests build every table from `sizeof(OrIntegratorTable)` and `OR_INTEGRATOR_ABI_VERSION`); a null `render` is never given work, and its
`configure`/`prepare`/`finish` counts stay as 030 pins them. A 2.0.0-sized table is still accepted (the `structSize` floor stays at `finish`).

The services are a **C table now** (A), and the built-in `direct` calls them through it, so the boundary the 051 loader exposes is the one
042 exercised (D7, D8, D30(3)). Alternative **B**: an opaque pointer to a C++ facade now and the C table in 051; less code in 042, but the
first external integrator would meet an interface no built-in has used.

**Capabilities (FR-003).** `light-sampling`, `ray-occlusion` and `surface-closures` move from reserved to defined at 1.0.0 (the capability
vocabulary is versioned with the integrator interface: 2.1.0). `direct` requires all three; reyes, zbuffer and raytrace provide them; photon
does not, so `Hider "photon"` with `Integrator "direct"` keeps 030's refusal (`CODE_LIMIT`, no output). **`ray-occlusion` on reyes and zbuffer**
is evidenced by spec 057: its bound-light shadow probes go through `ITracer::occluded` on all three camera hiders
(`tests/arealight/CMakeLists.txt:236` and `:288`, `foreach(_h reyes zbuffer raytrace)`). The registry tests check inclusion and exclusion of
the five 2.0.0 names only (`tests/unit/registry/test_registry_hider_table.cpp:124-131`), so adding names leaves them as they are. No fourth
name (for example "visibility samples") is added: every camera hider must do R3 (FR-032), so it is not a negotiable property.

---

## R8. The film record and the hand-off to spec 064 (#345)

**Decision (M5 A, decided 2026-12-15).** The integrator writes its results through `OrTransportFilm`, a Transport-owned C table (`src/ri/transport/film.h`),
extendable by `structSize`:

```c
typedef struct OrTransportFilm {
    uint32_t structSize;
    void *context;                                   /* the writer's own */
    void (*writeSamples)(void *context, int first, int n, const float *radiance, const float *opacity);  /* 3 + 3 per sample */
} OrTransportFilm;
```

In 042 the **hider** implements it per batch (it writes fragment colours, the cell outputs, or a consumer batch's `Ci`/`Oi`), and the
**core** describes the film's layout in `OrIntegratorFrame` (the extra-sample offsets of channels fed by `Ci`, the channel count), so no hider
file adds a `CRenderer::` read (R12). Spec 064 removes the hiders' remaining film reads (the channel orders, `sampleDefaults`, the pixel filter,
the commit, `-P:N`, deep shadow) by **appending** members to the same `OrIntegratorFrame` layout record and to `OrTransportFilm` (a bucket commit,
a channel-layout query, a filter description), implemented by the core: one film service, as #345 requires. 042 adds nothing 064 would have to
remove. Recorded in the plan's hand-off section.

**Alternative.** Plain output arrays in the work record: simplest, but 064 would then have to design the film from nothing and migrate 042's
callers.

---

## R9. The corner closure-tree rule (FR-031)

`closureTreeBlend` (`src/libshader/closures/closureBlend.{h,cpp}`, Shading, pure): given `m` corner trees (4, or 8 with two time keys), their
weights `w_k` (the bilinear weights times `1 - f` and `f`, summing to 1) and a number `u` in [0, 1):

1. **Same shape**: every tree has the same node structure (component, add, multiply) in 035's stable node order and the same component ids;
   null trees count as a shape (all null: the result is null).
2. Same shape: one tree with each node's weight blended by `w_k` and each parameter block blended by the component's **blend descriptor**:
   floats and colours linearly, normals linearly then renormalised (a zero sum takes the corner of greatest weight), and fields that are not
   blendable (`eta`, distribution names, flags) from the corner of greatest weight (ties: the lowest index). Descriptors exist for the eight
   built-in components (`closureRegistry.cpp`), kept in Shading beside the registry; a component with no descriptor makes the shapes differ.
3. Otherwise: corner `k` is chosen when `u` falls in its slot of the cumulative weights (stable corner order: v0, v1, v2, v3, then the second
   time key's), and its tree is used whole.

`u` comes from `kDirectCornerSite` keyed by the visibility sample (R11), so the result is a pure function of the sample. The descriptors are
internal (not a closure-ABI change: closure ABI 1.0.0 stays). Unit tests: equal trees give the same tree bit for bit; blend weights at a corner
give that corner; normals stay unit; differing shapes choose with the expected frequencies over a key grid.

---

## R10. MIS and the pdf contract (FR-034, FR-035)

**Scope.** The classic adapter classifies an RSL light as `DELTA_POSITION`, `DELTA_DIRECTION`, `CONE` or `AMBIENT`
(`LIGHT_SERVICE.md` "Named classes"), so **MIS applies to `boundarea` lights and to the seam's area kinds** (`rect`, `sphere`, `mesh`,
`environment`); a delta light takes weight 1 (FR-035).

**The pdf contract** (`contracts/mis-pdf.md`, a header-only `src/libshader/lights/misContract.h`, pure, testable with doubles and without
the integrator, so spec 062 can test its environment light against it):

- `solidAngleFromArea(pA, r2, cosLight) = pA * r2 / |cosLight|` (0 when `cosLight` is 0); the emitter normal is the sample's `OrLightPoint`'s.
- `powerHeuristic(pa, pb) = pa^2 / (pa^2 + pb^2)`, with `w_l + w_b = 1` exactly when both are finite and positive; a delta light: `w_l = 1`;
  a delta lobe: `w_b = 1` and it is never evaluated by light sampling.
- The measure table of `LIGHT_SERVICE.md` gains a row per strategy (which density, which measure, which conversion), compared with the code by
  `Direct_DocPaths`.

**Gap 1: the emitter a BSDF ray hits (decided, M2 A, 2026-12-15).** Emitters need not carry `transmission` visibility, so a probe filtered by that flag never sees
them; and for `p_l` to be the density of the light strategy at the hit, the hit must lie on the **geometry the light strategy samples**, which
is the emitter set's tables (`CEmitterSet::sample`, `emitterRegistry.h:86`: exact for triangles, planar quads and the quadrics, tessellated
for patches and NURBS). The options were:

- **A (chosen): intersect the light's own tables**, then probe. `CEmitterSet::intersect(origin, dir, time)` (Geometry, pure, over the
  same tables `sample` draws from, a per-set bounding hierarchy over the faces built in `resolve`; a trimmed face tests `trimAccepts` as
  `sample` does; a leaf with motion is placed at the ray's time, a static one is the shutter-open table, converge 2026-12-17; a quadric is a K = 24 tessellation plus Newton, decision B), reached from Shading through a new member of `IAreaLightSampler` (`intersectEmitters`, with a default body that answers "no
  hit"). `V` is the existing `ITracer::occluded` probe from the receiver to the hit, with the light excluded by identity, so both strategies
  see exactly the same occluders. **`kRendererServicesVersion` 2.9.0 -> 2.10.0** (MINOR, additive: `areaLightSampler.h` is part of the versioned
  services, gotcha 28's 2.6.0 row).
- B (set aside): an `ITracer` nearest-hit query that accepts an object whose `attributes->areaLight` is the light whatever its flags, on the true
  geometry; services 2.10.0 too, and a change to Geometry's intersection gates (`surface.cpp`, the three emitter-identity gates of 057). The
  hit lies on the true surface while the light samples the tables, so `p_l` is inconsistent for tessellated emitters (a bias in the weights).
- C: no BSDF strategy for bound lights (MIS for the seam kinds only): contradicts clarification 3; set aside.

**Gap 2: a light's contribution along a given direction, for the real receiver (decided, M3 A, 2026-12-15).** `sampleLight` draws its own point; `evalEmission`
evaluates a bound light with the receiver at unit distance, which equals the needed value only for a shader that is exactly inverse-square.
**Decided: light ABI 1.0.0 -> 1.1.0** (MINOR, additive), an optional slot after `evalEmission`:

```c
void (*evalDirect)(OrLightInstance *, OrLightHost *, const OrLightRefBatch *, const float *wi, OrDirectSamples *out);
```

"the light's entry along `wi` from each reference point: `NO_SAMPLE` when the direction misses the light, else the contribution, the point
and the density in the measure `sampleDirect` would give". `rect`, `sphere`, `mesh` and `environment` implement it analytically; `boundarea`
finds the emitter point through `intersectEmitters` and runs the light shader once, 0-D, at that point with the real receiver (the same
composite `sampleLight` uses, a point given instead of drawn); `point`, `spot`, `distant` and `classic` leave it null (delta: no BSDF
strategy). `CLightService::evalLight(ref, list, handle, wi)` is the service entry. A kind without the slot takes light sampling only, with
weight 1, and one notice per kind per frame.

---

## R11. Sample sites (FR-036)

`src/common/sampling.h` gains, with spec 042 as owner, and a line reserving `0xFF40`-`0xFF4F` for spec 062 (#324):

| Site | Name | Draws |
|---|---|---|
| `0xFF50` | `kDirectBsdfSite` | the BSDF strategy's lobe and direction, `occurrence` = light ordinal, `sampleIndex` = j |
| `0xFF51` | `kDirectCornerSite` | the FR-031 corner choice |
| `0xFF52` | `kDirectMisProbeSite` | reserved, unused: the BSDF strategy's probe goes through the visibility service (`kLightVisibilitySite`, 041) |
| `0xFF53` | `kDirectLayerSite` | the `childKey` site of the k-th transparent layer of a visibility sample (R3.3): derived, never drawn at |
| `0xFF54`-`0xFF5F` | reserved for 042 | |

The light strategy draws through 041's `kLightDirectSite` and `kLightVisibilitySite` with the light's key and `j` (`lightKeys.h`), never a
site of this block. Checked against the tree on 2026-12-15: no `0xFF4x` or `0xFF5x` literal exists in `src/` or `tests/`.

---

## R12. Principle VIII placement and the allowlist

| New code | Domain | Depends on |
|---|---|---|
| `src/ri/transport/directIntegrator.{h,cpp}`, `film.h`, `transportServices.h`, `integratorAbi.h` 2.1.0 | Transport | Shading (lights, closures, `misContract.h`), Graphics State, Infra |
| `src/libshader/closures/closureBlend.*`, the consumer amendment, `SamplePointScope`, `misContract.h`, `evalDirect` of the kinds | Shading | Infra, Graphics State |
| `CEmitterSet::intersect` | Geometry | Infra, Graphics State |
| `visibilitySamples.{h,cpp}`, the capture consumer, the rasterizer hooks, `CTreeField` | Hiders | Geometry, Shading, Transport |
| the services table implementation, the frame consumer install, the film layout, the `surfacefallback` token | renderer core, Graphics State, Scene Interface | as today |

Every edge is in `tests/architecture/domain-rules.txt` (Transport -> GraphicsState Geometry Shading; Hiders -> ... Transport). No allowlist line
is added, and **no hider file adds a `CRenderer::` reference** (the allowlist and the metric are per file and symbol,
`tests/architecture/allowlist.txt`): frame values come from `frameParams()`, `geometryFrame()` (`maxGridSize`) and the integrator frame (the film
layout), and the integrator reaches a hider through `CHider::attachTransport(...)`, called by the core in `beginFrame` (core -> Hiders, allowed),
the pattern of `CRaytracer::attachCellShader`.

---

## R13. Inertness under `classic` (FR-038, US4)

A frame without `Integrator "direct"` installs no frame consumer and no capture consumer, so `planSurfaceStep` takes today's rows, no grid gets
`RASTER_DEFERRED_LIGHTING`, no deferred pool or key array is allocated, the resolve finds nothing and is skipped, and the integrator's `render` is
never called. The only change a classic frame executes is a not-taken branch per drawn pixel and an 8-byte null field per fragment. Proof: the
byte oracle (`specs/041-light-service/tools/oracle.py`, the same tool as 052's apart from the spec number, copied to
`specs/042-direct-integrator/tools/oracle.py` with this spec's scene list) over every existing scene, starting tree against spec tree, macOS and Linux, plus the everyday run, the default determinism set and the
sweep, as specs 041 and 052 did. **`Surface`-only scenes under `direct`** (SC-003) take the same path as classic for every object (no `Bxdf`, so
no tree, no deferral): byte-identical by the same argument, tested per hider.

---

## R14. Blockers and open bugs (A1 re-check; corrected 2026-12-15)

**#158 is merged on master** (`64907f9b`): it is no longer open, and the branch takes it when master is merged in before implement.
#144, #202 and #166 are in progress in the bug-fix session. None of them is needed by a requirement. The matrix and parity scenes avoid
implicit surfaces (#144), depth of field (#166's noise) and `gather()` with a category (#202). Master is merged into this branch before
implement; if any of these fixes landed by then, the scenes that record images are re-measured first, as the spec's "Overlaps" requires.

#279 (cell grids shade vertices no ray sees) costs material evaluations only: deferral lights only visible samples, so under `direct` it adds
no light evaluation. #294 (a bound light's moving defaults) is unchanged; `LightBound_MovingDefault294` keeps its expectation.

---

## R15. The emissive Bxdf (FR-052)

Name `emissive`, registered like the four built-ins (`builtinBxdfs.cpp:260-272`), one parameter `color emittance` (default (1,1,1), range
[0, +inf)), `connectable` 1 (a pattern may drive it, Bxdf interface 1.1.0), its tree `uniform_edf(emittance)`. Checked 2026-12-15: no shader
or test file named `emissive` exists (`find shaders tests -iname 'emissive*'` is empty; no `"emissive"` literal in `src`, `tests` or `shaders`),
so D9's resolution (registry first) meets no `.sl` of that name. A registration: the Bxdf interface stays 1.1.0 and the closure ABI 1.0.0 (A8).
Under `classic` it is the IR-026 cell (substitute surface, one warning).

---

## R16. Tolerances and the plastic comparison (FR-039, SC-006)

- Closed forms (SC-001): a delta light on a Lambertian plane is one sample, no noise: compared to float rounding (a relative 1e-5 on 8-bit or
  float output, recorded at first measurement).
- Monte Carlo cases (bound light irradiance, MIS against light-only, parity): the tolerance is `k` standard deviations of the estimator,
  measured over 30 seeds (spec 039's methodology), `k` = 4, recorded in `validation.md` at the first measurement and never widened.
- **Plastic (decided, M6 A, 2026-12-15).**
  - The two highlights differ by construction: RSL `specular()` is `(N.H)^(10/roughness)` (`specularTerm.h`), while the built-in plastic is GGX with `alpha = roughness`.
  - The **diffuse-only** comparison (`Ks 0`) is equal by FR-012 and is checked at the noise tolerance now.
  - The **full** comparison's tolerance is recorded at its first measurement, in Phase 3. That task **stops for the maintainer's approval**, and the approved value is never widened afterwards.
  - The spec's US5 AS3 and SC-006 are worded to match.

---

## R17. The fallback token (FR-017 to FR-019)

`"shade" "string surfacefallback"`, values `emission` (default), `hybrid`, `error`, through the four layers as `closuremode` went
(spec 035): the token `RI_SURFACEFALLBACK` (`ri.h`/`ri.cpp`, `riVocabulary.h`, `riTokens.cpp`: gotcha 22's three lists), the parse in
`RiAttributeV`/`RiOptionV`, storage `CAttributes::surfaceFallback` and `COptions::surfaceFallback` (a `uint8_t` of a `SurfaceFallback` enum in
`stateVocabulary.h`), the pre-declaration in `initDeclarations()` (the declared set grows by one name: `declared_set.txt` moves with it, as 054's
`camerahits` did). A bad value is `CODE_RANGE` and keeps the previous value. `ribOut` writes it; the Python and Lua helpers gain it. Read in
`planSurfaceStep` through `ClosureFrame` (the frame's integrator kind and the option) and the attributes (the attribute wins). Under `classic`
it is never read.
