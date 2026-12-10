---
title: "Application Note #30 — Interpreting Frame Statistics"
weight: 30
sidebar: references
---

openRender can print a report at the end of each frame: how long the frame took, how much memory is in use, and what the renderer has done, such as grids diced and shaded, rays traced, texture cache traffic. The report is a different one from PhotoRealistic RenderMan's, so this page lists what openRender prints and how to get it.

## Turning the report on

In the scene:

```
Option "statistics" "endofframe" [2]
```

or on the command line, `orender -t`, which sets level 3. The level runs from 0 (no report, the default) to 3; any other value is an error and leaves the level unchanged. See [Statistics](/manual/reference/options#statistics) on the Options page.

The report is printed as information messages, and `orender` prints information messages only at log level 3 or 4. Add `-x 3`: `orender -x 3 -t scene.rib`. Without it, `-t` and the option are accepted and nothing is printed (GitHub #266). `-q`, which hides every message, hides the report too.
{.warn}

The report goes to standard output, at the end of each frame.

On macOS and Linux, a running `orender` also prints a full level 3 report, with the counts so far, when it receives `SIGHUP`, or `SIGINFO` where the system has it (Ctrl-T in a macOS terminal). The log level rule above applies to it as well.

## Frame and session counts

The counters are set to zero once, when the renderer starts (`RiBegin`), not at each frame. In a RIB file with several frames, the rasterizer, blobby, ray, texture, shader, global illumination, 3D texture and tessellation figures therefore add up over all the frames rendered so far. Only the frame `Time` line and the `CSG` section start again at each frame. The memory lines and the object counts are the current values.

## Level 1

| Line | Meaning |
|---|---|
| `Zone memory` | Memory the renderer holds in its arenas now, and the most it held. |
| `Time` (under `Renderer current`) | Wall-clock seconds since the renderer started. |
| `Network` | Kilobytes received and sent, in network rendering. |
| `Time` (under `End of frame stats`) | Processor seconds the frame took, as the C `clock()` counts them: the time of every thread added up. |
| `Xform`, `Attributes`, `Gprim`, `Options` | How many of each object are alive. |
| `Textures` | Memory and count of loaded textures. |
| `Zone Peak` | The most arena memory held. |

## Level 2

Level 2 adds:

| Section | Lines |
|---|---|
| `Rasterizer` | `Grid Culling`: the share of grids created that were never shaded. `Vertex/Grid`: average grid size. `Overdraw`: grids rendered per grid created. `Surfaces`: the most surfaces alive at once. `U splits`, `V splits`, `UV splits`: how patches were split before dicing. |
| `Blobby` | Printed when the frame has blobbies: primitives, fields, field evaluations, lattice cells visited, cells on the surface, triangles, and two ratios that show whether the extraction followed the surface. |
| `CSG` | Printed when the frame has a solid: see [Solid modelling (CSG)](/manual/reference/solid-csg-operations). |
| `Raytracer` | Rays traced: in total, for reflection, transmission, `gather()`, indirect diffuse, occlusion, and photons. |

The grid lines are printed only when the frame created grids, the split lines only when patches were split.

## Level 3

Level 3 adds:

| Section | Lines |
|---|---|
| `Textures` | The most textures and environments loaded at once, peak texture memory, cache misses and the average data read per miss. |
| `Shader` | Average points sampled and shaded per shading call. |
| `Global Illumination` | Samples and rays of `indirectdiffuse()` and `occlusion()`, photon map lookups. |
| `3D Textures` | Brick map peak memory, lookups, cache hits, bricks paged in and out. |
| `Tessellation Cache` | Peak and current memory, hits, misses, overhead. |

## The log file

`Option "statistics" "string filelog" ["render.log"]` names a file that the renderer's log messages are appended to. Without it, those messages are not printed anywhere. The file does not receive the statistics report, which always goes to the message output.

## Compatibility

`Option "statistics" "endofframe"` is one of the typical implementation-specific options RISpec 3.2 lists: a nonzero value prints statistics when the frame is finished. What is printed is left to the renderer. The report above is openRender's own, and its content does not match PhotoRealistic RenderMan's report section for section. The `"filelog"` option and the signal handlers are openRender's own.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-30" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-30" "RISpec 3.3 draft" >}}
