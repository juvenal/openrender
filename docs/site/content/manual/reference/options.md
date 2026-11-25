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
| `Option "searchpath" "string resource" [...]` | sets the shader and texture paths at once |

## Limits

| Option | Default | Meaning |
|---|---|---|
| `"limits" "int bucketsize[2]"` | 32 32 | bucket size in pixels |
| `"limits" "int gridsize"` |  | maximum number of points shaded at once; larger is faster and uses more memory |
| `"limits" "int inheritattributes"` | 0 | 1: instanced objects keep the attributes they had when defined |
| `"limits" "int texturememory"` | 20000 | texture cache budget, in kilobytes |
| `"limits" "int brickmemory"` | 10000 | 3D texture (brick map) memory, in kilobytes |
| `"limits" "int eyesplits"` | 10 | maximum splits of a primitive that spans the eye plane |
| `"limits" "int metabuckets[2]"` | 5 5 | adjacent buckets sent together to a network server |
| `"limits" "int threadstride"` | 3 | buckets handed to a thread at a time |
| `"limits" "int numthreads"` |  | number of render threads (1 to 32) |
| `"limits" "color othreshold"` | 0.996 0.996 0.996 | opacity at which a stack of transparent samples counts as opaque, so samples behind it are culled |

## Hider

| Option | Default | Meaning |
|---|---|---|
| `"hider" "float jitter"` |  | amount of stochastic jitter; 0 means none |
| `"hider" "int emit"` |  | photons cast for each light source (photon hider) |
| `"hider" "string depthfilter"` |  | depth filter for shadow maps: `"min"`, `"max"`, `"average"` or `"midpoint"`; `"midpoint"` gives bias-free shadow maps |
| `"hider" "int samplespectrum"` | 0 | 1: the photon hider samples the colour spectrum, so refraction varies with wavelength (see `Attribute "photon" "iorrange"`) |
| `"hider" "int samplemotion"` | 1 | 0: no motion blur is computed, but `dPdtime` is still available |

## Other

| Option | Default | Meaning |
|---|---|---|
| `"trace" "int maxdepth"` | 5 | maximum ray recursion depth |
| `"statistics" "int endofframe"` | 0 | 0: none; 1: memory and time; 2: also renderer statistics; 3: also texture statistics |
| `"rib" "string compression"` |  | `"gzip"` or `"none"`, set before `RiBegin`: compresses RIB output. Gzipped RIB is read directly. |
