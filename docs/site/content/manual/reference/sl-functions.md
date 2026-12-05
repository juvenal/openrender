---
title: "SL Functions"
date: 2025-12-10
---

# SL Functions

Placeholder content for SL functions documentation.

## random() and urandom()

`random()` returns a float, a color, a point or a vector of uniform values in [0, 1); `urandom()`
does the same. The values come from the scene's sampler ([Options](../options/#sampling-options)):
each call at each shading point draws from a sub-stream keyed by the point's identity, the shader,
the call site and how many times the call has run at that point. So:

- a point gets the same values whichever thread, bucket or process shades it, and under the
  interpreter (`.rslo`) and the LLVM JIT (`.slo`) alike;
- two calls, or two iterations of one loop, get different values, and adding a call does not
  change what the others draw;
- the derivative of a draw (`Du()`, `Dv()`) is 0.

Each call is a separate sub-stream, so a loop of `random()` calls is not stratified across its
iterations: use the `"samples"` parameter of `trace()`, `transmission()` or `occlusion()` when the
loop is an integral the sampler should stratify.

A **uniform** `random()` (one value for the whole invocation) is keyed by the grid under the reyes
hider and by the shading batch under the raytrace hider; the batch depends on the bucket, so under
raytrace that value may change when the bucket size changes.


## shadow()

```
float shadow(string name[channel]; point P [, parameterlist])
color shadow(string name[channel]; point P [, parameterlist])
float shadow(string name[channel]; point P1, P2, P3, P4 [, parameterlist])
color shadow(string name[channel]; point P1, P2, P3, P4 [, parameterlist])
```

`shadow()` answers how much of the light from a light source is blocked before it reaches `P`: 0 where the point is lit, 1 where it
is fully in shadow. The same call has two forms, chosen by the first argument, and every shader type may call either of them (a light,
a surface, a displacement, an interior or exterior volume shader, an imager). The compiled shader behaves the same as `.rslo`
and as `.slo`, on the `reyes`, `zbuffer` and `raytrace` hiders.

### The map form

Any name other than `"raytrace"` (and the deprecated `"shadow"` below) is a shadow map: a depth map made by `MakeShadow` or `otexmake -shadow`
from a depth image (see [Raytraced shadows](../../tutorials/raytraced-shadows/)). The float form is the fraction of the filtered region
that lies farther from the light than the map's depth; the colour form returns the map's channels (a transparency shadow map gives
its opacity). With four points the region is the quadrilateral `P1` to `P4`, filtered as RISpec 3.2 Table 15.2 defines.
`MakeShadow` reads the depth image by its content, so the tiled TIFF that a `"shadow"` or `"zfile"` display writes is read without a
message and a depth file under any name (`spot-depth.z`) is accepted; a file that holds no image is refused.

One file name may be used by `texture()` and by `shadow()` or `environment()` in the same frame, in either order: each call gets an object
of its own kind.

### The traced form

With the name `"raytrace"`, `shadow()` traces a ray from `P` to the light's position and answers the occlusion on the way:
`1 - transmission` for each channel, so a semi-transparent occluder counts; the float form is the mean of the channels.
(`environment()` uses the same name for its traced form, and `"reflection"` for the reflection ray; `shadow()` also still accepts the
deprecated `"shadow"`.) Only objects with `Attribute "visibility" "int transmission" [1]` block the ray, by their
`"string transmission"` mode; `"transparent"` leaves it unshadowed. The ray is limited by `Option "trace" "maxdepth"`: a call made at the maximum ray depth traces nothing and
answers 0, as `transmission()` answers full transmission.

The ray's origin is always the argument point `P` (also when `P` is not the shaded point), and its end is the light's position:

| Where `shadow()` is called | End of the ray |
|---|---|
| A light, inside `illuminate` | `Ps - L`, the light's position |
| A light, inside `solar` | `Ps - L`, beyond the world bound (see `solar` below) |
| A surface or volume shader, inside `illuminance` | `Ps + L` for every light of the loop: the light's position; for a distant light a point beyond the world bound; for a bound area light ([area lights](../area-lights/)) the emitter point sampled for that pass |
| Any shader outside every light state (a surface outside `illuminance` or after it, a light outside its block) | none: the call answers 0, builds no ray and warns once |

A call from a surface or a volume shader therefore belongs inside `illuminance`:

```
float lit = 1;
illuminance(P) {
    lit *= 1 - shadow("raytrace", P);
}
```

`illuminance` in an `Interior`, `Exterior` or `Atmosphere` shader is an openRender extension of RISpec 3.2 (which defines it for surfaces).
`oshader` warns, once per call site and with file and line, for a literal `"raytrace"` or `"shadow"` in a shader that is not a light, outside
every `illuminance` (calls in a function that is only called from inside `illuminance` do not warn). The warning does not stop the
compile and changes no byte of the object. A ray that a volume shader's own `shadow()` spawns is attenuated by the volume shader of the side
of the spawning surface, as every other traced ray ([Solid CSG operations](../solid-csg-operations/#interior--exterior-shading)).

### Parameters

Both forms accept every parameter below; a parameter that a form does not use is ignored (RISpec 3.2 and 3.3: an unsupported parameter is
ignored), never refused.

| Parameter | Map form | Traced form |
|---|---|---|
| `"blur"` | blur added in s and t | cone half-angle (the larger of `"blur"` and `"samplecone"`) |
| `"sblur"`, `"tblur"` | blur of one direction, replacing `"blur"` there | ignored |
| `"width"` | footprint multiplier | origin footprint multiplier (as `"samplebase"`) |
| `"swidth"`, `"twidth"` | footprint multiplier, one direction | origin footprint multiplier, one direction |
| `"samples"` | filter samples | rays per point |
| `"bias"` | depth bias of the comparison | **ignored**: `Attribute "trace" "bias"` applies |
| `"filter"` | filter name (`"box"` by default) | ignored |
| `"fill"` | value where nothing is found | no effect |
| `"samplecone"`, `"samplebase"`, `"maxdist"`, `"label"` | no effect | cone half-angle, origin jitter scale (1 by default), ray length limit, ray label |
| `"minsamples"`, `"subset"`, `"hitmode"`, `"hitsides"` | no effect | ignored (no adaptive sampling, no trace groups; the `transmissionhitmode` attribute decides the hit mode) |

`"sampleBase"` is the old spelling of `"samplebase"`: it still works wherever it was accepted and warns once per shader, as does the
map name `"shadow"` (`shadow("shadow", ...) is deprecated: use "raytrace"`). With four points, the traced ray starts at their centroid and the
extent of the four points is the origin footprint.

## solar

`solar()` and `solar(axis, angle)` open a light's block that casts light from infinitely far away. RISpec 3.2 does not define the length of `L`
inside the block; openRender defines it so that a traced `shadow()` from the block always reaches past the world bound, for any scene size:

- `solar(axis, 0)`: `L` points along `axis`, at least as long as the diagonal of the world bound (a longer `axis` keeps its length).
- `solar(axis, angle)` with `angle` above 0, and `solar()` (a cone of the whole sphere around the placeholder axis `(0, 0, 1)`): the receivers inside the
  cone of half-angle `angle` around `axis` are lit, from the direction in the cone that is nearest the receiver's `illuminance` axis; `L` has
  the length of the world-bound diagonal.

Do not rely on the exact length of `L` inside `solar`; rely on `Ps - L` lying past the world bound. On the receiver's side `normalize(-L)` is the unit
direction toward the light, as everywhere.
