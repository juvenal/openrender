# The direct integrator (spec 042)

`Integrator "direct"` lights `Bxdf` objects. It is the first integrator that renders: it takes the closure trees of a shaded object (spec 035), asks the light service
(spec 041) for the lights, the visibility and the densities, and writes the lit colour and opacity of each visibility sample. This guide is the one place the
conventions, the cell rules, the parameters and the MIS contract are written down; `Direct_DocPaths` compares it with the headers and with the contracts of
`specs/042-direct-integrator/contracts/`, so a number or a table row that drifts fails the check. The reasons for each decision are in
`specs/042-direct-integrator/research.md`, the interfaces in `specs/042-direct-integrator/contracts/`, the measurements in `specs/042-direct-integrator/validation.md`.

Under `Integrator "classic"` (the default) nothing in this guide applies: no image, file, key or hash changed (the byte oracle of 1144 scenes, the everyday run, the default determinism set
and the sweep equal the starting tree's, `validation.md`).

## 1. What it renders, and what it does not

- It lights a `Bxdf` object on the three camera hiders (`reyes`, `zbuffer`, `raytrace`). A `Surface` object keeps its shader (section 4). `photon` provides none of the three capabilities, so
  `photon` with `direct` is refused by the pair check with its existing `CODE_LIMIT` text and no frame starts.
- It is a direct-lighting integrator: one visibility sample, every eligible light, no bounce. A glossy or mirror lobe shows the emitters it sees (the MIS companion direction), never the rest of the scene.
- Colour in the new interfaces is `Spectrum` (three channels today); a closure-tree weight stays three channels (closure ABI 1.0.0).
- Spec 064 (the hider host interface: the film's layout, filter and deep shadow output) extended the film at integrator interface 2.2.0 and spec 062 (the environment light) extends the lights; section 13 lists what they rely on.

## 2. Versions

The integrator ABI version 2.2.0 (`src/ri/transport/integratorAbi.h`) is a MINOR step of 2.1.0 (spec 064 appends the film's layout, filter and deep output), which was a MINOR step of 2.0.0 and broke nothing a 2.0.0 table does: a table whose `structSize` ends at `finish` registers and is never rendered.
The light ABI version 1.1.0 (`src/libshader/lights/lightAbi.h`) adds the optional `evalDirect` slot. The renderer services version 2.10.2 (`src/libshader/shading/rendererServices.h`; 2.10.0 added `IAreaLightSampler::intersectEmitters`
with a default body, no implementer or double changes to compile, and 2.10.1 and 2.10.2 are the PATCH steps of GitHub #504 and #505, which change no member). The capability vocabulary of `src/ri/transport/capability.h` stays at 1.0.0 and gains the three names of section 5.

| Integrator interface | Change |
|---|---|
| 1 | None: no integrator existed; the Surface shader integrated itself. |
| 2.0.0 | Spec 030: the table, the settings, host and frame structs, the capability vocabulary and the reserved names. |
| 2.1.0 | Spec 042. Additive: the `render` slot after `finish` (read when `structSize` covers it), `OrRenderWork`, `OrTransportFilm`, the members of `OrTransportHost` (the transport services) and of `OrIntegratorFrame` (the frame view and the film layout); the capability names `light-sampling`, `ray-occlusion` and `surface-closures` defined at 1.0.0. `classic` takes the 2.1.0 size with `render = NULL`. |
| 2.2.0 | Spec 064. Additive: `OrFilmLayout`, `OrFilmFilter` and `OrFilmDeepOutput` after `writeSamples` in `OrTransportFilm` (read when `structSize` covers them); a 2.1.0 integrator and a 2.1.0 film are unchanged. |

| Other interface | Version | Spec 042 row |
|---|---|---|
| light ABI | 1.1.0 | the optional slot `evalDirect` after `evalEmission`, read when `structSize` covers it: a light's entry along given directions from a reference batch (`NO_SAMPLE` when a direction misses the light), with the density in the measure `sampleDirect` gives. `rect`, `sphere`, `mesh`, `environment` and `boundarea` implement it; `point`, `spot`, `distant`, `classic` leave it null (delta) |
| renderer services | 2.10.0 | `IAreaLightSampler::intersectEmitters`, the nearest point of a bound light's emitter tables along a ray. A MINOR step, additive with a default body (`kRendererServicesVersion`) |
| closure ABI, Bxdf interface | 1.0.0, 1.1.0 | unchanged. `ClosureBatch` gains `Os`, `Ci` and `Oi` and `IClosureConsumer` the virtual `wantsOutput()`; `closureTreeHasTransparent` is a new accessor (section 10) |

Documents that quote a version move with the headers: `DEVNOTES_DETAILS/LIGHT_SERVICE.md`, `DEVNOTES_DETAILS/SHADING_LIBRARY.md`, `DEVNOTES_DETAILS/PLUGIN_ABI.md`, `DEVNOTES_DETAILS/CLOSURES.md`, NEWS and the ChangeLog;
`Shade_DocPaths`, `LightService_DocPaths`, `PluginAbi_DocPaths` and `Closure_DocPaths` read them.

## 3. The two conventions

**Intensity (FR-012).** The integrator multiplies every light contribution by pi, for every light kind, so a light of a given `intensity` lights `Bxdf "diffuse" "Kd" [k]` exactly as it lights
`Surface "matte" "Kd" [k]` under `classic` (RSL's `diffuse()` has no 1/pi). Emission is added unscaled, as a radiance: `Bxdf "emissive" "emittance" [e]` shows `e` times `Os` and no light changes it.
The estimate of one lobe of a mirror is exactly `pi F I` (`Direct_Mis_DeltaLobe_*`: 2.18e-7 relative on every pixel).

**Shadow casters (FR-011).** Visibility is the service's query at `APPROXIMATE` quality, so a light that traces its own shadow is used as computed and every other light is tested by a shadow probe.
An occluder casts a shadow only if it carries `Attribute "visibility" "int transmission" [1]`, the rule of spec 057 FR-023 (a decision of 2026-12-15); an object without the flag casts none,
and the light's own emitter set is never its own occluder. A bound area light's contribution already holds its geometry term (`GEOMETRY_IN_CONTRIBUTION`: `arealight.sl` includes the emitter cosine and
1/r^2) and the integrator applies none of its own for that kind (section 8).

## 4. The cell rules (FR-020) and the fallback token (FR-017)

`planSurfaceStep` (`src/libshader/closures/closureStep.cpp`) decides what a surface step does from the frame's integrator (`ClosureFrame::transport`), the governing material and `closuremode`. The table below is
`specs/042-direct-integrator/contracts/estimator-and-cells.md` section 2, row for row; interim rules IR-017, IR-018 and IR-026 of spec 035 are its `classic` rows.

| Integrator | Governing | `closuremode` | Plan |
|---|---|---|---|
| `classic` | none | any | the no-shader path |
| `classic` | `Surface` | `color` | the colour path |
| `classic` | `Surface` | `both`, `closures` | 035's rows: IR-017 and IR-018 become this cell's rules, text unchanged |
| `classic` | `Bxdf` | ignored | the substitute surface, one warning per Bxdf name per frame (IR-026, permanent) |
| `direct` | none | any | the no-shader path |
| `direct` | `Surface` | any | `emission`/`hybrid`: the colour path, lighting gate open (byte-identical to `classic`); `error`: one `CODE_INCAPABLE` error per shader name per frame naming the shader and the setting, `RiLastError` set, the default surface (RISpec 3.2 4.2.4; 035 FR-026's choice, never a user `Surface`) |
| `direct` | `Bxdf` | ignored | trees built and delivered (capture or frame consumer); lit by the integrator |

`closuremode` on a `Surface` object under `direct` is not read (IR-017 never fires under `direct`).

`Option "shade" "string surfacefallback"` and `Attribute "shade" "string surfacefallback"` (the attribute wins) choose what a `Surface` object does under `direct`:

| Value | Behaviour |
|---|---|
| `emission` (default) | the shader runs with the lighting gate open, its `Ci` is the radiance and its `Oi` the opacity: byte-identical to `classic` |
| `hybrid` | the same as `emission` (D6) |
| `error` | one `CODE_INCAPABLE` error per shader name per frame naming the shader and the setting, `RiLastError` set (`orender` exits -1), the object renders with the world's default surface (RISpec 3.2 section 4.2.4; never a user `Surface`) |

A value that is none of these is `CODE_RANGE` and the previous value is kept. The token is added through the four layers (gotcha 22's three vocabulary lists, `RiAttributeV` and `RiOptionV`, `COptions` and `CAttributes`,
`initDeclarations()`; the declared set grew by one, `declared_set.txt`), written by `ribOut` and accepted by the Python and Lua helpers.

## 5. Parameters and capabilities

| Parameter | Type | Default | Rule |
|---|---|---|---|
| `lightsamples` | int | 1 | samples per non-delta light per visibility sample; below 1: not accepted (the existing error of spec 030, `orender` exits -1) |

Any other parameter is the existing "not defined" error at frame begin. A delta light takes one sample; a non-delta light takes `lightsamples` samples, each with its BSDF companion (section 8).

`direct` requires three capabilities, at 1.0.0: `light-sampling` (the hider's contexts answer light-service queries), `ray-occlusion` (`ITracer::occluded` answers for the frame's transmission-visible objects) and
`surface-closures` (the hider builds closure trees and hands visibility samples to `render`). Reyes, zbuffer and raytrace provide them; `photon` does not. A capability is met when the same name is provided at a
version at or above the required one; the pair check refuses a frame whose pair is not met (gotcha 38).

## 6. Deferred lighting, D20 in short

Geometry is evaluated per hit, the material (the closure tree, the shading normal, patterns) per cell at `ShadingRate`, and the lighting per visibility sample, on every camera hider alike (D20; FR-030 to FR-033).

- **Reyes and zbuffer.** The grid is shaded as today but under a capture consumer (`src/ri/hiders/treeCapture.h`): a `Bxdf` batch's trees, `P`, `Ng`, `I`, the opacity and the holdout go to the grid's tree field
  (`src/ri/hiders/treeField.h`, `CTreeField`: one key per time stratum, 1, 2 or 17 of them) and the batch gets `Ci = 0`, `Oi = Os * presence`, so every rasterizer and culling decision sees the final opacity.
  The rasterizer keeps a deferred fragment reference per sample (`CDeferredRef`: the grid, the vertex of the quad, the interpolation weights and the sample's shutter time; the grid is pinned until the bucket's resolve),
  and at the end of the bucket the hider reconstructs each surviving sample's tree by the corner rule below and calls the integrator's `render` with a work batch (`OrRenderWork`) of one object's samples.
  A fully held-out grid takes the hider's matte path (nothing to light).
- **Raytrace.** A camera hit is shaded on the REYES grid of its surface (a cell, spec 054) into the same tree field; the hit's tree is rebuilt by the corner rule at the hit's parameters and lit, in ray order.
  `Option "shadingrate" "string camerahits" ["hits"]` shades the material per hit instead (`directFrameConsumer.cpp`), the same estimator. Secondary hits are shaded per hit and lit by the frame consumer.
- **The corner rule (FR-031).** The corner trees of a cell are first tested for the same shape (equal node structure and component ids in the stable node order of spec 035); trees of the same shape blend their parameter
  blocks by each component's blend descriptor (`src/libshader/closures/closureBlend.h`: `LERP`, `NORMAL`, `PICK`), others take the corner whose cumulative-weight slot holds one keyed draw (`kDirectCornerSite`).
  It is a pure function: the same inputs give the same bits on any thread.
- **The sample-point scope.** The integrator lights samples that are not points of any grid, so Shading offers `CShadingContext::SamplePointScope`: a 0-D state with the samples' globals, restored on every exit,
  inside which the light service evaluates classic and bound lights and the atmosphere runs (`runAtmosphere`).
- **Cost gate (M1).** Before the reyes and zbuffer capture was built, a prototype measured it against raytrace on a 400 x 300 scene (`validation.md`, T091 to T094): time of reyes direct against raytrace direct
  0.11 as a floor (the prototype lit nothing), 0.62 extrapolated and 1.11 on the most pessimistic reading; peak resident set of reyes direct against classic reyes 1.48; both under the limit of 2, so the design was kept.
  The final figures are in section 14.

## 7. The estimator and its notices

`direct::estimate` (`src/ri/transport/directIntegrator.cpp`) is called once per path of the work batch, from the inputs of the work record and the transport services only, and reads nothing of a hider.

| Rule | Value |
|---|---|
| intensity convention (FR-012) | every light term times `pi`; emission (`closureTreeEmission`) added unscaled |
| lights (FR-013) | every eligible light (selection probability 1); delta: 1 sample; non-delta: `lightsamples` samples, each with its BSDF companion (section 8) |
| classic light entries | every entry that keeps the point is summed (each executed `illuminate`/`solar`), as `illuminance` sums them |
| visibility (FR-011) | `visibility(..., APPROXIMATE)`; shadow casters: `Attribute "visibility" "int transmission" [1]` only |
| `__nondiffuse`, `__nonspecular` (FR-014) | scale `diffuse`, `oren_nayar` by `1 - nonDiffuse`; `microfacet`, `reflection` by `1 - nonSpecular` (a delta lobe is a specular one); others unscaled |
| output (FR-015) | `radiance = Oi * (1 - holdout) * Lo` with `Oi = Os * presence` (premultiplied); `opacity = Oi` |
| no light reaches | emission only; no diagnostic |
| grazing, below the horizon | 0, never NaN or negative |

Notices are **warnings** through the path IR-026 uses (`warning(CODE_INCAPABLE, ...)`): they never set `RiLastError`, so a `direct` scene with an ambient light still exits 0. Each is raised once per frame per key
(`ClosureFrame::firstInFrame`). Only the `error` fallback and a refused pair are errors. The texts as the code writes them:

| Key | Text (start) | Once per |
|---|---|---|
| ambient light | `Integrator "direct" skips ambient lights` | frame |
| `CONE` light | `Integrator "direct": light "<kind>" is a solar cone and is not sampled` | light |
| `rsl2` slot | `Integrator "direct": light kind "<kind>" is not wired and is skipped` | light |
| light kind without `evalDirect` | `Integrator "direct": light kind "<kind>" is sampled without MIS` | kind |
| delta lobe | `Integrator "direct": a Bxdf has a delta lobe; it shows emitters only` | frame (the work record carries no Bxdf name) |
| partial holdout | `Integrator "direct": a partial holdout scales the radiance only` | frame |
| `Bxdf` object with `Interior`/`Exterior` (FR-021) | `Integrator "direct": volume shaders do not apply to a Bxdf object's own transport` | frame, per path (the capture and the frame consumer) |
| display channel named after a shader output | `Integrator "direct": channel "<name>" has no shader on a Bxdf object and is 0` | channel |
| `Surface` under `error` | `Surface "<name>" cannot be lit by the direct integrator (it builds no closure tree) and surfacefallback is "error": ...` (an error) | shader name |
| a camera grid reaching the frame consumer unarmed | `Integrator "direct": a camera grid of a Bxdf object reached the frame consumer unarmed ...` (a `CODE_BUG` error; rendered black with its opacity) | each |

## 8. The MIS contract (FR-034, FR-035)

A non-delta light is sampled twice per light sample: once by the light and once by the BSDF, and the two estimates are combined by the power heuristic over densities in one measure, the solid angle.
The BSDF-sampled direction is traced only to find the emitter it reaches (`evalLight`, and for a bound light `intersectEmitters`) and its visibility; it shades nothing and is not a bounce. A light whose kind has no
`evalDirect` takes the light strategy alone with weight 1 (one notice per kind). The measure table, as `specs/042-direct-integrator/contracts/mis-pdf.md` section 1 states it:

| Strategy | Light class | Density used | Measure | Conversion |
|---|---|---|---|---|
| light | `DELTA_POSITION`, `DELTA_DIRECTION` | none | `DELTA` | weight 1, divide by `pdfSelect` only |
| light | `AREA`, C++ kinds (`rect`, `sphere`, `mesh`) | the answer's `pdf` | `SOLID_ANGLE` | none |
| light | `AREA`, `boundarea` | `p_A = 1 / totalArea` | `AREA` | `p_l = p_A r^2 / abs(cos_l)`, `cos_l` = the emitter normal (the sample's `OrLightPoint`) against `-wi`; 0 when `cos_l` is 0 |
| light | `INFINITE` (`environment`) | the answer's `pdf` | `SOLID_ANGLE` | none |
| BSDF | a lobe that is not delta | `OrBsdfTable::sample`'s `pdfForward` | `SOLID_ANGLE` | none |
| BSDF | a delta lobe | none | `DELTA` | weight 1, never evaluated by light sampling |

The radiance-equivalent of a `boundarea` contribution `C` (which carries `cos_l / r^2`) is `L = C r^2 / abs(cos_l)`; the light strategy's `L / p_l` then equals spec 041's `C / p_A` exactly, so with MIS off
`direct` is the 041 consumer formula. The pure functions are in `src/libshader/lights/misContract.h`, namespace `openrender::shading::mis`: `solidAngleFromArea` (`pA`, `r2`, `cosLight`), `powerHeuristic` (`pa`, `pb`), the record `Weights`
and `weights` (`pLight`, `deltaLight`, `pBsdf`, `deltaLobe`). For finite positive densities the two weights of a pair sum to 1 within one ulp; a delta light is `{1, 0}`, a delta lobe `{0, 1}`; no input gives NaN or infinity.

The emitter query is `CEmitterSet::intersect` (`src/ri/geometry/emitterRegistry.h`), the nearest hit on the same tables `sample()` draws from, reached from Shading by `IAreaLightSampler::intersectEmitters`
(services 2.10.0). A delta lobe is no longer skipped: its `F` over the cosine and its lobe-pick density are kept, its weight is 1, the emitter along it is asked with `evalLight` and the bound-light shadow rule applies.
Measured agreement (SC-008): MIS against light-only on a glossy plane under a small bound light agree within 4 standard deviations over 30 seeds, the variance ratio 0.044 (reyes and raytrace, to every printed digit) and 0.043 (zbuffer).

## 9. The sample sites

Every random number is a keyed draw of spec 039, keyed by the visibility sample's identity, the light and the sample index: no counter, no thread index, so a render is identical at `-t:1` and `-t:4` and under `-P:2`.
Spec 041's sites `0xFF30` to `0xFF3F` serve the light; the integrator's are in `src/common/sampling.h`; `0xFF54` to `0xFF5F` stay reserved for this spec and `0xFF40` to `0xFF4F` for spec 062.

| Site | Value | Draws |
|---|---|---|
| `kDirectBsdfSite` | 0xFF50 | the BSDF strategy's direction and lobe (light ordinal, sample index) |
| `kDirectCornerSite` | 0xFF51 | the corner rule's pick (section 6) |
| `kDirectMisProbeSite` | 0xFF52 | reserved: named for the probe ray of the BSDF strategy and pinned by `Direct_SamplingSites`, never used; the probe's visibility goes through the visibility service and 041's `kLightVisibilitySite` key, so nothing draws or derives a key at it |
| `kDirectLayerSite` | 0xFF53 | the `childKey` site of the key of the k-th transparent layer of a visibility sample (`childKey(key, 0, kDirectLayerSite, layer, 0)`, `stochastic.cpp`, layer >= 1); a key is derived at it and no draw is made, so the site has no draw of its own |

## 10. Emission, presence, holdout and the `emissive` Bxdf (FR-015, FR-052)

A tree's emission, presence and holdout are read through the accessors of spec 035 only; the integrator never walks a tree by hand. **Presence** is the `transparent` component's weight when the tree has one and 1 when it has none
(`closureTreeHasTransparent`, a new accessor, `Closure_TreeHasTransparent`); the opacity written is `Oi = Os * presence`. **Holdout**: a full holdout (every vertex of the grid or the leaf at 1) takes the hider's matte path,
which writes no radiance and the opacity of a `Matte 1` object (`Direct_Holdout_Full_*` compare with it bit for bit); a partial holdout scales the radiance by `1 - holdout` and raises its notice once. Under `Option "shadingrate" "string camerahits" ["hits"]` (and for a camera hit a cell does not serve, under `cells`) the raytrace hider shades each hit by itself; `CHider::shadeCameraHits` puts a probe (`hitMatteProbe.h`) in front of the frame's consumer for the call and marks a full-holdout hit on its ray, the flag the cell path sets, so the hit is composited as a Matte hit on that path too (`Direct_Holdout_Full_raytrace_hits`).
`Bxdf "emissive"` has `color emittance` (default 1 1 1, range [0, inf), connectable) and one `uniform_edf(emittance)` component, no lobe: no light changes it, a pixel equals `emittance * Os`. Under `classic` it follows
IR-026 (the substitute surface, one warning per Bxdf name).

## 11. Volumes, atmosphere and area lights (FR-021, FR-022)

- `Atmosphere` runs on the integrated colour and opacity of each camera hit. On the deferred paths the hider runs it on the lit result inside the sample-point scope (after `render`, before the fragments are written);
  on the frame consumer's path `shade()` runs it after the outputs are copied into `Ci` and `Oi`. A fog that changes `Oi` does not revisit the culling and depth decisions the rasterizer took (they are final before the
  deferral), so it never culls or reveals fragments behind it. Every classic frame and every `Surface` object keeps today's order, byte for byte (`Direct_Atmosphere_ClassicOrder`).
- `Interior` and `Exterior` apply to the rays a `Surface` shader spawns (spec 056); a `Bxdf` object's own transport ignores them, with the notice of section 7.
- `AreaLightSource` lights `Bxdf` objects on every camera hider; the emitter geometry is shaded by its own `Surface` or `Bxdf`.

## 12. The matrix and the extension rows (FR-040)

`tests/direct/` runs one table, from `specs/042-direct-integrator/tools/gen_scenes.py`, over every hider (`reyes`, `zbuffer`, `raytrace`, `photon`), integrator (`classic`, `direct`) and material (`Surface`, `Bxdf`): the 16 base
cells, each an image with a stated property or a stated diagnostic, and the extension rows (the fallback values, volumes, area lights, the atmosphere, the `emissive` Bxdf, presence and holdout). The label is `direct`
(`ctest -L '^direct$'`); `direct_mis` and `direct-cost` are sub-labels. The scenes of the sweep (36 entries, `DeterminismSweep_direct-<scene>-<hider>-<format>`) are in `tests/direct/sweep/` and
`tests/direct/determinism-scenes.cmake`.

## 13. Hand-off to specs 062 and 064 (064 done)

- Spec 062 (#324) consumes the measure table of section 8 and `misContract.h` and tests its environment light against them with doubles; its sites are `0xFF40` to `0xFF4F`.
- Spec 064 (`DEVNOTES_DETAILS/HIDER_HOST.md`) appended three pointers to `OrTransportFilm` after `writeSamples`, as the MINOR step 2.2.0 of the integrator interface: `layout` (an `OrFilmLayout`), `filter` (an `OrFilmFilter`) and
  `deepOutput` (an `OrFilmDeepOutput`), each read when `structSize` covers it. It changed spec 042's sentence here: the commit of a bucket is **not** a member of the film table, it is the Hiders' host's (`IHiderHost::commitBucket`,
  `src/ri/hiders/hiderHost.h`). The layout and the filter are filled in every film; `deepOutput` is NULL in the film passed to an integrator's render (only the hiders' film of a frame with a deep shadow file holds it), and
  filling it is a later MINOR step (spec 050). `OrRenderWork` and the frame view are as 2.1.0 defines them, and the `OrIntegratorFrame` layout members are filled from the same film description. The film given to `render`
  today is still a staging buffer (colour and opacity per sample); the hider runs the atmosphere on it and writes the fragments or the hit.
- Neither needs a change of the cell rules: a new integrator is a new row of the `ClosureFrame::transport` column.

## 14. Cost (SC-010)

The cost is a recorded figure, not a pass or fail (`Direct_Cost_{reyes,zbuffer,raytrace}_{classic,direct}`, label `direct-cost`, opt-in with `-DOPENRENDER_042_COST_TESTS=ON`; `tests/direct/cost/run_cost.cmake`: `orender -t:4`, three runs, the
median wall time and the largest peak resident set size). Measured on macOS (Apple M2, fanless), 2026-12-17, one run at a time (`-j1`), on a **loaded machine** (load average 12 to 13 during the runs: other sessions were working), so the times are
inflated and noisy; the resident size is the largest of three runs. The reyes and raytrace pair share the gate scene (400 x 300, 4 x 4 samples, ShadingRate 1, three lights including a bound quad light, a plastic and a diffuse sphere, a half-transparent
layer); the zbuffer pair has its own scene.

| Hider | classic: time / peak RSS | direct: time / peak RSS | time ratio | RSS ratio |
|---|---|---|---|---|
| reyes | 0.46 s / 55.7 MB | 1.29 s / 315.1 MB | 2.8 | 5.7 |
| zbuffer | 0.28 s / 32.0 MB | 0.91 s / 233.1 MB | 3.3 | 7.3 |
| raytrace | 0.76 s / 34.2 MB | 1.56 s / 199.2 MB | 2.1 | 5.8 |

Reyes direct takes 0.83 of the time of raytrace direct on the same scene (1.29 s against 1.56 s); its peak resident size is 1.58 times raytrace direct's. The cost gate of M1 (reyes direct no more than twice raytrace direct's time and no more than twice classic reyes's peak RSS) was decided on a
prototype that lit nothing (82 MB, 1.48 times) and passed; the figure as first measured was 5.7 times classic reyes's (raytrace direct 5.8 times its own classic run, with no bucket resolve). The reyes direct runs ranged from 233 to 315 MB. The first table is the figure as first measured (Phase 9).

**Where the memory went, and the fix (converge, 2026-12-17).** Every `memoryInit` and `memoryNewPage` allocates a page of at least the zone size (1,000,000 bytes). The direct path made one such page for each tree-field key (about 2,900 a frame on the gate scene, 9.6 KB used each) and one for each `resolveVisibilitySamples` chunk (about 10,800 a frame, 11 KB used each), plus the cell-hit chunks; the allocator kept the megabytes it had touched, so the peak was the number of pages, not the data (the tree fields themselves hold about 11 MB). The tree field now sizes each key's first page from its first tree (`memoryNewPageExact`, `closureTreeCopyBytes`, a tree that does not fit chains an exact page), and the resolve and cell scratch is one page chain per hider, rewound at each chunk (`CHider::rewoundDirectScratch`). Allocations and data are the same, so no image changes (the oracle). Peak resident size after the fix, same scenes, `-t:4`, macOS:

| Hider | classic | direct | RSS ratio |
|---|---|---|---|
| reyes | 53 MB | 106 MB | 2.0 |
| zbuffer | 30 MB | 67 MB | 2.2 |
| raytrace | 32 MB | 97 MB | 3.0 |

What remains is the design: the cells' tree fields live for the whole frame (about 56 bytes of tree and 60 bytes of other data for each vertex and key) and scale with the frame size; reyes keeps one bucket's. On Linux (Ubuntu 24.04, GCC 13) the figures are:

| Hider | classic | direct | RSS ratio |
|---|---|---|---|
| reyes | 61.5 MB | 113.4 MB | 1.8 |
| zbuffer | 38.0 MB | 68.9 MB | 1.8 |
| raytrace | 38.8 MB | 99.6 MB | 2.6 |

The run is in `validation.md`.

## 15. Limits

- A direct render has no bounce: no indirect light, no caustic, no ambient (skipped with a notice), no solar cone (not sampled, with a notice).
- A fog does not revisit culling (section 11).
- The zbuffer hider shades at time 0 in every frame (spec 054, RQ5); its matte branch keeps the depth and writes colour (0, 0, 0) since GitHub #364 (and alpha 0 since GitHub #367: its coverage is 0 where a matte sample owns the pixel).
- A partial holdout scales the radiance only (M7); the matte path is for a full holdout.
- The delta-lobe notice is once per frame, not per Bxdf name (GitHub #375: the work record carries no name).
- A `Surface` object with `error` fallback renders with the default surface and sets `RiLastError`.
- The secondary-hit rows of `Direct_Hits_SecondaryHit_raytrace` compare with the closed form of the plane, as the primary rows do (they compared with a classic render until GitHub #362 was fixed: a classic `trace()` ray had landed off its origin by a per-pixel constant). The `environment()` row takes 64 x 64 pixel samples: its jittered ray is noise that falls with the samples.
- `kDirectMisProbeSite` is reserved and has no user; `kDirectLayerSite` is a `childKey` site only (section 9).

## 16. Existing tests that moved

No test was widened, disabled or re-captured. These existing files were edited, each by the named value only and with a dated comment, on the approval the table names (M8 and the tasks and analyze decisions of 2026-12-15 and
2026-12-16); the red evidence of each is in `validation.md`.

| File | What moved | Because |
|---|---|---|
| `tests/unit/scene_interface/reference/declared_set.txt` | the declared set grew by `surfacefallback` | the token of section 4 (M8 move 1; re-captured once, recorded) |
| `tests/lights/check_doc_paths_mutation.cmake` | the `version` and `history_row` mutations target 1.2.0; the `no_version` text | the light ABI is 1.1.0 and the guide says so (T058, T058a) |
| `tests/lights/light_layout_c17.c` | the version and `sizeof(OrLightKindTable)` | `evalDirect` (T054a) |
| `tests/lights/test_light_abi_layout.cpp` | the version, the minor, the pinned size | the same (T054b) |
| `tests/lights/test_light_no_services_step.cpp` | `kRendererServicesVersion` 2.9.0 to 2.10.0 | `intersectEmitters` (T056a) |
| `tests/lights/test_light_registry.cpp` | `newerMinor` 1.1.0 to 1.2.0 | 1.1.0 is no longer newer (T054d) |
| `tests/lights/light_registry_testkind.cpp` | a trailing `nullptr` | the new `evalDirect` member (T054c) |
| `tests/lights/test_service_selection.cpp` | a trailing `nullptr` | the same (T054c) |
| `tests/lights/test_service_purity.cpp` | a trailing `nullptr` | the same (maintainer decision 2026-12-15) |
| `tests/lights/test_service_thread_identity.cpp` | a trailing `nullptr` | the same |
| `tests/unit/registry/integrator_doubles.cpp` | a trailing `nullptr` | the new `render` member (T043a) |
| `tests/unit/registry/test_registry_integrator_table.cpp` | the registry has two entries | `direct` is registered next to `classic` |
| `tests/link/static_consumer_registries.cpp` | the static consumer's registry lists `classic direct` | the same (T042) |
| `tests/link/run_static_consumer_registries.cmake` | the driver's copy of the same line | the same (T042) |
| `tests/closures/CMakeLists.txt` | registers `Closure_TreeHasTransparent` | the new accessor (additive) |
| `tests/CMakeLists.txt` | `add_subdirectory(direct)` | the new suite (additive) |

## 17. Where things are

| What | Where |
|---|---|
| the integrator, its table and the estimator | `src/ri/transport/directIntegrator.cpp`, `src/ri/transport/directIntegrator.h` |
| the dispatch of `render` | `src/ri/transport/renderDispatch.cpp` |
| the services behind `OrTransportServices` | `src/ri/render/transportServicesImpl.cpp` |
| the frame consumer (the per-hit path) | `src/ri/render/directFrameConsumer.cpp` |
| the tree field and the capture | `src/ri/hiders/treeField.h`, `src/ri/hiders/treeCapture.h` |
| the cell path | `src/ri/hiders/cellShading.cpp` |
| the corner rule's blend | `src/libshader/closures/closureBlend.h` |
| the tests, the scenes and the sweep | `tests/direct/`, `tests/direct/determinism-scenes.cmake` |
| the contracts, the research and the validation record | `specs/042-direct-integrator/contracts/`, `specs/042-direct-integrator/research.md`, `specs/042-direct-integrator/validation.md` |
