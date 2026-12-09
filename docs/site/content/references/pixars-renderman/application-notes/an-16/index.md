---
title: "Application Note #16 — Cellnoise"
weight: 16
sidebar: references
---

Many patterns need one random number per region: a colour per tile, a height per brick, an on/off decision per cell of a
grid. `noise()` is the wrong tool for that. It varies smoothly inside each cell, its values bunch around 0.5, and taking
`noise()` of `floor(x)` returns exactly 0.5 for every cell in openRender (see
[Application Note #13](/references/pixars-renderman/application-notes/an-13/)). `cellnoise()` returns a value that is
constant over each unit cell, jumps at every integer, and is spread evenly between 0 and 1.

## What is standard

`cellnoise()` is part of RISpec 3.2, with the same four domains as `noise()`: one float, two floats, a point, or a point
and a float. openRender's `oshader` accepts all of them, cast to `float`, `color`, `point`, `vector` or `normal`:

```
float f = cellnoise(s);
float g = cellnoise(s, t);
color c = color cellnoise(P);
vector v = vector cellnoise(P, time);
```

A call with any other set of arguments fails to compile with `Function "cellnoise" is not found`.

## How openRender computes it

- The integer parts of the arguments are hashed, one after the other, into a table of 4096 random values between 0 and 1.
  No interpolation and no gradients are involved, so a call costs a few table lookups.
- The value is the same everywhere inside a cell, so the result does not depend on where in the cell the shading point
  is, and shading rate does not change it.
- A `color`, `point`, `vector` or `normal` result takes its three components from three different entries of the table, so
  the components differ from each other.
- Along one axis the 1-D form repeats every 4096 cells.

## Using it

Scale the argument to set the cell size, and use `floor()` of the same scaled coordinate to find where the cell's edges
are. The shader below colours each cell of a grid at random and draws a line of grout around it. The file,
`celltiles.sl`:

```
surface celltiles(float frequency = 4;
                  float grout = 0.06;
                  color groutcolor = 0.15)
{
    point Po = transform("object", P) * frequency;
    float x = xcomp(Po), y = ycomp(Po);
    color tile = color cellnoise(x, y);
    float fx = x - floor(x), fy = y - floor(y);
    float inside = step(grout, fx) * step(fx, 1 - grout) * step(grout, fy) * step(fy, 1 - grout);

    Oi = Os;
    Ci = Oi * mix(groutcolor, tile, inside);
}
```

The scene renders it on a square that spans −1 to 1 in object space, 8 × 8 cells. The file, `cellnoise.rib`:

```
Option "searchpath" "string shader" [".:&"]
Format 256 256 1
PixelSamples 4 4
Display "cellnoise.tif" "file" "rgb"
Projection "orthographic"
ScreenWindow -1.05 1.05 -1.05 1.05
Translate 0 0 5
WorldBegin
  Surface "celltiles" "float frequency" [4]
  Polygon "P" [-1 -1 0  -1 1 0  1 1 0  1 -1 0]
WorldEnd
```

![An 8 by 8 grid of tiles, each a different random colour, separated by dark grout lines.](cellnoise.png)

Other uses follow the same pattern:

- Offset each cell's feature by a random amount: `point jitter = point cellnoise(Po)` gives three repeatable numbers
  per cell, for example to place a spot or a scale inside it.
- Decide per cell: `if (cellnoise(x, y) < 0.3)` keeps about 30% of the cells, since the values are uniform.
- Vary per object: pass a different constant per object (a shader parameter) to get one random value for the whole object.

`cellnoise()` changes value abruptly at cell edges. The jump is a hard edge in the image and aliases like any other hard
edge. The grout above uses `step()`, which aliases; `filterstep()` in its place filters the transition over the shading
point's footprint (see [Application Note #25](/references/pixars-renderman/application-notes/an-25/)).

Negative coordinates: in the current code `cellnoise()` converts a negative argument to an unsigned integer directly,
which C++ leaves undefined; on the build measured in [Application Note #13](/references/pixars-renderman/application-notes/an-13/)
every negative coordinate falls in the same cell (GitHub #254). Offset the argument (`cellnoise(x + 1000)`) to keep it
positive.
{.warn}

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-16" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-16" "RISpec 3.3 draft" >}}
