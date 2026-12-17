# Contract: the estimator, the fallback, and the cell rules (FR-010 to FR-022, FR-052)

**Domains**: Transport (the estimator), Shading (`planSurfaceStep`, the `emissive` Bxdf), Graphics State and Scene Interface (the token).
Research R4, R13, R15, R17.

## 1. The estimator (one function, `direct::estimate`, called by `render` for every path)

For each sample of the work batch: research R4's formula. Inputs come from the work record and the transport services only.

| Rule | Value |
|---|---|
| intensity convention (FR-012) | every light term times `pi`; emission (`closureTreeEmission`) added unscaled |
| lights (FR-013) | every eligible light (selection probability 1); delta: 1 sample; non-delta: `lightsamples` samples, each with its BSDF companion (`mis-pdf.md`) |
| classic light entries | every entry that keeps the point is summed (each executed `illuminate`/`solar`), as `illuminance` sums them |
| visibility (FR-011) | `visibility(..., APPROXIMATE)`; shadow casters: `Attribute "visibility" "int transmission" [1]` only |
| `__nondiffuse`, `__nonspecular` (FR-014) | scale `diffuse`, `oren_nayar` by `1 - nonDiffuse`; `microfacet`, `reflection` by `1 - nonSpecular`; others unscaled |
| output (FR-015) | `radiance = Oi * (1 - holdout) * Lo` with `Oi = Os * presence` (premultiplied; presence = the `transparent` weight when the tree has a `transparent` component, else 1: `closureTreeHasTransparent`, stop S2); `opacity = Oi` |
| no light reaches | emission only; no diagnostic |
| grazing, below the horizon | 0, never NaN or negative |

Notices (one per frame per key, texts in `DIRECT_INTEGRATOR.md`) are **warnings** through the path IR-026 uses
(`warning(CODE_INCAPABLE, ...)`, `closureInterim.cpp`): they never set `RiLastError`, so a `direct` scene with, say, an ambient light still
exits 0. Only the `error` fallback (section 2) and a refused pair are errors.

