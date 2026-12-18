---
title: "Raytracing in SL"
aliases:
  - /manual/reference/raytracing-from-c/
---

Objects are seen by rays according to their visibility attributes (see [Attributes](/manual/reference/attributes)). The ray-traced functions are `gather`, `trace`, `transmission`, `visibility`, `occlusion` and `indirectdiffuse`, and `environment()` and `shadow()` with the name `"raytrace"`. They work under every hider.

## gather

```
gather(category, P, dir, angle, samples, ...) statement [else statement]
```

Shoots `samples` rays in a cone of `angle` about `dir`. The first statement runs for each hit, the `else` statement for each miss.

The category chooses what `gather` does (RISpec 3.3 draft, section 13):

- `""` and `"illuminance"`: the rays are traced, as described here.
- `"samplepattern"`: the sample rays are made but none is traced. The `else` statement runs once per sample, the `ray:` outputs are filled, and the `surface:` outputs are left unchanged. Use it to read the directions `gather` would use.
- Any other name prints a warning once per shader and gathers as `"illuminance"`.

A `.slo` shader compiled before the category was read ignores it until it is recompiled with `oshader --jit`.

| Option | Default | Meaning |
|---|---|---|
| `"bias"` | `Attribute "trace" "bias"` | the offset of the rays' start |
| `"maxdist"` | infinite | the longest distance a ray looks for a hit |
| `"samplebase"` | 1 | how far the rays' origins are jittered across the micropolygon |
| `"distribution"` | `"cosine"` | `"cosine"` or `"uniform"`; any other value is taken as `"cosine"` |
| `"label"` | `"gather"` | the label of the rays |

Any other name is an output, filled for each hit:

- `"surface:<variable>"`: a global variable of the hit surface's shader, a float, colour, point, vector or normal;
- `"ray:origin"`, `"ray:direction"` and `"ray:length"`.

A name that is neither an option nor one of these outputs is an error.

```
color totalColor = 0;
color hitColor;
float numHits = 0;
gather("illuminance", P, N, PI/2, 256, "surface:Ci", hitColor) {
    totalColor += hitColor;
    numHits++;
}
totalColor /= numHits;
```

## trace and transmission

```
color trace(point P, vector R, ...)
color transmission(point P1, point P2, ...)
```

`trace` fires rays along `R` and returns the colour they hit. `transmission` returns how much light gets from `P2` to `P1` through the objects between them, for ray-traced shadows in a light:

```
illuminate (from) {
    Cl = transmission(Ps, from) * intensity * lightcolor / (L . L);
}
```

Both take the same options:

| Option | Default | Meaning |
|---|---|---|
| `"samples"` | 1 | the number of rays; the result is their average |
| `"samplecone"` | 0 | the half-angle, in radians, of the cone the rays are spread over |
| `"bias"` | `Attribute "trace" "bias"` | the offset of the rays' start |
| `"sampleBase"` | 1 | how far the rays' origins are jittered across the micropolygon |
| `"maxdist"` | infinite | `transmission` only: the longest distance looked at |
| `"label"` | `""` | the label of the rays |

`"sampleBase"` is spelled with a capital B here, unlike the `"samplebase"` of `gather()` and `occlusion()`. `trace` accepts `"maxdist"` but ignores it (GitHub #98). Any other name is an error ("Unknown parameter").

## visibility and the float trace

```
float visibility(point P1, point P2)
float trace(point P, vector R)
```

`visibility` returns 0 when an object blocks the segment from `P1` to `P2`, and 1 otherwise. Only objects that carry `Attribute "visibility" "int transmission" [1]` block it, the rule `transmission()` and ray-traced `shadow()` follow, and the surfaces at `P1` and `P2` themselves never count. The float form of `trace` returns the distance along `R` to the nearest hit. Neither takes options.

## shadow("raytrace") from any shader type

A traced `shadow()` has to know where the light is. The ray therefore runs

- in a light, inside `illuminate` or `solar`, from `P` to the light's position (`Ps - L`);
- in a surface or volume shader, inside `illuminance`, from `P` to the position of each light of the loop (`Ps + L`; beyond the bounds of the
  scene for a distant light, at the sampled point of a [bound area light](/manual/reference/area-lights));
- nowhere in any other place: the call answers 0, builds no ray and warns once, and `oshader` warns when it can see such a call.

```
surface lit(float Kd = 1)
{
    normal Nf = faceforward(normalize(N), I);
    color C = 0;
    illuminance(P, Nf, PI / 2) {
        C += Cl * (Nf . normalize(L)) * (1 - shadow("raytrace", P));
    }
    Ci = Cs * Kd * C;
    Oi = Os;
}
```

The result is `1 - transmission` (the mean of the channels for the float form). `Attribute "trace" "float bias"` is the bias of a traced call,
and the call's own `"bias"` applies to shadow maps only. A call made at the maximum ray depth (`Option "trace" "maxdepth"`) traces nothing and
answers 0. What blocks the ray is in [Raytraced shadows / reflections](/manual/reference/raytraced-shadows-and-reflections).

## occlusion and indirectdiffuse

```
float occlusion(point P, normal N, float samples, ...)
color indirectdiffuse(point P, normal N, float samples, ...)
```

See [Global illumination](/manual/reference/global-illumination#irradiance-and-occlusion) for their options and outputs.

## Ray information

- `uniform float raydepth()`: 0 for camera rays, one more for each ray level.
- `uniform string raylabel()`: the label of the ray that caused the shading.
- `float rayinfo(string key, output value)`: keys `"label"`, `"depth"`, `"origin"`, `"direction"`, `"length"`.
