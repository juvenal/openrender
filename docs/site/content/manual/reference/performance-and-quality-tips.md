---
title: "Performance and Quality Tips"
---

- `Points` is optimized for many small particles, and `Curves` for many thin segments such as hair and fur; group many curves into one call. Both are ray traced, but on the raytrace hider each curve segment is tessellated when a ray first reaches it, so a large amount of hair costs more there than on `reyes` (see [Hiders](/manual/reference/hiders#points-and-curves-on-the-raytrace-hider)).
- Use [transparency shadow maps](/manual/reference/transparency-shadow-maps) for point clouds to get a more accurate transmission effect.
- When ray tracing curved surfaces, keep the ray bias (`Attribute "trace" "float bias"`) larger than the tessellation error to avoid self-intersection.
- `trace`, `gather`, `transmission` and `occlusion` use ray tracing.
- `indirectdiffuse()` and `occlusion()` are best used in two passes: write the cache, then read it (see [Attributes](/manual/reference/attributes), irradiance).
- Run expensive code only for front-facing points: `if (I.N < 0) { ... }`. This is not the same as making the surface one-sided.
- `Hider "raytrace"` shades only the grids its camera rays land in, so a part of a surface that no camera ray reaches is never shaded. Within a grid that a ray does reach, it shades every point, hidden ones included, as `reyes` does (see [Hiders](/manual/reference/hiders#limits)).
