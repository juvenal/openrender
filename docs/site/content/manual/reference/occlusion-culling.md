---
title: "Occlusion culling"
---

The scanline hiders cull occluded geometry: objects are processed front to back in each bucket, and an object whose bound lies behind samples that are already opaque is not shaded.
