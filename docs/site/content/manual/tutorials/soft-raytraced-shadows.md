---
title: "Soft Raytraced Shadows"
date: 2025-12-10
---

# Soft Raytraced Shadows

A traced `shadow()` from a point `P` to a light's position gives a hard edge: each point is either lit or not. Two parameters of the call
soften it, by sampling more than one ray for each point.

```
float lit = 1 - shadow("raytrace", Ps, "samples", 16, "samplecone", 0.05);
```

- `"samples"` is the number of rays traced for each point. More rays give a smoother result and a longer render.
- `"samplecone"` is the half-angle, in radians, of the cone the rays are spread in around the direction of the light. `"blur"` is the
  same control under the name the shadow-map form uses; on a traced call the larger of the two counts.
- `"samplebase"` (and `"width"`, `"swidth"`, `"twidth"`, which scale it) widens the origin of the rays, so that they start from a small area
  around `P` and not from one point. The old spelling `"sampleBase"` still works and warns once per shader.

A light with a size gives a soft shadow by itself when it is a [bound area light](../../reference/area-lights/): the light shader runs once for each sample of the
emitter and the renderer weights the samples, so no `"samplecone"` is needed.

The end of each ray is the light's position, in a light and in a surface alike (a surface calls the traced `shadow()` inside `illuminance`), so the
softness does not depend on where the call is made. `"maxdist"` limits the length of the ray, `"label"` names the rays, and `"sblur"`, `"tblur"`,
`"filter"` and `"bias"` belong to the shadow-map form and are ignored on a traced call (the bias of a traced call is `Attribute "trace" "bias"`).
The full list is in [SL functions](../../reference/sl-functions/#shadow).
