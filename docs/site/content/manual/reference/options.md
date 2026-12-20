---
title: "Options"
---

openRender-specific options set with `Option`. Hider options may also be given on the `Hider` statement, for example `Hider "photon" "int emit" [3000]`.

## Search paths

A search path is a `:`-separated list of directories, searched in order. `%VAR%` inserts an environment variable and `@` (or `&`) inserts the previous value of the same path.

| Option | Searched for |
|---|---|
| `Option "searchpath" "string archive" [...]` | RIB archives (`ReadArchive`) |
| `Option "searchpath" "string procedural" [...]` | DSO shadeops and procedural modules |
| `Option "searchpath" "string display" [...]` | display drivers |
| `Option "searchpath" "string texture" [...]` | textures |
| `Option "searchpath" "string shader" [...]` | shaders |
| `Option "searchpath" "string geometry" [...]` | geometry files |
| `Option "searchpath" "string resource" [...]` | sets the shader and texture paths at once |

Each path starts as `.`, then the directories in the matching environment variable (`%SHADERS%`, `%TEXTURES%`, `%RIBS%`, `%DISPLAYS%`, `%PROCEDURALS%`, `%GEOMETRIES%`), then the directory the build installs to.

## Limits

| Option | Default | Meaning |
|---|---|---|
| `"limits" "int bucketsize[2]"` | 32 32 | bucket size in pixels |
| `"limits" "int gridsize"` | 256 | maximum number of points shaded at once; larger is faster and uses more memory |
| `"limits" "int inheritattributes"` | 0 | 1: instanced objects keep the attributes they had when defined |
| `"limits" "int texturememory"` | 20000 | texture cache budget, in kilobytes |
| `"limits" "int brickmemory"` | 10000 | 3D texture (brick map) memory, in kilobytes |
| `"limits" "int geocachememory"` | 31457 | memory for the tessellations the ray tracer makes of surfaces, in units of 1000 bytes (0 to 500000); the default is 30720 × 1024 bytes. The budget is shared between the tessellation levels and the threads. |
| `"limits" "int eyesplits"` | 10 | maximum splits of a primitive that spans the eye plane |
| `"limits" "int metabuckets[2]"` | 5 5 | adjacent buckets sent together to a network server |
| `"limits" "int threadstride"` | 3 | buckets handed to a thread at a time |
| `"limits" "int numthreads"` | the number of CPUs | number of render threads (1 to 32) |
| `"limits" "color othreshold"` | 0.996 0.996 0.996 | opacity at which a stack of transparent samples counts as opaque, so samples behind it are culled |
| `"limits" "color zthreshold"` | 0.996 0.996 0.996 | opacity a stack of samples must reach before its depth is recorded in a depth (`"z"`) output |

## Hider

| Option | Default | Meaning |
|---|---|---|
| `"hider" "float jitter"` | 0.99 | amount of stochastic jitter; 0 means none |
| `"hider" "int emit"` | 10000 | photons cast for each light source (photon hider) |
| `"hider" "string depthfilter"` | "min" | depth filter for shadow maps: `"min"`, `"max"`, `"average"` or `"midpoint"`; `"midpoint"` gives bias-free shadow maps |
| `"hider" "int samplespectrum"` | 0 | 1: the photon hider samples the colour spectrum, so refraction varies with wavelength (see `Attribute "photon" "iorrange"`) |
| `"hider" "int samplemotion"` | 1 | 0: no motion blur is computed, but `dPdtime` is still available |
| `"hider" "string filter"` | "precomputed" | how the pixel filter is applied: `"precomputed"` weights the samples with a filter table made once for the sample grid; `"continuous"` evaluates the filter at each sample's exact position and normalises per pixel. `Option "pixelfilter" "mode" ["continuous"]` sets the same thing (write `"mode"` without a type there). Any other value warns and uses `"precomputed"`. |

## Pixel filter

`PixelFilter` (the statement, not an `Option`) defaults to `"gaussian" 2 2`, as RISpec 3.2 says; a scene that wants the earlier look says `PixelFilter "catmull-rom" 2 2`. `"hider" "string filter"` above chooses how the chosen filter is applied.

## Statistics

| Option | Default | Meaning |
|---|---|---|
| `"statistics" "int endofframe"` | 0 | 0: none; 1: memory and time; 2: also renderer statistics; 3: also texture statistics |
| `"statistics" "int progress"` | 0 | 1: print the percentage of buckets done (of photons emitted, for the photon hider) while rendering. `orender -p` sets it. |

## Other

| Option | Default | Meaning |
|---|---|---|
| `"trace" "int maxdepth"` | 5 | maximum ray recursion depth |
| `"shutter" "float offset"` | 0 | added to the `Shutter` times and to the `MotionBegin` times; it applies to the statements that follow it, so set it before `Shutter` |
| `"rib" "string compression"` | "none" | `"gzip"` or `"none"`, set before `RiBegin`: compresses RIB output. Gzipped RIB is read directly. |