| Key | Text (start) |
|---|---|
| ambient light (any) | `Integrator "direct" skips ambient lights` |
| `CONE` light, per light | `Integrator "direct": light "<name>" is a solar cone and is not sampled` |
| `rsl2` slot, per light | `Integrator "direct": light kind "<kind>" is not wired and is skipped` |
| delta lobe, **per frame** (as built; the work record carries no Bxdf name, so it cannot be per name: open for the maintainer, tasks.md Phase 10) | `Integrator "direct": a Bxdf has a delta lobe; it shows emitters only` |
| `Bxdf` object with `Interior`/`Exterior`, once per frame **per path** (the deferred capture's `openSamplePoints` and the frame consumer each raise it once; never once per Bxdf object) | `Integrator "direct": volume shaders do not apply to a Bxdf object's own transport` (FR-021) |
| display channel named after a shader output, per channel | `Integrator "direct": channel "<name>" has no shader on a Bxdf object and is 0` |
| light kind without `evalDirect`, per kind | `Integrator "direct": light kind "<kind>" is sampled without MIS` (`lightKindHasEvalDirect`, `lightRegistry.h`, decides it) |
| partial holdout, per frame | `Integrator "direct": a partial holdout scales the radiance only` (decided 2026-12-15, M7 A) |

A scene with no `LightSource` statement gets the default ambient light (`rendererContext.cpp`, `defaultlight`), which `direct` skips with the ambient notice above (a warning, exit 0): the `AreaLightSource` rows state it (converge, 2026-12-17; FR-022's text did not mention it).

## 2. The cell rules (FR-020), in `planSurfaceStep`

`ClosureFrame` gains `transport` (`Classic`, `Direct`), set per frame by the core with the frame's integrator, and the option's fallback.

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

## 3. Volumes and area lights (FR-021, FR-022)

- `Atmosphere`: runs on the integrated `Ci`/`Oi` of each camera hit (FR-021). Today `shade()` runs the atmosphere **before**
  `deliverClosures` (`shading.cpp:1741-1749` against `:1768`), so for a `Bxdf` batch it would fog `Ci = 0` and the consumer's output would then
  overwrite the fog. One Shading rule fixes the order for every path:
  - when the plan delivers to a consumer that writes outputs (the frame consumer's per-hit path), `shade()` runs the atmosphere **after** the
    outputs are copied into `Ci`/`Oi`;
  - when the batch is captured for deferral, `shade()` does not run the atmosphere; the hider runs it on the lit result (the reyes and zbuffer
    resolve and the cell path; decided 2026-12-15, analyze Q3 A). The film record given to `render` is a **staging buffer** (colour and opacity per
    sample). After `render` the hider runs the atmosphere on the staged colour and opacity inside the sample-point scope over the batch
    (`SamplePointScope::runAtmosphere`, `consumer-and-scope.md` section 4), then writes the final colour, opacity and `Ci`-fed channel slots to
    the fragments (before compositing) or to the bundle's `Ci`/`Oi`. **Limit, stated in the guide:** a fog that changes `Oi` does not revisit the
    culling and depth decisions the rasterizer already took (they are final before the deferral, research R3.1), so it never culls or reveals
    fragments behind it;
  - every other plan (every classic frame, every `Surface` object) keeps today's order, byte for byte.
  For a `Bxdf` object the atmosphere therefore runs per visibility sample rather than per vertex: new behaviour of a new cell, not a change to an
  existing one. Test: `Direct_Atmosphere_{reyes,zbuffer,raytrace,hits}` (a `fog` atmosphere over a lit `Bxdf` plane equals the fog of the lit
  colour), and `Direct_Atmosphere_ClassicOrder` (a classic scene with an atmosphere is byte-identical).
- `Interior`/`Exterior`: apply to rays a `Surface` shader spawns (056); the service's probes run no volume step (041).
- `AreaLightSource`: lights `Bxdf` objects on every camera hider; the emitter geometry is shaded by its own `Surface` or `Bxdf`.

## 4. The fallback token (FR-017)

| Layer | Edit |
|---|---|
| token | `RI_SURFACEFALLBACK` in `ri.h`/`ri.cpp`, `riVocabulary.h`, `riTokens.cpp` (gotcha 22's three lists; `Common_VocabularyConsistency`) |
| RIB parse | `RiAttributeV` and `RiOptionV`, `"shade"` block, `"surfacefallback"`; values `emission`, `hybrid`, `error`; anything else `CODE_RANGE`, previous value kept |
| storage | `COptions::surfaceFallback`, `CAttributes::surfaceFallback` (`Unset` = the option's), `SurfaceFallback` in `stateVocabulary.h` |
| pre-declaration | `initDeclarations()`: `Option "shade" "string surfacefallback"`, `Attribute "shade" "string surfacefallback"` (the declared set and its reference list grow by one) |
| output | `ribOut` writes both; the Python and Lua helpers gain the parameter (`BINDINGS_GUIDE.md`) |

Tests: `Fallback_Token_*` (parse, scoping, bad value, round trip), `Fallback_Emission_ByteIdentical_{reyes,zbuffer,raytrace}` (SC-003),
`Fallback_Hybrid_EqualsEmission`, `Fallback_Error_Diagnostic` (one error per shader name, exit -1, the default surface), `Fallback_Classic_NoEffect`.

## 5. The `emissive` Bxdf (FR-052)

Registered `emissive`, `color emittance` (default 1 1 1, `[0, inf)`, connectable), tree `uniform_edf(emittance)`. Tests: `Bxdf_Emissive_Registry`,
`Direct_Emissive_Radiance` (a pixel equals `emittance * Os`), `Bxdf_Emissive_ClassicSubstitute` (IR-026 under classic).
