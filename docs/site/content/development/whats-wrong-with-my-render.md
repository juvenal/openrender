---
title: "What's wrong with my render?"
---

## Cracks in texture-displaced surfaces

Displacement driven by a texture can crack between grids when neighbouring grids filter the texture differently. Two remedies: binary dicing (`Attribute "dice" "binary" 1`), and a texture lookup with a fixed footprint, using the four-corner form of `texture()`:

```
#define NUMPIXELS 1024
#define SINGLEPIX (1/NUMPIXELS)
P += amt * texture(texname, s, t, s+SINGLEPIX, t, s, t+SINGLEPIX, s+SINGLEPIX, t+SINGLEPIX,
                   "samples", 16) * normalize(N);
```
