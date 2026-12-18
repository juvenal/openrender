# CLAUDE.md addition for spec 042 (tasks.md T145; applied by T146 to the worktree copy only)

Exact text, one block per place. Each block says where it goes. The gotcha number is the next free one at the time of writing (the last is 55). The "Spec-kit agent rules"
section is not touched. Counts are measured on the macOS tree of this branch (`ctest -N`, JIT on).

## A. Testing: after the `-L light_service` line

```text
ctest --test-dir build -L '^direct$' -j4                # spec 042: the direct integrator (the matrix, D20, MIS, parity, emission, presence, holdout, the doc checks; 281 tests)
ctest --test-dir build -L '^direct_matrix$' -j4         # spec 042: the 16 base cells and the extension rows (fallback token, volumes, area lights, atmosphere, emissive, presence, holdout)
ctest --test-dir build -L '^direct_d20$' -j4            # spec 042: deferred lighting on reyes and zbuffer (the pin, the tree field, the corner rule, the sample-point scope, the bucket resolve)
ctest --test-dir build -L '^direct_mis$' -j4            # spec 042: the power heuristic, evalDirect, intersectEmitters, MIS agreement and the delta-lobe rows
ctest --test-dir build -L '^direct_parity$' -j4         # spec 042: the three camera hiders agree under Integrator "direct"
ctest --test-dir build -L '^direct-cost$' -j1           # opt-in (configure with -DOPENRENDER_042_COST_TESTS=ON): the cost figures of SC-010, never pass or fail on a number
```

And after the paragraph that starts "**`-L` is a regular expression.**":

```text
`-L direct` also selects `direct_matrix`, `direct_d20`, `direct_mis`, `direct_parity` and the opt-in `direct-cost`: use `-L '^direct$'`. Spec 042 adds 36 entries to the determinism sweep
(`DeterminismSweep_direct-<scene>-<hider>-<format>`, from `tests/direct/determinism-scenes.cmake`, which takes `add_determinism_sweep` and its variables from `tests/visual`): the sweep is 1064
entries, the default determinism set (`-L '^determinism$'`) 179, the everyday run (`-LE 'determinism-sweep|gi_determinism_long'`) 4030 tests.
```

In the sweep line of the Testing block, "1028 entries, 915 + the 80 of spec 060 and the 33 of spec 034" becomes "1064 entries, 915 + the 80 of spec 060, the 33 of spec 034 and the 36 of spec 042".

## B. Gotcha 56, after gotcha 55

