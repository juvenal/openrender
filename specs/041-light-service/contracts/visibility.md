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
| any, at the trace max depth | none | 1 | `APPROXIMATE` | false | true |
| a `NO_SAMPLE`, `UNSUPPORTED` or class `AMBIENT`/`CONE` entry | none | 0 | `EXACT` | true | true |

**The ray.**
- `from` = the reference point's `P`.
- `to`:
  - the sample's `lightPoint.P` for an area sample or a delta position;
  - for `DELTA_DIRECTION` and `INFINITE`, the exit of the world bound along `wi` (`LightFrame` bound, with spec 056's rule for a ray
    with no finite end).
- `ray.t = dist - bias` and `ray.tmin = bias`, with `bias` the receiver's `Attribute "trace" "bias"`, as `iterateBoundAreaLight`.
- `flags = ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE`.
- `time` = the reference point's time.
- `depth = currentRayDepth + 1`, and `key` as in sampling-keys.md.
- `excludeLight` = the bound light's identity for `boundarea`, the `emitters` identity for `mesh`, and null otherwise.

The probe never runs a volume step (spec 056: `occluded` is a probe). Transmittance is binary (A2).

**The contract.** No result has `quality EXACT` unless a probe that ignores no occluder produced it, or the entry has no contribution.
An `EXACT` request answered approximately always has `valid = false`.

`LightVisibility_ExactNeverSilent` uses a light double that can only answer approximately, and checks every row of this table.
