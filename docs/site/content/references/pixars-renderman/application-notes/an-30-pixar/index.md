---
title: "Application Note #30 — Interpreting Frame Statistics"
draft: true
sidebar: references
weight: 30
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

**PhotoRealistic RenderMan\
Application Note \#30**

\

September, 1999

### Introduction

Starting from *PhotoRealistic RenderMan 3.8*, it is possible to gather statistics about the renderer, and with the 3.9 release this output has been expanded. This Application Note describes how to interpret these statistics.

### Enabling Statistics Output

The printing of statistics at the end of the frame is controlled by the "statistics" Option:

` Option "statistics" "endofframe" [level] `

When enabled, statistics output will be printed after the frame has completed rendering; they will also be printed if the render is aborted mid-frame with a SIGHUP, which can be useful when analyzing memory usage. The value of `level` determines how verbose the statistics are. At level 0, nothing is printed. At level 1, information about resource usage and memory footprint is printed. At level 2, detailed statistics about geometric primitives, grids, micropolygons, and visible points are added. At level 3, statistics about the texturing system are added.

### Level 1 Statistics

#### Resource Usage Summary

The output of level 1 statistics begins with a resource usage summary:

> \
> Rendering at 640x480 pixels, 3x3 samples\
>         "test.tif" (mode = rgba, type = tiff)\
>        Memory:        48.87 MB\
>        Current mem:   42.66 MB (36.71 sbrk + 5.95 mmap)\
>        Real time:     06:14\
>        User time:     05:04\
>        Sys time:      00:06\
>        Max resident mem: 52.40 MB\
>        Page faults: 0,  Page reclaims: 63\

*Memory*:  
The maximum amount of memory allocated on the heap over the lifetime of the render. Note that this does not include stack memory or the code and data segments, so the renderer will typically need more memory than this to operate effectively.

*Current mem*:  
The amount of memory allocated on the heap at the time the statistics were generated.

*Real time*:  
The amount of "wall clock" time elapsed since the beginning of the frame render.

*User time*:  
The amount of time spent executing user instructions on behalf of the renderer.

*Sys time*:  
The total amount of time spent in the operating system kernel executing instructions on behalf of the renderer. The sum of this time and the user time is a good indication of the total CPU time.

*Max resident mem*:  
The maximum resident set size used by the renderer, measured in kilobytes. Basically, this is the maximum amount of physical memory which the operating system sets aside for the renderer.

*Page faults*:  
The number of "hard" page faults - the number of times that a page of virtual memory in use by the renderer had to be swapped out to disk.

*Page reclaims*:  
The number of page faults serviced without any I/O activity (i.e. having to swap to disk); here I/O activity is avoided by "reclaiming" a page frame from the list of pages awaiting reallocation.

This resource usage summary is useful for timing renders as well as monitoring memory usage. For example, when the system memory is low the operating system may undergo excessive virtual memory paging ("thrashing"). This is something that should be avoided, as shown by the wall clock time in the summary below generated for the same scene above, rendered in a low memory situation. Note the number of page faults, and compare the maximum resident memory with the memory allocated by the renderer.

> \
>        Memory:        50.41 MB\
>        Current mem:   44.05 MB (38.10 sbrk + 5.95 mmap)\
>        Real time:     40:04\
>        User time:     13:45\
>        Sys time:      00:29\
>        Max resident mem: 35.94 MB\
>        Page faults: 24609,  Page reclaims: 47207\

#### Memory Breakdown

The memory breakdown table, added in PRMan 3.9, gives detailed information on the current and peak amount of memory allocated on the heap by different aspects of the renderer:

> \
> Memory breakdown:    Current MB      Peak MB\
>   Parsing:             0.52 ( 1.2%)     0.52\
>   GPrim:               0.00 ( 0.0%)     0.27\
>   Trim:                0.00 ( 0.0%)     0.11\
>   Vertex vectors:      0.00 ( 0.0%)     1.26\
>   Grids:               0.00 ( 0.0%)     0.04\
>   Stitch gprims:       0.00 ( 0.0%)     0.02\
>   Stitch edges:        0.00 ( 0.0%)     0.06\
>   Stitch edata:        0.00 ( 0.0%)     0.08\
>   Shader:             13.32 (31.2%)    15.73\
>   Texture:            21.62 (50.7%)    21.62\
>   Micropolygons:       7.34 (17.2%)     7.34\
>   Visible points:      0.28 ( 0.7%)     0.28\
>   Free memory:         4.51 (10.6%)\
>   Unaccounted:         0.00 ( 0.0%)\
>   Total:              42.66\
>     