`offset` is not a pre-declared name, so write it with its type: `Option "shutter" "float offset" [1]`.

## Blobby options

| Option | Default | Meaning |
|---|---|---|
| `"blobby" "string opcodeorder"` | "rispec" | which of the blobby combining opcodes 4 and 5 is subtract and which is divide: `"rispec"` (4 subtract, 5 divide) or `"appnote"` (4 divide, 5 subtract) |

```
Option "blobby" "string opcodeorder" [ "rispec" ]     # default
Option "blobby" "string opcodeorder" [ "appnote" ]
```

The RenderMan Interface Specification 3.2 and PRMan Application Note #31 give blobby combining opcodes 4 and 5 (subtract and divide) in opposite orders. This option chooses which order the renderer uses. `"rispec"`, the default, reads 4 as subtract and 5 as divide; `"appnote"` reads them the other way round. Use `"appnote"` only for RIB written from the note's table.

The option is scene-wide. The order is read once when each `Blobby` is built, not for every point evaluated. Any other value is reported and sets `"rispec"`, even after an earlier `"appnote"`.

See [Blobbies](/manual/reference/blobby-implicit-surfaces) for the primitive itself.

## Sampling options

```
Option "sampling" "sampler" [ "sobol" ]          # default
Option "sampling" "sampler" [ "pmj02" ]
Option "sampling" "sampler" [ "independent" ]
Option "sampling" "seed" [ 0 ]                       # default
```

The sampler supplies every random number of a render: the camera samples (position in the pixel, time, lens position) and the draws of the stochastic shading calls, such as `random()`, `trace()`, `transmission()`, `occlusion()`, texture filtering, area-light and photon samples.

| Sampler | Values |
|---|---|
| `"sobol"` | Owen-scrambled Sobol points (the default) |
| `"pmj02"` | progressive multi-jittered (0,2) points |
| `"independent"` | independent uniform values, not stratified; a baseline to compare the other two against |

Each value is a function of the sample's identity (the pixel and the sample in it, the frame, the object and point being shaded, the call), never of the order in which the samples are taken. Each camera sample of a pixel has its own values, so where a hit is shaded per camera ray (`Option "shadingrate" "string camerahits" ["hits"]`) the noise of `random()`, of the jitter of `trace()` and `gather()`, of area lights and of texture filtering falls as `PixelSamples` grows. Where a grid is shaded (`reyes`, `zbuffer`, `raytrace` with `cells`), the shading noise falls with a smaller `ShadingRate` instead; see [Hiders](/manual/reference/hiders).

`seed` is any integer; a negative value is used modulo 2^32. The same sampler and seed give the same image. Another seed gives a different noise pattern of the same quality.

### Deterministic output

Because each value depends only on the sample's identity, the image does not depend on the number of threads (`-t:n`), the number of processes (`-P:n`) or the order in which buckets are rendered. The dither of an 8-bit output is a hash of the pixel and the channel, so it is the same too. Global illumination follows the same rule: the irradiance cache, the photon map and the files they write are the same at any thread count and from one run to the next.

An unknown sampler name is reported, `Unknown sampler "<name>" (valid: sobol, pmj02, independent); keeping the current sampler`, and otherwise ignored. The sampler stays what it was, so `"pmj02"` followed by an unknown name still renders with `pmj02`. Shaders read both values with `option("sampling:sampler", s)` and `option("sampling:seed", n)`.

## Image I/O options

```
Option "imageio" "backend" [ "legacy" ]   # default
Option "imageio" "backend" [ "oiio" ]
```

`"oiio"` decodes source images and bakes textures through OpenImageIO, in a build configured with `OPENRENDER_ENABLE_OIIO` (see [Building](/development/building#optional-openimageio)). It applies to the `MakeTexture`, `MakeShadow`, `MakeLatLongEnvironment` and `MakeCubeFaceEnvironment` calls that follow, and to the source images the renderer decodes itself. Baked textures are read the same way with either backend.

Write `"backend"` without a type on this option. A `Make*` call can choose for itself with its own `"string imageio"` parameter, which wins over the option:

```
MakeTexture "in.png" "out.tex" "periodic" "periodic" "gaussian" 2 2 "string imageio" [ "oiio" ]
```

The baked texture has the same tags and samples with either backend, with two exceptions that the built-in writer still bakes, with a message: 16-bit textures of 3 or more channels, and other textures of 5 or more channels.

Errors:

- An unknown value is reported, `Unknown image backend "<value>" (expected "legacy" or "oiio")`. On the option the previous value stays; on a `Make*` call the call writes nothing.
- `"oiio"` in a build without OpenImageIO is reported, `OpenImageIO support is not built into this binary`. The option stays `"legacy"`; a `Make*` call that asks for it writes nothing.

`otexmake` takes the same choice on the command line: `otexmake -imageio oiio in.png out.tex`. Writing images through OpenImageIO is the `oiio` display driver, not an option (see [Display drivers](/manual/reference/display-drivers)).
