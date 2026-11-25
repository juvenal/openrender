---
title: "Raytracing in SL"
---

Objects are seen by rays according to their visibility attributes (see [Attributes](/manual/reference/attributes)).

## gather

```
gather(category, P, dir, angle, samples, ...) statement [else statement]
```

Shoots `samples` rays in a cone of `angle` about `dir`. The first statement runs for each hit, the `else` statement for each miss. Options: `"bias"`, `"maxdist"`, `"distribution"` (`"cosine"` or `"uniform"`), `"label"`. Outputs: `"surface:<variable>"` for a global variable of the hit surface, `"ray:length"`, `"ray:direction"`.

```
color totalColor = 0;
color hitColor;
float numHits = 0;
gather("irradiance", P, N, PI/2, 256, "surface:Ci", hitColor) {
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

`trace` fires a ray and returns the colour it hits; options include `"bias"` and `"label"`. `transmission` returns the transmission between two points, for ray-traced shadows in a light:

```
illuminate (from) {
    Cl = transmission(Ps, from) * intensity * lightcolor / (L . L);
}
```

## occlusion

```
float occlusion(point P, normal N, float samples, ...)
```

See [Global illumination](/manual/reference/global-illumination). Options include `"bias"`, `"environmentmap"` and the output `"irradiance"`.

## Ray information

- `uniform float raydepth()`: 0 for camera rays, one more for each ray level.
- `uniform string raylabel()`: the label of the ray that caused the shading.
- `float rayinfo(string key, output value)`: keys `"label"`, `"depth"`, `"origin"`, `"direction"`, `"length"`.
