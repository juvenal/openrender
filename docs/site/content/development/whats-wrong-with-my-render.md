---
title: "What's wrong with my render?"
---

## Cracks in texture-displaced surfaces

A surface displaced by a texture map can show cracks: small pinholes through which the background shows, along the edges where one grid meets the next. Each grid filters the texture over a footprint worked out from its own micropolygon size, and neighbouring grids are often diced at different rates. Where they meet, the same edge point reads slightly different texture values from the two sides, is displaced by different amounts, and the surface pulls apart.

Two remedies, which can be combined:

- Turn on binary dicing, which rounds the number of divisions of every grid up to a power of two, so that neighbouring grids are diced alike more often:

  ```
  Attribute "dice" "binary" [1]
  ```

- Look the texture up with a footprint of your own, using the form of `texture()` that takes the four corners of the area to filter. The footprint then no longer depends on the grid: every grid filters the same small area around a shared point. More samples smooth the lookup within that small area. From the displacement shader `texdisplace.sl`:

  ```
  #define NUMPIXELS 1024
  #define SINGLEPIX (1/NUMPIXELS)
  ...
  h = float texture(texname, s, t, s+SINGLEPIX, t, s, t+SINGLEPIX, s+SINGLEPIX, t+SINGLEPIX,
                    "samples", 16);
  P += amt * h * normalize(N);
  N = calculatenormal(P);
  ```

## None of this explains it

If a render, a shader compile or a run still looks wrong, report it with the [bug report form](https://github.com/juvenal/openrender/issues/new?template=bug.yml) on GitHub. It asks what happens and what you expected, the command and the smallest RIB scene or shader that shows the problem, the openRender version or commit, and the platform. Search the [open issues](https://github.com/juvenal/openrender/issues) first: the problem may already be known.
