---
title: "Performance and Quality Tips"
---

- `Points` is optimized for many small particles, and `Curves` for many thin segments such as hair and fur; group many curves into one call. Neither can be ray traced: use `Sphere` for ray-traced particles.
- Use [transparency shadow maps](/manual/reference/transparency-shadow-maps) for point clouds to get a more accurate transmission effect.
- When ray tracing curved surfaces, keep the ray bias (`Attribute "trace" "float bias"`) larger than the tessellation error to avoid self-intersection.
- `trace`, `gather`, `transmission` and `occlusion` use ray tracing.
- `indirectdiffuse()` and `occlusion()` are best used in two passes: write the cache, then read it (see [Attributes](/manual/reference/attributes), irradiance).
- Run expensive code only for front-facing points: `if (I.N < 0) { ... }`. This is not the same as making the surface one-sided.
- `Hider "raytrace"` shades only ray hits, so hidden points are never shaded.