*Parsing*:  
Memory needed by the RIB parser. This includes memory needed to maintain a stack as well as to store parameter lists.

*GPrim*:  
Memory allocated to store geometric primitive information, exclusive of vertex variable information.

*Trim*:  
Memory allocated for trimming information.

*Vertex vectors*:  
Memory for vertex vectors, which store vertex variables (including P and user-defined variables) associated with primitives.

*Grids*:  
Memory allocated for grids (two-dimensional arrays of micropolygons which are shaded in parallel).

*Stitch*:  
Memory allocated for stitching (used for crack elimination in single primitives).

*Shader*:  
Memory associated with the shading system.

*Texture*:  
Memory associated with the texture system. Most of this is reserved for caching textures read from disk. The maximum amount of memory in the cache can be controlled by setting the `"texturememory"` limit; for example, in this particular scene, it was set with the following RIB statement:

\
    Option "limits" "texturememory" \[20480\]\

See Section 4.1.5 of the User Manual for more details.

*Micropolygons*:  
Memory needed for allocating micropolygons.

*Visible points*:  
Memory associated with each subpixel zubffer sample. This includes color, opacity, and depth information about the micropolygons overlapping the sample, sorted by depth; these are composited together to compute the final color of the pixel.

*Free memory*:  
This usually indicates allocated memory which was formerly in use by the renderer, and has now been freed.

*Unaccounted*:  
Miscellaneous allocated memory which is not accounted for in one of the above categories.

The memory breakdown is useful when tweaking the various knobs in the renderer in order to trade off memory against speed against quality. Lowering the shading rate will improve quality at the expense of more micropolygons (and more memory needed to store them). Raising the bucket and grid sizes directly increases memory usage, but increases the renderer's efficiency, up to a point. Here is the memory breakdown for the same scene as above, but rendered with larger grid and bucket sizes; note the increased memory usage in several categories, which paid off with a slightly faster render time.

> \
> Memory breakdown:    Current MB      Peak MB\
>   Parsing:             0.52 ( 0.9%)     0.52\
>   GPrim:               0.00 ( 0.0%)     0.25\
>   Trim:                0.00 ( 0.0%)     0.11\
>   Vertex vectors:      0.00 ( 0.0%)     1.32\
>   Grids:               0.00 ( 0.0%)     0.07\
>   Stitch gprims:       0.00 ( 0.0%)     0.02\
>   Stitch edges:        0.00 ( 0.0%)     0.05\
>   Stitch edata:        0.00 ( 0.0%)     0.11\
>   Shader:             18.76 (33.7%)    21.15\
>   Texture:            21.62 (38.8%)    21.62\
>   Micropolygons:       9.16 (16.5%)     9.16\
>   Visible points:      8.21 (14.8%)     8.21\
>   Free memory:         5.10 ( 9.2%)\
>   Unaccounted:         0.00 ( 0.0%)\
>   Total:              55.66\

