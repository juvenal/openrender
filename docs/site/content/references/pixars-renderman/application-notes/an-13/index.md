---
title: "Application Note #13 — Properties of RenderMan Noise Functions"
weight: 13
sidebar: references
---

Shader writers build patterns from `noise()` by scaling it, shifting it, thresholding it and adding octaves of it. To do
that well you need to know what values it actually returns: its range, where most of its values fall, how large its
features are and when it repeats. RISpec 3.2 only promises a value between 0 and 1. Everything else depends on the
renderer, so this page describes openRender's noise and gives numbers measured from it.

## What is standard

RISpec 3.2 defines `noise()`, `pnoise()` (periodic noise) and `cellnoise()` with a 1-D (one float), 2-D (two floats), 3-D
(a point) or 4-D (a point and a float) argument, each castable to `float`, `color`, `point` or `vector`. It says that
`noise()` lies between 0 and 1, that `pnoise(v, p)` equals `pnoise(v + p, p)`, and that `cellnoise()` is uniform between
0 and 1 and constant between integer lattice points. openRender accepts every one of these forms, plus `normal` casts. The
statistics below, and the measured ones in Pixar's note, describe one implementation each; a shader tuned to one
renderer's distribution may look different on another.

## How openRender computes noise

- `noise()` is gradient noise on the integer lattice: a pseudo-random gradient at each lattice point, blended with the
  quintic curve 6t⁵ − 15t⁴ + 10t³. The blend has continuous first and second derivatives, so bump maps built on noise show
  no creases at cell borders.
- Gradient noise is zero at every lattice point. openRender maps it to `0.5 * (1 + k * n)`, so `noise()` of a whole number
  (or of a point with integer coordinates) is exactly 0.5. Sampling noise only at integers gives a constant.
- `k` is a fixed scale per dimension (0.188 in 1-D, 0.507 in 2-D, 0.936 in 3-D, 0.87 in 4-D), chosen to bring each form
  roughly into the 0 to 1 range. The four forms therefore do not have the same spread.
- The lattice repeats every 256 units along each axis: `noise(p)` and `noise(p + 256)` are the same.
- `vector`, `point`, `color` and `normal` noise run the same function three times with three different permutation tables,
  so their components are independent of each other but each has the distribution of the `float` form.
- `cellnoise()` picks one of 4096 stored random values by hashing the integer parts of its arguments. The stored values lie
  between 0 and 1 with a mean of 0.5. Along one axis the 1-D form repeats every 4096 units.
- `pnoise()` rounds each period down to an integer; a period below 1 is treated as 1.

## Measured statistics

The numbers below come from the shader `noisestats.sl` run in openRender, over 200000 samples per function, spread evenly through
the cube from −100 to 100 on each axis (an additive sequence that never lands on a lattice point). The two 1-D `cellnoise`
rows use 40 times that range, about 4000 cells on each side of zero.

| Function | Min | Max | Mean | Std. dev. |
|---|---|---|---|---|
| `float noise(x)` | 0.147 | 0.853 | 0.501 | 0.110 |
| `float noise(x, y)` | 0.117 | 0.882 | 0.500 | 0.124 |
| `float noise(P)` | 0.042 | 0.924 | 0.500 | 0.123 |
| `float noise(P, t)` | 0.059 | 0.959 | 0.500 | 0.127 |
| `xcomp(vector noise(P))` | 0.042 | 0.924 | 0.500 | 0.123 |
| `float pnoise(P, (16,16,16))` | 0.090 | 0.904 | 0.499 | 0.122 |
| `float cellnoise(P)` | 0.000 | 1.000 | 0.513 | 0.285 |
| `float cellnoise(x)`, x > 0 | 0.000 | 1.000 | 0.499 | 0.289 |
| `float cellnoise(x)`, x < 0 (every sample the same value) | 0.510 | 0.510 | 0.510 | 0 |

The share of values in each tenth of the range (the last two columns count values outside 0 to 1):