```text
56. **`Integrator "direct"` lights a Bxdf at every visibility sample: material per cell, lighting per sample, one estimator for three hiders (spec 042).**
   - *Selection and shape.* `OrIntegratorTable` 2.1.0 (`transport/integratorAbi.h`) gained the optional `render` slot after `finish` (read when `structSize` covers it) and `CHider::integratorRenders()`
     asks the table's shape, never its name (`classic` has no slot and executes nothing; a 2.0.0 table registers and is never rendered). The capabilities are `light-sampling`, `ray-occlusion` and
     `surface-closures` at 1.0.0 (`photon` provides none, so `photon` with `direct` is refused by the pair check). `direct::estimate` (`transport/directIntegrator.cpp`) reads only an `OrRenderWork` and the
     `OrTransportServices` table of the host; it names no hider, light or tracer type. Notices are **warnings** through IR-026's path (an ambient light, a solar cone, a light kind with no `evalDirect`,
     an `rsl2` light, a delta lobe, a partial holdout, a volume shader on a Bxdf object, a display channel with no shader): a `direct` scene with an ambient light still exits 0; only the `error` fallback
     and a camera grid reaching the frame consumer unarmed (`CODE_BUG`) are errors. The texts are in `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md`; the contract's wording differs for delta and `rsl2`.
   - *D20 on reyes and zbuffer: three pieces.* **Deferral:** a Bxdf grid is shaded under a capture consumer (`hiders/treeCapture.h`), which stores the batch's trees and gives the batch `Ci = 0`,
     `Oi = Os * presence` (every culling decision sees the final opacity); a sample keeps a `CDeferredRef`, and `CHider::resolveVisibilitySamples` lights the bucket's surviving samples in `rasterEnd`.
     **The pin:** the grid is pinned (reference counted) until the bucket's resolve, so a sample's reference never dangles. **The tree field:** `CTreeField` (`hiders/treeField.h`) keeps one key per time
     stratum (1, 2 or 17), and the **corner rule** rebuilds a sample's tree: corner trees of the same shape blend by the per-component descriptors of `closures/closureBlend.h` (`Lerp`, `Normal`, `Pick`),
     others take the corner chosen by one keyed draw (`kDirectCornerSite`); a pure function. A full holdout takes the hider's matte path. The raytrace hider lights each hit in ray order from the same
     field (a cell, spec 054); `camerahits` `hits` and a cell-fallback hit go through `CHider::shadeCameraHits`, which marks a full-holdout hit on its ray (`CRay::matteCell`) for `CPrimaryBundle::postShade`
     (`hitMatteProbe.h`; `Direct_Holdout_Full_raytrace_hits`).
   - *The consumer amendment and the frame slot.* `ClosureBatch` carries `Os`, and `Ci` and `Oi` for a consumer whose `wantsOutput()` is true (the step copies them back after `consume`); `defersAtmosphere()`
     says the hider will run the atmosphere on the lit result (the order under `direct`: the consumer, then the atmosphere; under `classic` the old order); a consumer may be installed per frame
     (`setFrameClosureConsumer`, read after a context's own and before the process default). `ClosureFrame` holds the frame's transport and `surfacefallback`; `planSurfaceStep`'s rows are
     `contracts/estimator-and-cells.md` section 2 (`classic` rows are IR-017, IR-018 and IR-026 and stay; `direct` + `Surface` is the fallback token's, `direct` + `Bxdf` is lit). `Option`/`Attribute "shade"
     "string surfacefallback"` (`emission` default, `hybrid`, `error`; the attribute wins) goes through the four layers; `error` renders the default surface with one `CODE_INCAPABLE` report per shader.
     The integrator lights points that belong to no grid, so Shading offers `CShadingContext::SamplePointScope` (a 0-D state with the samples' globals, restored on every exit; the light service and
     the atmosphere run inside it).
   - *Conventions.* Every light term is multiplied by **pi** for every light kind (RSL's `diffuse()` has no 1/pi, so `Bxdf "diffuse" "Kd" [k]` equals `Surface "matte" "Kd" [k]`); emission (`closureTreeEmission`) is added
     unscaled; `Oi = Os * presence` where presence is the `transparent` weight when the tree has one and 1 when it has none (`closureTreeHasTransparent`); `radiance = Oi * (1 - holdout) * Lo`. An occluder
     casts a shadow only with `Attribute "visibility" "int transmission" [1]` (spec 057 FR-023); visibility is `APPROXIMATE`. A bound area light's contribution holds its geometry term (gotcha 46, 54): the
     integrator applies none of its own for that kind.
   - *MIS.* `libshader/lights/misContract.h` (`solidAngleFromArea`, `powerHeuristic`, `weights`) is the one definition: both strategies in the solid-angle measure, the light strategy's companion BSDF sample probes
     the emitter through `IAreaLightSampler::intersectEmitters` (services 2.10.0, a MINOR additive step with a default body) and a light kind's `evalDirect` (light ABI 1.1.0; `point`, `spot`, `distant`, `classic` leave it
     null) gives the light's value along a given direction; a kind with none is sampled without MIS, with a notice. A delta light takes one sample; a non-delta light `lightsamples` samples. A delta lobe shows
     emitters only (one notice per frame, no Bxdf name). Sites `0xFF50` `kDirectBsdfSite`, `0xFF51` `kDirectCornerSite`, `0xFF52` `kDirectMisProbeSite` and `0xFF53` `kDirectLayerSite` (the last two have no
     source user yet) in `common/sampling.h`; every key is a function of identity, so a render is identical at any thread count and under `-P:2` (`Direct_ThreadIdentity_*`, `Direct_NetIdentity_*` and the 36 sweep entries).
   - *The `emissive` Bxdf* (the fifth built-in: `color emittance`, default 1 1 1, connectable, one `uniform_edf` component, no lobe) is the vehicle for emission: a pixel equals `emittance * Os` and no light changes it;
     under `classic` it follows IR-026.
   - *Hand-off.* `OrTransportServices` and `OrTransportFilm` are the tables spec 064 appends to (a commit, a layout query and the filter, a later MINOR step); spec 062 (the environment light) takes the measure table and
     `misContract.h`. The film given to `render` today is a staging buffer; the hider writes the fragments or the hit.
   - *Known and recorded.* The cost: direct peak RSS is 2.0 (reyes), 2.4 (zbuffer) and 3.0 (raytrace) times its classic run on the gate scenes (5.7, 7.3 and 5.8 before the converge fix: every tree-field key and resolve chunk took a 1 MB zone page, now `memoryNewPageExact` and a per-hider scratch; `validation.md` Phase 10; the rest is the cells' frame-wide tree fields). The secondary-hit rows
     compare with the plane's closed form again (GitHub #362 was fixed on master; the `environment()` row takes 64 x 64 samples). The zbuffer matte branch keeps its depth and writes colour (0, 0, 0) since GitHub #364 (alpha stays 1: #367). No bounce,
     no ambient, no solar cone (notices). `Direct_DocPaths` reads `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md` against the headers and the contracts (24 mutants); the `_moved` list of the existing tests it names is hard-coded.
```

