# Contract: the RSL `shadow()` builtin (spec 060)

The user-facing contract, the same in `.rslo` and `.slo`, on the reyes, zbuffer and raytrace hiders (`camerahits` `cells` and `hits`). The site
pages of FR-031 state it in these terms. Sources: RISpec 3.2 section 15.7.3 and Table 15.2 (the map form), the PRMan 13.5 section 15 (colour
signatures, `"bias"` uniform), rayintro (the traced form), Pixie (colour meaning, `"fill"`, `"maxdist"`, `"samplecone"`, `"label"`).

## Signatures

```
float shadow(string name[channel]; point P [, parameterlist])
color shadow(string name[channel]; point P [, parameterlist])
float shadow(string name[channel]; point P1, P2, P3, P4 [, parameterlist])   # new (FR-017)
color shadow(string name[channel]; point P1, P2, P3, P4 [, parameterlist])   # new (FR-017)
```

## The two forms

| | Map form (any other name) | Traced form (`"raytrace"`; `"shadow"` deprecated) |
|---|---|---|
| Legal in | every shader type | every shader type; it traces only where a light gives it a far end (below) |
| Result, float | fraction of the region farther from the light than the map's depth (1 shadowed, 0 lit); a colour map's mean | occlusion `1 - mean(transmission)` |
| Result, colour | the map's channels (a TSM's opacity, Pixie) | `1 - transmission` per channel; a semi-transparent occluder counts |
| One-point region | the footprint of `P` (as today) | ray origin `P`, origin footprint from `P`'s derivatives |
| Four-point region | the region with corners P1..P4 (Table 15.2 filter) | ray origin the centroid; origin footprint the four points' extent |

## The traced form's far end

| Where the call runs | Far end | Volume side (spec 056) |
|---|---|---|
| A light, inside `illuminate` | `Ps - L` (the light's position) | `lightSideN` |
| A light, inside `solar` | `Ps - L`, past the world bound (`solar.md`) | `lightSideN` |
| A surface or volume shader, inside `illuminance` (a classic point light) | `Ps + L` (the light's position) | the state's `N` |
| Same, a bound area light (spec 057) | `Ps + L`: the emitter point sampled for this pass | the state's `N` |
| Same, a distant light | `Ps + L * D_w`, past the world bound | the state's `N` |
| Any shader outside every light state (a surface outside `illuminance`, after it, with no lights; a light outside its block) | none: the call answers 0 (both forms), builds no ray, reads no `L`, warns once | n/a |

The rays are traced as bundles (`transmission()`'s mechanism, rayintro), limited by `Option "trace" "maxdepth"`: a call made at the maximum ray
depth traces nothing and answers 0 (every ray a miss), as `transmission()` answers full transmission. The origin is always the argument point (FR-006), so an argument offset along `N` moves the origin and not the far end. Inside `illuminance`, `Ps`
is the loop's position argument. A light's call outside its `illuminate`/`solar` block reads the `L` the light starts with (0), so its ray has no
length (unchanged; #236 (b)).

## Parameters

Every parameter below is accepted by both forms; none is refused (RISpec 3.2 and 3.3: an unsupported parameter "should be ignored").

| Name | Type | Map form | Traced form |
|---|---|---|---|
| `blur` | varying float | blur added in s and t (Table 15.2) | cone half-angle, the larger of `blur` and `samplecone` |
| `sblur`, `tblur` | varying float | blur of one direction; replaces `blur` there | ignored |
| `width` | uniform float | footprint multiplier (Table 15.2) | origin footprint multiplier (acts as `samplebase`) |
| `swidth`, `twidth` | uniform float | footprint multiplier, one direction | origin footprint multiplier, one direction |
| `samples` | uniform float | filter samples | rays per point |
| `bias` | uniform float | depth bias of the comparison | **ignored**; `Attribute "trace" "bias"` applies (rayintro) |
| `filter` | uniform string | filter name (default `"box"`) | ignored |
| `fill` | float | the value where nothing is found (Pixie) | no effect |
| `samplecone` | varying float | no effect | cone half-angle |
| `samplebase` | varying float | no effect | origin jitter scale (default 1) |
| `sampleBase` | varying float | as `samplebase` | as `samplebase`; **deprecated**, one warning per shader |
| `maxdist` | varying float | no effect | ray length limit (Pixie) |
| `label` | uniform string | no effect | ray label |
| `minsamples` | varying float | no effect | ignored (no adaptive sampling) |
| `subset` | uniform string | no effect | ignored (no trace groups) |
| `hitmode` | uniform string | no effect | ignored (the `transmissionhitmode` attribute decides) |
| `hitsides` | uniform string | no effect | ignored (no one-sided test on traced rays) |

What blocks a traced shadow: objects with `Attribute "visibility" "int transmission" [1]`, by their `"string transmission"` mode (Pixie);
`"transparent"` leaves the ray unshadowed.

## Diagnostics

| Situation | When | Text (stable) |
|---|---|---|
| Traced call outside every light state | run time, once per process (unchanged) | `shadow("raytrace") outside a light shader and outside illuminance has no light direction: it returns 0 (not shadowed)` |
| Map name `"shadow"` | run time, once per shader | `shadow("shadow", ...) is deprecated: use "raytrace" (shader <name>)` |
| `"sampleBase"` (any builtin that takes it) | bind time, once per shader | `"sampleBase" is deprecated: use "samplebase" (shader <name>)` |
| Literal traced name in a non-light shader, outside every `illuminance` after inlining | compile time, once per call site | `compiler-diagnostics.md` |

## Not changed

`environment()` (its `"bias"`, its traced form, its parameter set), `transmission()`'s results, `visibility()`, the photon pass (a light run by the
photon hider keeps the light rule), `textureinfo(..., "type")` on a map.
