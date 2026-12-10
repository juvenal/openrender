---
title: "Transparency shadow maps"
---

A regular shadow map stores only depth. A transparency shadow map (TSM) stores, for each pixel, the transparency as a function of depth, so semi-transparent objects cast correct shadows.

```
Display "test.tsm" "tsm" "z"     # transparency shadow map (reyes hider only)
Display "test.tif" "file" "z"    # depth map: MakeShadow "test.tif" "test.shd" turns it into a regular shadow map
```

A TSM needs square, power-of-two buckets. It is looked up with `shadow()` like any shadow map and returns the opacity at the query depth; `color shd = color shadow(...)` gives a full-colour lookup.