## C. Gotcha 28, at the end of its history sentence ("Spec 060 changes no member of the interface and steps no version.")

```text
 It is 2.10.0 since spec 042 (a MINOR step, additive with a default body: `IAreaLightSampler::intersectEmitters`, the nearest point of a bound light's emitter tables along a ray, for the direct integrator's MIS; no implementer or double changes to compile).
```

## D. "Hider and integrator registries" paragraph (Architecture), after "See gotcha 38."

```text
Since spec 042 `Integrator "direct"` is a rendering integrator (integrator interface 2.1.0, light ABI 1.1.0; gotcha 56): the table's `render` slot lights the visibility samples a hider hands it.
```

## E. "Closure model" paragraph (Architecture), at its end, after "gotchas 49 and 52."

```text
 Since spec 042 the interim rules are the `classic` cell rules (`Integrator "direct"` lights a Bxdf and never fires IR-017, IR-018 or IR-026; gotcha 56): the consumer returns `Ci` and `Oi` (`wantsOutput()`), the `emissive` Bxdf is the fifth built-in and `closureTreeHasTransparent` is a new accessor.
```

## F. Repository layout, in the `src/` list after the `ri/` entry (the entry text is not quoted: a new line under it)

```text
│   │   └── transport/      the integrators and capabilities (spec 030); since spec 042 the direct integrator (directIntegrator.*: the estimator over an OrRenderWork), the transport services table (transportServices.h), the film (film.h), renderDispatch.*; the frame consumer is src/ri/render/directFrameConsumer.*
```

## G. Active Technologies, after the 041 entry

```text
- C++20 and C17 (`integratorAbi.h`, `lightAbi.h` stay strict C17), CMake >=3.19, `-Werror`; no new dependencies: `Integrator "direct"` (integrator interface 2.1.0: the `render` slot, `OrRenderWork`, `OrTransportFilm`, the transport services),
  deferred lighting on reyes and zbuffer (the capture consumer, the pin, `CTreeField`, the corner rule, the bucket resolve) and per-hit lighting on raytrace, MIS (`misContract.h`, light ABI 1.1.0 `evalDirect`, `IAreaLightSampler::intersectEmitters`
  in `kRendererServicesVersion` 2.10.0), the `emissive` Bxdf and the `surfacefallback` token; inert under `classic` (042-direct-integrator)
- Storage: N/A; memory only; the scenes of `tests/direct` are generated files (`specs/042-direct-integrator/tools/gen_scenes.py`) (042-direct-integrator)
```

## H. Recent Changes, first entry

```text
- 042-direct-integrator: `Integrator "direct"` (the milestone): direct lighting of `Bxdf` objects on reyes, zbuffer and raytrace, at every visibility sample (D20: geometry per hit, material per cell, lighting per sample; reyes and zbuffer defer
  the lighting to the end of the bucket through a pin, a tree field and a corner rule), with next-event estimation and MIS (power heuristic, `evalDirect`, the emitter query), `lightsamples`, the `emissive` Bxdf, presence and holdout (a full holdout
  is a matte hit on every hider, `camerahits` `hits` too), the `surfacefallback` token (`emission`, `hybrid`, `error`) and notices for what it does not light. Integrator interface 2.1.0, light ABI 1.1.0, `kRendererServicesVersion` 2.10.0, closure consumer
  amendments (`Os`, `Ci`, `Oi`, `wantsOutput`), `SamplePointScope`, `closureTreeBlend`, `closureTreeHasTransparent`. With `classic` every image, file, hash and shader byte equals the starting tree (the byte oracle, 1144 scenes, macOS and Linux). The determinism
  sweep is 1064 entries (36 new). No threshold widened, no reference re-captured; the existing tests that moved are listed in `DIRECT_INTEGRATOR.md` section 16. #362 (the sampler draws ignored `indexBase`) was fixed on master and merged in; the secondary-hit rows are closed forms again. Cost: peak RSS 2.0 (reyes), 2.4 (zbuffer) and 3.0 (raytrace) times classic's after the page-size fix (`validation.md`, Phase 10). See `specs/042-direct-integrator/` and `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md`.
```