| Function | 0–.1 | .1–.2 | .2–.3 | .3–.4 | .4–.5 | .5–.6 | .6–.7 | .7–.8 | .8–.9 | .9–1 | < 0 | > 1 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `float noise(x)` | 0.0% | 0.6% | 3.5% | 12.0% | 34.2% | 33.1% | 12.2% | 3.9% | 0.5% | 0.0% | 0 | 0 |
| `float noise(x, y)` | 0.0% | 0.2% | 5.2% | 16.5% | 28.4% | 28.0% | 15.8% | 5.6% | 0.3% | 0.0% | 0 | 0 |
| `float noise(P)` | 0.0% | 0.4% | 4.8% | 16.7% | 28.7% | 27.3% | 16.5% | 5.1% | 0.5% | 0.0% | 0 | 0 |
| `float noise(P, t)` | 0.0% | 0.5% | 5.3% | 16.7% | 27.5% | 27.3% | 16.6% | 5.5% | 0.6% | 0.0% | 0 | 0 |
| `float cellnoise(P)` | 9.4% | 7.3% | 12.0% | 9.6% | 10.4% | 9.5% | 10.7% | 9.3% | 11.6% | 10.3% | 0 | 0 |

Periodicity, as the largest difference found over 10000 points:

| Test | Largest difference |
|---|---|
| `noise(P)` against `noise(P + (256,256,256))` | 0.000020 |
| `pnoise(P, 16)` against `pnoise(P + 16, 16)`, whole cube | 0.617105 |
| the same, points with positive coordinates only | 0.000006 |

## What the numbers mean for a shader

- A threshold such as `step(0.7, noise(P))` covers the share of values above 0.7 that the histogram shows for that form,
  not 30% of the surface: noise is not uniform the way `cellnoise()` is. Read the share off the table when you tune one.
- The 1-D, 2-D, 3-D and 4-D forms have different spreads. Switching a pattern from `noise(s, t)` to `noise(P)` changes its
  contrast as well as its look; rescale around 0.5 (`0.5 + c * (noise(P) - 0.5)`) to match.
- For a signed noise centred on zero, use `2 * noise(P) - 1`. It is not guaranteed to reach −1 or 1.
- Features are about one unit across. Multiply the argument by a frequency to make them smaller, and keep the frequency
  below the shading rate's resolution, or the pattern aliases (see [Application Note #25](/references/pixars-renderman/application-notes/an-25/)).
- Use `cellnoise()` when you need one repeatable random number per region; it is uniform, unlike `noise()`.

Two limits of the current code show in the tests above. `cellnoise()` turns a negative argument into an unsigned integer
directly, which C++ leaves undefined; on the build measured here every negative coordinate falls in the same cell (compare
the two 1-D rows; GitHub #254). `pnoise()` wraps negative lattice indices with a remainder that keeps their sign, so its period holds only
where all coordinates are positive (compare the two period rows; GitHub #255). Offset the argument into positive space to avoid both.
{.warn}

## Measuring it yourself

The measurement is an ordinary surface shader that loops over sample positions with uniform variables only, so it runs once
per shading grid, and prints its results with `printf()`. The scene shades a single point, so the report appears once.
Compile and render it with the interpreter (the `.rslo` format):

```
oshader noisestats.sl
orender noisestats.rib
```

The scene, `noisestats.rib`:

```
Option "searchpath" "string shader" [".:&"]
Format 8 8 1
PixelSamples 1 1
Display "noisestats.tif" "file" "rgb"
Projection "perspective" "fov" 30
WorldBegin
  Surface "noisestats" "float samples" [200000] "float extent" [100]
  Points "P" [0 0 5] "constantwidth" [1]
WorldEnd
```

Each function prints two lines, one with `min`, `max`, `mean` and `stddev` and one with the ten shares of the histogram;
three more lines give the periodicity tests. Change `samples` and `extent` to test other ranges, or add a branch to the
shader's chain of `if` statements to measure another function.

The cost of a noise call is not measured here. Timing two renders of the measurement scene with different `samples`
gives the time per call on your machine.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-13" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-13" "RISpec 3.3 draft" >}}
