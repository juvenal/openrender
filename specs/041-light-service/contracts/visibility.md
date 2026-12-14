# Contract: visibility queries (FR-021, US5, SC-007, §5.6)

```c
typedef enum OrVisibilityQuality { OR_VISIBILITY_EXACT, OR_VISIBILITY_APPROXIMATE } OrVisibilityQuality;
typedef struct OrVisibilityResult { float transmittance[OR_LIGHT_MAX_CHANNELS]; uint8_t valid; uint8_t quality; } OrVisibilityResult;
```

`CLightService::visibility(ref, answer, requested, out)` gives one result per sample entry of `answer`.

| Light | Probe | `transmittance` | `quality` | `valid` for `EXACT` | `valid` for `APPROXIMATE` |
|---|---|---|---|---|---|
| C++ kind, `boundarea`, `classic` without visibility evidence | `libshader::occluded(ctx, ray, excludeLight)` | 0 if blocked, else 1 | `EXACT` | true | true |
| `classic` with visibility evidence (`TRACES_OWN_VISIBILITY`) | none (the shadow is inside `Cl`) | 1 | `APPROXIMATE` | **false** | true |
| any, with no tracer on the context | none | 1 | `APPROXIMATE` | false | true |
| any, at the trace max depth (`rayDepth() >= MaxRayDepth`) | none | 1 | `APPROXIMATE` | false | true |
| a `NO_SAMPLE`, `UNSUPPORTED` or class `AMBIENT`/`CONE` entry | none | 0 | `EXACT` | true | true |

**The ray.**
- `from` = the reference point's `P`.
- `to`:
  - the sample's `lightPoint.P` for an area sample or a delta position (for a classic `illuminate` entry that is `Ps + savedState[0]`,
    classic-adapter.md);
  - for `DELTA_DIRECTION` and `INFINITE`, the exit of the world bound along `wi` (`LightFrame` bound, with spec 056's rule for a ray
    with no finite end).
- `ray.t = dist - bias` and `ray.tmin = bias`, with `bias` the receiver's `Attribute "trace" "bias"`, as `iterateBoundAreaLight`.
- `flags = ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE`.
- `time` = the reference point's time.
- `depth = currentRayDepth + 1`, and `key` as in sampling-keys.md.
- `excludeLight` = the bound light's identity for `boundarea`, the `emitters` identity for `mesh`, and null otherwise.

**The depth rule.** `CHider::occluded()` itself reports "unblocked" when the context is past the maximum ray depth (it refuses the
probe, `probeRefused`, GitHub #288), so an `EXACT` answer taken from it would be silently wrong. The service therefore reads the limit
itself, with `getAttribute(AttributeRequest{AttributeScope::Option, {}, "MaxRayDepth", ...})` (answered by
`rendererShadingServices.cpp` at `:240` and `:445`: no services step; the call pattern is `shading.cpp:2121`), and compares
`context.rayDepth() >= max` **before** probing: at or past it the row above applies. If the services do not answer (a double, the
imager) the service probes as normal. A hider-level test, `LightVisibility_MaxDepth`, uses a real hider (an occluder in front of the
sample and the option set to a depth the context is at): the answer is `APPROXIMATE`, `valid` false, and never `EXACT` with
transmittance 1.

The probe never runs a volume step (spec 056: `occluded` is a probe). Transmittance is binary (A2).

**The contract.** No result has `quality EXACT` unless a probe that ignores no occluder produced it, or the entry has no contribution.
An `EXACT` request answered approximately always has `valid = false`.

`LightVisibility_ExactNeverSilent` uses a light double that can only answer approximately, and checks every row of this table.

## Decisions of Phase 11 (2026-12-11)

- **The answer carries what the probe needs.** `sampleLight` and `sampleDirect` annotate every entry of an `OrDirectAnswer` with `excludeLight` (the identity the probe must not be blocked by: the bound light's shader instance for `boundarea`, the `emitters` of a `mesh`, null otherwise) and `lightKey`, taken from the `EligibleLights` the answer was made against (a handle's index is a place in that list, so `visibility()` could not find them alone). An answer built by hand leaves both empty: no exclusion, key 0.
- **The probe's key** is `childKey(pointKey, ray.depth, kLightVisibilitySite, lightKey32(lightKey), ordinal)` with `ray.depth = rayDepth() + 1`, as `iterateBoundAreaLight` keys its shadow rays (`kAreaLightShadowSite`, the sample index); the point key is the state's `pointKeys[p]` (zero with no state).
- **The limit** is read through the services (`getAttribute(Option, "MaxRayDepth")`) and compared with `rayDepth()` before probing; a context whose limit cannot be read (services that do not answer MaxRayDepth, or no services) answers APPROXIMATE like the limit itself (Phase 12: the hider would refuse a probe at a limit the service cannot see, and answer "unblocked"). The renderer's services always answer, so a production context is never in that state. A context with neither its own tracer nor the services' answers APPROXIMATE without calling `libshader::occluded` (which would warn).
- **A probe whose ends touch** (`dist <= bias` or `<= C_EPSILON`) is not traced and is EXACT with transmittance 1, as `iterateBoundAreaLight` treats it. With no `LightFrame` an infinite entry cannot be ended at a world bound: APPROXIMATE.