[Appnote \#3](../an-03-pixar/) provides more information on these tradeoffs.

### Level 2 Statistics

The level 2 statistics are very detailed, and are generally less useful than the level 1 statistics. In general, this information is probably only useful to Pixar engineers debugging renderer internals.

Most of these fields are self explanatory; explanations for some of the more obscure sections follow the example output.

> \
> Geometry:\
>   Gprims: created 7933, currently 0, peak 1257 (278K)\
>   [Trim curves](#trimcurve): created 1366, currently 0, peak 889 (108K)\
>   [Trim data](#trimdata): created 878K, currently 0K, peak 67K\
>   NURBS: 0 failed flat tests due to uniform variables.\
>          531 failed flat tests due to repeated knots.\
>          314 sick derivatives fixed.\
>          15 entire grids trimmed.\
>          184 grids backface culled.\
>   [Frustum box check](#frustum): 3009 calls, 314 culled, 320 inside\
>   Vertex vectors: created 9281, currently 0K, peak 1293K\
>   Light lists: created 14, currently 0, peak 13 (1K)\
>   Lights per light list: average 6.3, peak 9\
> Crack elimination:\
>   Gprims: created 7933, currently 0, peak 1257 (24K)\
>   Edges: created 19227, currently 0, peak 2963 (57K)\
>   Edge data: created 3229K, currently 0K, peak 86K\
> Rendering:\
>   [Gprims: 21639 processed, 10638 pushed forward](#gprim_forward)\
>   --------------------------------------------------------------------\
>   [Gprim Fates](#gprim_fate):         Total  Eye   Frust  Back   Hidden  Split  Diced\
>                               Split Culled Facing\
>   --------------------------------------------------------------------\
>   Initial model:         121   2.5%   7.4%         19.8%  70.2%       \
>    (after splits)      12677   0.3%   2.5%   3.7%   6.4%  47.3%  39.4%\
>   In procedurals:          3                               100%       \
>    (after splits)       2247          4.8%          0.5%  49.9%  44.8%\
>   All gprims:          14924   0.3%   2.8%   3.1%   5.5%  47.7%  40.2%\
>   --------------------------------------------------------------------\
>   Diced grids: 4985 total, 152.2 average points/grid\
>                0 extreme displacements succeeded, 0 rejected\
> Histogram of the number of points in each diced grid:\
> +------+------+------+------+------+------+------+------+\
> \|\<=  4 \|\<=  8 \|\<= 16 \|\<= 32 \|\<= 64 \|\<=128 \|\<=256 \| \>256 \|\
> +------+------+------+------+------+------+------+------+\
> \|  0.0%\|  0.5%\|  6.9%\| 10.9%\|  8.6%\|  6.1%\| 57.5%\|  9.4%\|\
> +------+------+------+------+------+------+------+------+\
> Shading:  758864 points, 4985 grids\
>   Memory per grid: average 743.9k, max 5985.1k\
>   Points per grid: average 152.2, min 6, max 289\
>   Shader instances (sices): reused 106, created 88, total 194\
>   Vertex instances (GSBs): reused 0, created 103 (+ one per sice)\
>   Executable instances (instances): reused 40949, created 107\
> Shader storage (proc -1):\
>   [def storage](#shader_def): created 33, currently 33, peak 33 (7647K)\
>   sice storage: created 88, currently 1, peak 60 (1K)\
>   GSB storage: created 297, currently 1, peak 143 (16K)\
>   arg storage: created 674, currently 67, peak 329 (459K)\
>   tag storage: created 330, currently 34, peak 172 (3K)\
>   instance storage: created 107, currently 0, peak 55 (2443K)\
>   [BOP storage](#shader_bop): created 28717K, currently 5994K, peak 5994K\
> Texture filter width histogram (max of s and t widths):\
> +-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+\
> \|   1 \|   2 \|   3 \|   4 \|   5 \|   6 \|   7 \|   8 \|   9 \|  10 \|  11 \|\>=12 \|\
> +-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+\
> \| 0.0%\|73.3%\|10.4%\| 4.1%\| 2.8%\| 3.2%\| 1.8%\| 0.8%\| 0.6%\| 0.5%\| 0.4%\| 2.2%\|\
> +-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+-----+\
> \
>     

*<span id="trimcurve">Trim curves</span>*:\
*<span id="trimdata">Trim data</span>*:  
Trim curves store the trim definition as defined with `RiTrimCurve` at parsing time. Trim data is generated at render time to determine which micropolygons are will be affected by trim curves.

*<span id="frustum">Frustum box check</span>*:  
Geometric primitives undergo checks against the viewing frustum. Ones that lie completely outside the frustum are culled, while ones that are completely inside the frustum can be optimized against further checks.

*<span id="gprim_forward">Gprims processed and pushed forward</span>*:  
In PRMan, geometric primitives are placed in a list attached to the first bucket where it will matter, based on which buckets its bounding box overlaps. The "Gprims processed" number indicates the number of times a geometric primitive is taken out of a bucket list. If the primitive which is taken out of the list for a bucket can be determined to be invisible in that bucket, it is "pushed forward" to a future bucket for future processing; the pushed forward count indicates the number of times this occurs.

*<span id="gprim_fate">Gprim Fates</span>*:  
This table summarizes what happens to geometric primitives created either in the initial model (created by a direct call to a function such as `RiPatchMesh`) or generated by a procedure (`RiProcedural`). The first line indicates what happens to these primitives before bucketing and splitting, while the "after splits" line indicates what happens to primitives created by splitting other primitives. Primitives can end up being removed because of eye splitting (behind the camera), frustum culling (outside the viewing frustum), being hidden by other primitives, or because they're backfacing. If they pass these tests, after bucketing they can be split further, or diced into micropolygons.

*<span id="shader_def">Shader (def, sice, gsb, arg, tag, instance) storage</span>*:  
These categories refer to storage needed for the internal data structures of the shader system.

*<span id="shader_bop">Shader BOP storage</span>*:  
This refers to the memory allocated to hold all the variables and temporary registers for the shaders' run-time execution. The size is proportional to both the complexity of the shaders used, as well as the size of the largest grid.

### Level 3 Statistics

Level 3 statistics add a detailed breakdown of the texture system as well as extra information about the hider.

#### Texture Statistics

PRMan uses a very efficient texturing system which brings in texture data from disk only when necessary. Texture data is brought in as tiles which are stored in a cache, and organized to optimize cache hit rates. Detailed information about the operation of the cache is printed in a table similar to the following:

> \
> Texture 0: texture0.tx\
> Texture 1: texture1.tx\
> Texture 2: texture2.tx\
> ...\
> CPU TFILE CH     REFS    WIDE   SAME SEARCH  PROBE  FAULTS    RATE TILES PEAK\
>  -1 \[   0 0\]   195959       0   89.1  10.93   1.02      48   0.024  13.7   26\
>  -1 \[   0 1\]   195959       0   89.1  10.93   1.02      48   0.024  13.7   26\
>  -1 \[   0 2\]   195959       0   89.1  10.93   1.02      48   0.024  13.7   26\
>  -1 \[   0 3\]   195959       0   89.1  10.93   1.02      48   0.024  13.7   26\
>  -1 \[   1 0\]     4299K      0   78.4  21.56   1.01    1273   0.029 259.6  376\
>  -1 \[   2 0\]     4574K      0   83.3  16.74   1.01     452   0.010 100.3  167\
>  -1 \[   3 0\]     8994K      0   78.8  21.19   1.00    1411   0.015 322.3  465\
>  -1 \[   4 0\]     4808K      0   78.5  21.52   1.00    1182   0.024 249.7  376\
>  -1 \[   5 0\]     2155K      0   94.0   6.01   1.04    1460   0.066 283.7  399\
>  -1 \[   6 0\]     4018K      0   83.6  16.43   1.01     414   0.010  93.1  145\
>  -1 \[   7 0\]    35034       0   70.5  29.48   1.23     390   1.113 110.0  168\
>  -1 \[   8 3\]    21559    1248   75.9  24.09   1.12     105   0.487  25.8   47\
> ...\
> Grand Total:    83740K 199853   80.3  19.74   1.02   24844   0.029 178.0  913\
> \
>     

*CPU*:  
The processor ID. Only relevant in multiprocessor versions of the renderer (which at the moment do not exist).

*TFILE*:  
The ID of the texture file. The filename associated with the ID is printed before the table.

*CH*:  
The channel of the texture file.

*REFS*:  
The number of texture accesses made.

*WIDE*:  
The number of texture accesses made where the `s` or `t` width was "large".

*SAME*:  
The percentage of all pixel accesses which were found in the "current" (most recently accessed) texture tile.

*SEARCH*:  
The percentage of pixels which were not found in the currently loaded texture tile, thus requiring going to the cache. (Note: SAME + SEARCH = 100%).

*PROBE*:  
The average number of hash probes needed to find a texture tile in the cache, per search.

*FAULTS*:  
The number of cache faults (the needed texture tile was not in the cache during a pixel access).

*RATE*:  
The percentage of all pixel access that result in a cache fault.

*TILES*:  
The average number of tiles used by this texture channel (the average number of tiles in memory when a cache fault occurs).

*PEAK*:  
The maximum number of tiles in memory for this texture channel.

#### Hider Statistics

> \
> \
> Hiding:\
>   Occlusion culling: 806 gprims, 10708 mps, 6904739 vps\
>   Micropolygons:\
>     505126 created (667118 base + 223 chopped - 162215 culled)\
>     Culled: 81636 frustum, 77756 backface, 2823 trim\
>     0 current (0 KB), 48909 peak (6674 KB)\
>     55360 allocated (7518 KB), 55360 free\
>     Trims: keep 6033, cull 2823, trim 740\
>     [Pushes](#mp_push): 88419 forward (17.50%), 48986 down (9.70%)\
>             245980 far down (48.70%) (current 4164080 KB, peak 0 KB)\
>     [Hittest success rate](#mp_hittest): 47.57% (8271590 of 17387889 samples)\
>    Trimmed Mps: 1110 hits, 545 misses\
>   Visible points:\
>     8271590 created\
>     0 current, 5565 peak, 5632 allocated (286 KB), 5632 free\
>     166779 opacity culled (2.04%)\
> [Depth complexity histogram](#depth_histogram):\
> +------+------+------+------+------+------+------+------+------+------+\
> \|\<=  1 \|    2 \|    3 \|    4 \|    5 \|    6 \|    7 \|    8 \|    9 \| \>  9 \|\
> +------+------+------+------+------+------+------+------+------+------+\
> \| 98.1%\|  1.7%\|  0.2%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|\
> +------+------+------+------+------+------+------+------+------+------+\
> [Visible point list insertion histogram](#insert_histogram):\
> +------+------+------+------+------+------+------+------+------+------+\
> \| 98.0%\|  2.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|\
> +------+------+------+------+------+------+------+------+------+------+\
> [Visible point list depth histogram](#vispoint_histogram):\
> +------+------+------+------+------+------+------+------+------+------+\
> \|\<=  1 \|    2 \|    3 \|    4 \|    5 \|    6 \|    7 \|    8 \|    9 \| \>  9 \|\
> +------+------+------+------+------+------+------+------+------+------+\
> \|100.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|  0.0%\|\
> +------+------+------+------+------+------+------+------+------+------+\

*<span id="mp_push">Micropolygon pushes</span>*:  
After primitives are diced and shaded, micropolygons are sometimes generated which do not belong in the current bucket; this can happen due to displacement or large motion blur. These are kept around and "pushed" to the appropriate bucket in order to prevent the micropolygons from being reshaded. Pushing "forward" means the micropolygon is stored in buckets on the right, while pushing "down" moves the MP to a bucket immediately below. Pushing "far down" means that the micropolygon was pushed down more than one row.

An excessive amount of micropolygon pushing can eat up a lot of memory. In the case of displacement, this can be alleviated by reducing excessively large displacement bounds which causes the geometry to be diced far too soon. Alternatively, the "extremedisplacement" option (see Section 4.16 of the User Manual) can be used to save memory, albeit at the time expense of running the shader twice per primitive.

*<span id="mp_hittest">Hittest success rate</span>*:  
After micropolygons are shaded, they are tested against pixel subsamples to determine visible point information. "Trimmed Mps" count the number of micropolygons tested and culled against trim curves.

*<span id="depth_histogram">Depth complexity histogram</span>*:  
A visible point stores color, opacity, and depth information about micropolygons which overlap a single subpixel sample. Usually these lists are small (1 or so) after backface culling, although if there is transparency in the scene, the lists can be larger. The number of micropolygons per visible point is graphed in the histogram, before opacity culling takes place.

*<span id="depth_histogram">Depth complexity histogram</span>*:  
A visible point stores color, opacity, and depth information calculated from a sampled point on a micropolygon. Each subpixel sample keeps track of a list of visible points, since a subpixel sample can overlap multiple micropolygons. Usually these lists are small (1 or so) after backface culling, although if there is transparency in the scene, the lists can be larger - these visible points will need to be composited together for the final subpixel value. The number of visible points per subpixel sample is graphed in the histogram, before opacity culling takes place.

*<span id="insertion_histogram">Visible point list insertion histogram</span>*:  
After backface culling, visible point lists need to be sorted in depth before opacity culling can take place. This histogram measures the number of out-of-order visible points per subpixel sample which need to be placed back in the correct sorted order.

*<span id="vispoint_histogram">Visible point list depth histogram</span>*:  
This histogram graphs the number of visible points per subpixel sample, after opacity culling has taken place.

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 1999 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.\
Pixar Animation Studios, 1001 West Cutting Blvd., Richmond, CA 94804\
\(510\) 236-4000 (voice) (510) 236-0388 (fax)

{{< pixar-permission >}}
