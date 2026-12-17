# Contract: lighting per visibility sample on every camera hider (FR-030 to FR-033, D20)

**Domains**: Hiders (`src/ri/hiders/`), Shading (the corner rule, `closureBlend.*`). Research R3 (the proof), R9.

## 1. The rule

Under `direct`, for a `Bxdf`-governed object: **geometry per hit** (the visibility sample's `P`, `Ng`), **material per cell** (the tree,
the shading normal, the patterns, the opacity and presence, evaluated at the grid vertices at `ShadingRate`, as REYES dices), **lighting per
visibility sample** (one `render` evaluation per visible sample, per layer of a transparent stack). The same on reyes, zbuffer and raytrace;
`camerahits` `hits` shades the material per hit on raytrace (FR-033). Implemented once (`CHider`), no hider-specific special case.

## 2. Capture (all three camera hiders)

The capture is armed by the caller that will defer, never inferred from a batch's shape: `CReyes::shadeGrid` (both its 2-D and its 0-D
point branch, and `shadeStrata`; the point branch calls `shadeSurface` directly, `reyes.cpp:885-925`, not `shadeGridVertices`) and
`CCellShader::ensure` open a `CHider::DeferredCapture` guard (RAII) for their shading passes (never a P-only or displacement pass), and
`CHider::shadeSurface` (`shadingProducer.cpp`, the one funnel every hider batch goes through) installs the capture consumer on the context for
the call when a guard is open and the frame is direct, restoring the previous consumer on return. For a `Bxdf` batch the consumer:

- folds presence: it asks for outputs (`consumer-and-scope.md` section 1) and writes `Ci[i] = 0`, `Oi[i] = Os[i] * presence(tree[i])`, where presence is the weight of the `transparent` component when `closureTreeHasTransparent(tree[i])` and 1 when the tree has none (stop S2, 2026-12-16: `closureTreePresence` alone is 0 for a tree with no `transparent` component, which would hide every plain Bxdf),
  which `deliverClosures` copies into `VARIABLE_CI`/`VARIABLE_OI` before `shade()` returns, so `shadeGrid`'s opacity scan and
  `RASTER_TRANSPARENT` see it;
- copies, for each real vertex, the tree (`closureTreeCopy`), `P`, `Ng`, `I`, the folded `Oi` and the holdout weight into the owner's tree
  field at the current time key;
- marks the owner: a grid gets `RASTER_DEFERRED_LIGHTING` among the bits `shadeGrid` publishes with `publishShaded` (gotcha #112's single
  release store); a grid whose every vertex has holdout >= 1 also gets `RASTER_MATTE`.

A `Surface` batch is not captured (the colour path, FR-018).

