# Contract: the MIS pdf contract, the emitter query and light ABI 1.1.0 (FR-034, FR-035; US7)

**Domains**: Shading (`misContract.h`, the light kinds, the service), Geometry (`CEmitterSet::intersect`). Research R10. Spec 062 (#324)
consumes sections 1 and 2 and tests its environment light against them with doubles. The shapes below were decided by the maintainer on 2026-12-15: M2 A (the emitter query) and M3 A (the
light-ABI slot).

## 1. The densities a consumer combines (the measure table; `Direct_DocPaths` compares the guide with it)

| Strategy | Light class | Density used | Measure | Conversion |
|---|---|---|---|---|
| light | `DELTA_POSITION`, `DELTA_DIRECTION` | none | `DELTA` | weight 1, divide by `pdfSelect` only |
| light | `AREA`, C++ kinds (`rect`, `sphere`, `mesh`) | the answer's `pdf` | `SOLID_ANGLE` | none |
| light | `AREA`, `boundarea` | `p_A = 1 / totalArea` | `AREA` | `p_l = p_A r^2 / abs(cos_l)`, `cos_l` = the emitter normal (the sample's `OrLightPoint`) against `-wi`; 0 when `cos_l` is 0 |
| light | `INFINITE` (`environment`) | the answer's `pdf` | `SOLID_ANGLE` | none |
| BSDF | a lobe that is not delta | `OrBsdfTable::sample`'s `pdfForward` | `SOLID_ANGLE` | none |
| BSDF | a delta lobe | none | `DELTA` | weight 1, never evaluated by light sampling |

Radiance-equivalent of a `boundarea` contribution `C` (which carries `cos_l / r^2`, C-1): `L = C r^2 / abs(cos_l)`. Then the light strategy's
`L / p_l` equals 041's `C / p_A` exactly, so with MIS off `direct` is the 041 consumer formula.

## 2. The weight (`src/libshader/lights/misContract.h`, header-only, pure, C++20)

```cpp
namespace openrender::shading::mis {
    float solidAngleFromArea(float pA, float r2, float cosLight);   // pA * r2 / |cosLight|, 0 when cosLight == 0 or pA == 0
    float powerHeuristic(float pa, float pb);                       // pa^2 / (pa^2 + pb^2); 1 when pb == 0 and pa > 0; 0 when pa == 0
    struct Weights { float light, bsdf; };
    Weights weights(float pLight, bool deltaLight, float pBsdf, bool deltaLobe);
}
```

Rules: for finite positive `pa`, `pb`, `powerHeuristic(pa, pb) + powerHeuristic(pb, pa) = 1` within one ulp (`Mis_WeightsSumToOne`, over a
log-spaced grid of 10^-6 to 10^6); `weights(..., deltaLight = true, ...)` is `{1, 0}`; `deltaLobe = true` is `{0, 1}` for the BSDF strategy;
no NaN or infinity for any finite or zero input (`Mis_NoNan`).

## 3. The estimator's two strategies for a non-delta light (per light sample `j`, `0 <= j < lightsamples`)

```
light:  (wi, C, point, p) = sampleLight(...)            keys: 041's kLightDirectSite (light key, j)
        p_l = p, or solidAngleFromArea(p, r2, cos_l) for boundarea; L = C, or C r2 / |cos_l|
        p_b = OrBsdfTable::pdf(tree, wo, wi)
        V = visibility(..., APPROXIMATE)                keys: 041's kLightVisibilitySite
        Lo += pi / n * powerHeuristic(p_l, p_b) * f * L * V * |cos_i| / p_l
BSDF:   (wi', f', p_b') = OrBsdfTable::sample(tree, wo, u)   u: kDirectBsdfSite (light ordinal, j)
        (C', point', p') = evalLight(..., wi')           NO_SAMPLE: the direction misses the light; contributes 0
        p_l' as above; V' = occluded(receiver -> point', light excluded)   key: the visibility service's own (kLightVisibilitySite, 041); kDirectMisProbeSite (0xFF52) is reserved and unused
        Lo += pi / n * powerHeuristic(p_b', p_l') * f' * L' * V' * |cos_i'| / p_b'
```

A light whose kind has no `evalDirect` takes the light strategy alone with weight 1 (one notice per kind per frame). The BSDF-sampled ray is
traced only to find that light's emitter and its visibility; it shades nothing and is not a bounce (FR-035).

## 4. The emitter query (decided 2026-12-15, M2 A)

`CEmitterSet::intersect(const float origin[3], const float dir[3], float time, CAreaHit &out) const` (`emitterRegistry.h`, Geometry):
the nearest hit with the **same tables `sample()` draws from** (affine faces, bilinear quads, the analytic quadrics; a trimmed face accepts a
hit only where `trimAccepts` does), through a bounding hierarchy over the faces built once in `resolve()`. **Time (converge, 2026-12-17):** the hierarchy holds the shutter-open tables of a static leaf, which is what `sample()` reads for it at any time; a leaf with its own motion (`CSurface::moving()`) is placed at the ray's `time` (its corners come from `samplePoint` at that time), so `sample()` and `intersect()` agree at every shutter fraction (`LightKind_EvalDirect_Moving`). A quadric's hit is found on a tessellation of the true surface (`hitFaces`, K = 24) refined by Newton iteration (decision B, 2026-12-15). Pure; no ray flags. Reached from
Shading by a new `IAreaLightSampler` member:

```cpp
virtual int intersectEmitters(CShadingContext &, const CShaderGroupRefTarget *light, int n, const float *origin, const float *dir,
                              const float *time, OrLightPoint *points, float *t) { return 0; }   // default: no hit
```

implemented by the hiders' sampler over the frame's registry. **`kRendererServicesVersion` 2.9.0 -> 2.10.0**, history row: "Spec 042. A MINOR
step, additive with a default body: `IAreaLightSampler::intersectEmitters`, the nearest point of a bound light's emitter tables along a ray.
No implementer or double changes to compile." Documents that quote 2.9.0 move with it (`rendererServices.h`'s table, gotcha 28,
`SHADING_LIBRARY.md`, NEWS; `Shade_DocPaths` reads the header). One existing test pins 2.9.0 and moves with it, pre-approved by the maintainer on
2026-12-15 and recorded in `validation.md`: `tests/lights/test_light_no_services_step.cpp` (`LightService_NoServicesStep`, tasks T056a); it is one
of the nine existing files that move (`contracts/tests.md` section 7).

Set aside (research R10): an `ITracer` nearest-hit query that accepts the light's emitter objects whatever their visibility flags, on the true
geometry: services 2.10.0, plus an edit of Geometry's three emitter-identity gates (`surface.cpp`); the hit is on the true surface while the
light samples its tables, so `p_l` is inconsistent for tessellated emitters.

## 5. Light ABI 1.1.0 (decided 2026-12-15, M3 A)

History row appended to `lightAbi.h` (quoted by `LIGHT_SERVICE.md`; `LightService_DocPaths` compares them):

| Version | Change |
|---|---|
| 1.1.0 | Spec 042. Additive: the optional slot `evalDirect` after `evalEmission`, read when `structSize` covers it: a light's entry along given directions from a reference batch (`NO_SAMPLE` when a direction misses the light), with the density in the measure `sampleDirect` gives. `rect`, `sphere`, `mesh`, `environment` and `boundarea` implement it; `point`, `spot`, `distant`, `classic` leave it null (delta). The `structSize` floor stays at `evalEmission`. |

```c
void (*evalDirect)(OrLightInstance *, OrLightHost *, const OrLightRefBatch *ref, const float *wi, OrDirectSamples *out);
```

`boundarea`'s `evalDirect` finds the point with `intersectEmitters` and runs the light shader once, 0-D, at that point with the real
receiver: the composite `sampleLight` builds, with the point given instead of drawn. It must be called inside a shading call or a sample-point
scope (else `UNAVAILABLE`, as `sampleLight`).

Service entry: `OrDirectAnswer CLightService::evalLight(const OrLightRefBatch &, const EligibleLights &, OrLightHandle, const float *wi)`.

Existing tests that pin the 1.0.0 version or the `OrLightKindTable` size move with this step, pre-approved by the maintainer on 2026-12-15 and
recorded in `validation.md`: `tests/lights/light_layout_c17.c` (tasks T054a) and `tests/lights/test_light_abi_layout.cpp` (`LightAbi_Layout`, T054b).
Together with the services pin of section 4 they are three of the nine existing files that move (`contracts/tests.md` section 7). The 1.1.0 step also
moves, pre-approved the same day (analyze Q1 A): the `newerMinor` table of `tests/lights/test_light_registry.cpp` (1.1.0 is no longer "newer": it
becomes 1.2.0, T054d), the two positional `OrLightKindTable`s of `light_registry_testkind.cpp` and `test_service_selection.cpp` (the trailing
`nullptr` for `evalDirect`, T054c) and the `version` and `history_row` mutations of `check_doc_paths_mutation.cmake` (T058a).

## 6. Tests (label `direct_mis`; `direct` too)

`Mis_SolidAngleFromArea` (US7 AS1: the converted `boundarea` density of a quad equals the `rect` kind's solid-angle density for the same quad at
the same point, to float rounding), `Mis_WeightsSumToOne`, `Mis_DeltaRules`, `Mis_NoNan`, `LightKind_EvalDirect_*` (each kind's `evalDirect`
at a `sampleDirect` sample's own direction returns that sample's contribution and density bit for bit; a missing direction is `NO_SAMPLE`),
`Emitter_IntersectMatchesSample` (a ray toward a sampled table point hits that point), `Direct_MisAgreement` (SC-008: a glossy plane under a
small bound light, MIS against light-only, equal within 4 standard deviations measured over 30 seeds, the MIS variance lower),
`Direct_DocPaths` (the measure table).