**No silent vertex lighting.** The frame consumer (`direct`'s, `consumer-and-scope.md`) lights only per-hit batches: a secondary batch, or a
camera batch shaded per hit (raytrace `hits`, a cell fallback hit, a raytrace point hit, which is a `PointSet` batch). A camera batch of
shape `Grid` that reaches it (a camera grid nobody armed a capture for) is refused: black with opacity `Os`, and one `CODE_BUG` per frame. A
reyes point grid is a `PointSet` too and cannot be told from a raytrace point hit by its shape; it is covered by construction (the capture is
armed in `shadeGrid`'s point branch) and by `D20_PointsCaptured`. Until Phase 5 reyes
and zbuffer do not provide `surface-closures` (their provides arrays gain it in the phase that arms their capture), so the pair check refuses
`direct` on them with its existing `CODE_LIMIT` diagnostic: every intermediate phase is an image or an explicit diagnostic (D28), never vertex
lighting.

## 3. The rasterizer hook (reyes, zbuffer)

- `RASTER_DEFERRED_LIGHTING = 1 << 15` (`rasterFlags.h`), above `RASTER_GLOBAL_MASK`: not a dispatch bit. `stochasticPrimitives.h` is not
  regenerated or edited.
- Read once per grid: `[[maybe_unused]] const bool deferredLighting = (grid->flags & RASTER_DEFERRED_LIGHTING) != 0;` beside
  `constantShading` in `stochasticQuad.h`, `stochasticPoint.h`, `zbufferQuad.h`, `zbufferPoint.h`.
- `drawPixel()` (opaque and transparent forms) and `recordPixel()`: after the colour and opacity are stored, **in a direct bucket every
  store writes the reference field**: the sample's `CDeferredRef` for a deferred grid (`grid`, `vertex` = the `v0` index, `cu`, `cv`, `t` =
  the pixel's `jt` before `strataSetup()`; zbuffer `t = 0`), **null for any other grid**. The opaque path reuses `pixel->last` and the
  transparent path takes fragments from a free list, so a `Surface` fragment that replaces a `Bxdf` fragment would otherwise keep the old
  reference and the resolve would overwrite the `Surface`'s colour. The test is a per-bucket constant (`directBucket`, false in a classic frame),
  so a classic frame executes one not-taken branch per drawn sample and writes nothing. zbuffer's per-sample array follows the same rule.
- The bucket pins each deferred grid on first draw (`refCount++` under `grid->mutex`, the bucket's pin list) and releases the list with
  `flushObjects` after the resolve.

## 4. The resolve (`CHider::resolveVisibilitySamples`, `visibilitySamples.{h,cpp}`)

Called by `CStochastic::rasterEnd` and `CZbuffer::rasterEnd` before compositing, only when the bucket holds a deferred reference.

1. Collect, in sample raster order, then from front to back within a sample up to the opaque fragment, every deferred fragment with its
   sample key (layer 0) or `childKey(key, 0, kDirectLayerSite, layer, 0)` (layer >= 1).
2. Group by grid, groups in order of first appearance, each in collection order; chunk at `geometryFrame().maxGridSize`.
3. Reconstruct each sample: the quad's corners `v0..v3` at the two time keys bounding `t`; `P`, `Ng`, `I` by the rasterizer's bilinear and
   time lerp shapes (`Ng`, `I` renormalised); `Os` from the fragment; the tree by `closureTreeBlend` (section 6). A point grid uses its one
   vertex.
4. `render(work{scope = OPEN_SCOPE, film = the bucket's writer})`; the batch key of the opened scope is
   `mix(grid's stable id, bucket x, bucket y, chunk ordinal)`.
5. The film writer stores the radiance into the fragment's `color` and into each `Ci`-fed channel slot (`OrIntegratorFrame::ciChannelOffset`).
6. Composite, filter and commit as today.

## 5. Raytrace cells (delivered first)

`CCellShader::Entry` owns a tree field filled by the capture during `ensure`. `shadeHits`, for a `Bxdf` surface: per hit `P = origin + t dir`,
`Ng` from the hit, `I` the camera-space position vector (perspective) or the view axis (orthographic), `Os` and the tree by
`closureTreeBlend` over the hit's corners (`CCellHit::corner`, `s`, `r`) and its two strata (`f`); then `render(work{OPEN_SCOPE, film = the
primary bundle's Ci/Oi at the hit's index})`. A fallback hit and every hit under `hits` is shaded per hit and lit in the consumer path.
`wo = -normalize(I)` everywhere (never the lens ray's direction).

## 6. The corner rule (`closureTreeBlend`, Shading)

```cpp
const OrClosureNode *closureTreeBlend(int m, const OrClosureNode *const *trees, const float *weights, float u, CMemPage *&arena);
```

`m` is 4 or 8; weights sum to 1 (the bilinear weights `(1-s)(1-r), s(1-r), (1-s)r, s r` times `1 - f` for the first key and `f` for the second).
Same shape -> blended tree (LERP, NORMAL, PICK by the component's descriptor); else the corner whose cumulative slot contains `u`
(`u = get1D(kDirectCornerSite)` of the sample). Under `ShadingInterpolation "constant"` the weights are those of the v0 corner (1, 0, 0, 0).

## 7. Determinism

Every value above is a function of the bucket's contents and the sample keys; the batch composition depends on the bucket grid, never on the
thread. `-t:1` and `-t:4` give the same bytes, and a `-P:2` server renders the same buckets with the same keys.

## 8. Tests (label `direct_d20`; `direct` too)

`D20_HookClassicInert` (a classic frame: no deferred pool, no reference written; source scan that the generated file is unchanged),
`D20_MixedSurfaceOverBxdf_{reyes,zbuffer}` (a `Surface` sphere in front of, and behind, a `Bxdf` plane, opaque and transparent paths: the
`Surface` pixels are byte-identical to classic, the plane is lit), `D20_FrameConsumerRefusesGrids` (an unarmed camera grid reaching the frame
consumer is a `CODE_BUG`, never lit), `D20_PointsCaptured` (a reyes `Points` primitive with a `Bxdf` is deferred, not vertex-lit),
`D20_PinLifetime` (a grid drawn by several buckets is freed after the last bucket's resolve, never before: a counting observer),
`D20_DeferredEqualsInline` (raytrace `hits` against cells on a flat-material scene: the same estimator, equal within float rounding at the hit
points), `D20_ReconstructCorners` (P, Ng, I at quad corners equal the vertex values), `D20_TransparentLayers` (two half-present planes: each
layer lit with its own key), `D20_Constant` (`ShadingInterpolation "constant"` takes the v0 tree), `D20_Motion` (a moving grid with strata: the
tree and P at time t blend keys k and k+1), `ClosureBlend_*` (the rule's unit tests), and the Phase 5 cost gate (`Direct_Cost_*`, label
`direct-cost`, opt-in: time and peak RSS recorded, the M1 budget, decided 2026-12-15, checked by the implementer, not by ctest: stop and report if reyes direct exceeds 2x raytrace direct's
time or 2x classic reyes's peak RSS on the gate scene).
