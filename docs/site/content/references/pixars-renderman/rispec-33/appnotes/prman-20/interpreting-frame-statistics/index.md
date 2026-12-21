---
title: "Interpreting Frame Statistics"
draft: true
sidebar: references
weight: 38
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

*Pixar Animation Studios, “Interpreting Frame Statistics”. RenderMan 20 documentation (PRMan 20.12 set), as archived on the Bournemouth University mirror, <https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/interpretingFrameStatistics.html>, retrieved 21 December 2026.*

---

*March 2006 (Revised September 2012)*

- [Introduction](#introduction)
- [Enabling Statistics Output](#enabling-statistics-output)
- [Plain-Text Statistics Summary](#plain-text-statistics-summary)
- [XML Statistics](#xml-statistics)
  - [Timing Summary](#timing-summary)
  - [Memory Summary](#memory-summary)
  - [Geometry Statistics](#geometry-statistics)
  - [REYES Rendering Statistics](#reyes-rendering-statistics)
  - [Hider Statistics](#hider-statistics)
  - [Shading Statistics](#shading-statistics)
    - [All Shading/REYES Shading/Ray-hit Shading](#all-shading-reyes-shading-ray-hit-shading)
  - [Per-shader Statistics](#per-shader-statistics)
  - [Ray Accelerator Statistics](#ray-accelerator-statistics)
  - [Ray Geometry Statistics](#ray-geometry-statistics)
  - [Unusual Displacements](#unusual-displacements)
  - [Texture Statistics](#texture-statistics)
    - [Texture Cache](#texture-cache)
    - [Texture Filtering](#texture-filtering)
    - [Environment Filtering](#environment-filtering)
    - [Shadow Filtering](#shadow-filtering)
    - [Soft Shadow Filtering](#soft-shadow-filtering)
    - [Deep Shadow Cache](#deep-shadow-cache)
    - [Deep Shadow Filtering](#deep-shadow-filtering)
    - [Ptexture Cache](#ptexture-cache)
    - [Ptexture Filtering](#ptexture-filtering)
  - [Brickmap Statistics](#brickmap-statistics)
  - [System Statistics](#system-statistics)
  - [Options](#options)
    - [General Information](#general-information)
    - [Display Settings](#display-settings)

### Introduction {#introduction}

It has been possible to gather statistics about the renderer since PRMan 3.8. In subsequent releases this output has been expanded and improved. This Application Note describes how to interpret these statistics.

Users should also consult the [Extensible Stats Diagnostics](/references/pixars-renderman/rispec-33/appnotes/prman-20/extensible-stats-diagnostics/) application note for additional information.

------------------------------------------------------------------------

### Enabling Statistics Output {#enabling-statistics-output}

Control over the printing of statistics is described elsewhere (see [Using XML Frame Statistics](/references/pixars-renderman/rispec-33/appnotes/prman-20/xmlstats/)). In brief, the printing of statistics at the end of the frame is controlled by the "statistics" Option:

```
Option "statistics" "endofframe" [1] "filename" ["stats.txt"] "xmlfilename" ["stats.xml"]
```

------------------------------------------------------------------------

### Plain-Text Statistics Summary {#plain-text-statistics-summary}

The plain-text output of `Option "statistics" "filename"` summarizes renderer version information, image format information, and overall resource usage (time and memory).

```
Pixar PhotoRealistic RenderMan 17.0
copyright (c) 1988-2012 Pixar.
linked Thu Oct 11 00:29:44 2012 PDT @1118139
build osxLion_x86-64_xcode43icc121_external_release

Rendered on Mon Oct 15 11:44:00 PDT 2012
Rendering at 640x360 pixels, 3x3 samples
        "renderman/goldenDragon/images/goldenDragon" (mode = rgba, type = it)
       Memory:        604.94 MB
       Max resident mem: 604.94 MB
       Page faults: 327, Page reclaims: 273755, Swaps: 0

       Real time:     00:40
       User time:     03:23
       Sys time:      00:04
```

**Memory**:\
The maximum amount of memory allocated on the heap over the lifetime of the render. On some platforms, this number may not include stack memory or the code and data segments, so the renderer may need more memory than this to operate effectively.

**Max resident mem**:\
The maximum resident set size used by the renderer, measured in megabytes. Basically, this is the maximum amount of physical memory which the operating system sets aside for the renderer.

**Page faults**:\
The number of "hard" page faults - the number of times that a page of virtual memory in use by the renderer had to be swapped out to disk.

**Page reclaims** (platform dependent):\
The number of page faults serviced without any I/O activity (i.e. having to swap to disk); here I/O activity is avoided by "reclaiming" a page frame from the list of pages awaiting reallocation.

**Real time**:\
The amount of "wall clock" time elapsed since the beginning of the frame render.

**User time**:\
The amount of time spent executing user instructions on behalf of the renderer. Note that in multithreaded renders, the amount of user time is summed over all CPUs, so this number may be more than the real time.

**Sys time**:\
The total amount of time spent in the operating system kernel executing instructions on behalf of the renderer. The sum of this time and the user time is a good indication of the total CPU time (summed over all CPUs).

This resource usage summary is useful for timing renders as well as monitoring memory usage. For example, when the system memory is low the operating system may undergo excessive virtual memory paging ("thrashing"). This is something that should generally be avoided, as shown by the wall clock time in the summary below generated for the same scene above, rendered in a low memory situation. Note the number of page faults, and compare the maximum resident memory with the memory allocated by the renderer.

```
Memory:        604.94 MB
Max resident mem: 604.94 MB
Page faults: 327, Page reclaims: 273755, Swaps: 0
```

------------------------------------------------------------------------

### XML Statistics {#xml-statistics}

#### Timing Summary {#timing-summary}

The timing summary portion of the XML statistics displays information about where the time went in the major subsystems of the renderer. It summarizes on a single page all the timing information collected, and will typically look like the following:

<table>
<tbody>
<tr>
<td><br>
</td>
<td>Elapsed</td>
<td><br>
</td>
<td>User</td>
<td><br>
</td>
<td>System</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total time</span></td>
<td>16:06.2</td>
<td><br>
</td>
<td>27:14.6</td>
<td><br>
</td>
<td>0:34.0</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span><a href="#time-proc">All procedurals</a></span></td>
<td>0:06.1</td>
<td><br>
</td>
<td>0:05.3</td>
<td><br>
</td>
<td>0:00.2</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>./menger.so</span></td>
<td>0:06.1</td>
<td><br>
</td>
<td>0:05.3</td>
<td><br>
</td>
<td>0:00.2</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>All shading</span></td>
<td>52:00.7</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Displacement shading time</span></td>
<td>1:06.9</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Surface shading time</span></td>
<td>48:23.9</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Atmosphere shading time</span></td>
<td>0:00.0</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Light shading time</span></td>
<td>5:18.7</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>REYES shading</span></td>
<td>28:35.9</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Displacement shading time</span></td>
<td>0:26.9</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Surface shading time</span></td>
<td>27:11.9</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Atmosphere shading time</span></td>
<td>0:00.0</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Light shading time</span></td>
<td>1:20.6</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Ray hit shading</span></td>
<td>23:24.8</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Displacement shading time</span></td>
<td>0:40.0</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Surface shading time</span></td>
<td>21:12.0</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Atmosphere shading time</span></td>
<td>0:00.0</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Light shading time</span></td>
<td>3:58.0</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total texture3d() time</span></td>
<td>0:00.0</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick read time</span></td>
<td>0:00.0</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Texture</span></td>
<td>0:37.2</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<a id="time-proc"></a>

**All procedurals**:\
Total time spent executing user procedurals ([RiProcedural](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/geometricPrimitives.html#riprocedural)). This category is followed by time reported on a per-procedural basis.

#### Memory Summary {#memory-summary}

The memory summary gives detailed information on the current and peak amount of memory allocated on the heap by different aspects of the renderer.

<table>
<tbody>
<tr>
<td><br>
</td>
<td>Peak MB</td>
<td><br>
</td>
<td>Current MB</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Ray accelerator memory</span></td>
<td>55.31</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Traceable prim memory</span></td>
<td>41.23</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>GUT caches</span></td>
<td>119.98</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Shaded curve memory</span></td>
<td>0.00</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>GSM memory</span></td>
<td>0.01</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grid memory</span></td>
<td>37.65</td>
<td><br>
</td>
<td>3.22</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>GPrim memory</span></td>
<td>52.81</td>
<td><br>
</td>
<td>-0.01</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Static GOP memory</span></td>
<td>0.96</td>
<td><br>
</td>
<td>0.01</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Dynamic GOP memory</span></td>
<td>20.57</td>
<td><br>
</td>
<td>0.02</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Crack reduction memory</span></td>
<td>2.08</td>
<td><br>
</td>
<td>2.08</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Vertex vector memory</span></td>
<td>24.38</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Vertex vector overhead memory</span></td>
<td>0.72</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Catmull-Clark subdivision memory</span></td>
<td>330.23</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Loop subdivision memory</span></td>
<td>0.00</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Trim curve memory</span></td>
<td>0.00</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Trim data memory</span></td>
<td>0.00</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total shading storage</span></td>
<td>6.82</td>
<td><br>
</td>
<td>6.63</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Shader definition storage</span></td>
<td>0.99</td>
<td><br>
</td>
<td>0.99</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Shader tag storage</span></td>
<td>0.24</td>
<td><br>
</td>
<td>0.12</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Shader argument storage</span></td>
<td>0.59</td>
<td><br>
</td>
<td>0.59</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Shader instance storage</span></td>
<td>0.50</td>
<td><br>
</td>
<td>0.50</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Vertex instance storage</span></td>
<td>0.00</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Executable storage</span></td>
<td>0.38</td>
<td><br>
</td>
<td>0.38</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Local storage</span></td>
<td>4.11</td>
<td><br>
</td>
<td>4.05</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Visible points storage</span></td>
<td>0.71</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>VP shading memory</span></td>
<td>11.33</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick location table memory</span></td>
<td>0.00</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick map octree memory</span></td>
<td>0.00</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Texture cache</span></td>
<td>10.01</td>
<td><br>
</td>
<td>10.01</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Deep shadow cache</span></td>
<td>21.01</td>
<td><br>
</td>
<td>21.01</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Ptexture cache</span></td>
<td>21.01</td>
<td><br>
</td>
<td>21.01</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Arbitrary output variable (AOV) storage</span></td>
<td>0.00</td>
<td><br>
</td>
<td>0.00</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

**Ray accelerator, Traceable prim**:\
Memory needed to maintain acceleration data structures for ray tracing. This memory is generally proportional to the amount of geometry visible to ray tracing.

**GUT caches**:\
Memory devoted to tessellation caches for ray tracing. This memory is a fixed cost per thread, and the amount dedicated to the cache can be controlled with [Option "limits" "int geocachememory"](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#ray-tracing-memory).

**GPrim**:\
Memory allocated to store geometric primitive information, exclusive of vertex variable information and extra subdivision overhead.

**GSM and GOP**:\
Memory allocated to store graphics state information.

**Trim curve and data**:\
Trim curves store the trim definition as defined with `RiTrimCurve` at parsing time. Trim data is generated at render time to determine which micropolygons are will be affected by trim curves.

**Vertex vectors**:\
Memory for vertex vectors, which store vertex variables (including P and user-defined variables) associated with primitives.

**Grids**:\
Memory allocated for grids (two-dimensional arrays of micropolygons which are shaded in parallel).

**Crack reduction memory**:\
Memory allocated for stitching (used for crack elimination in single primitives).

**Catmull-Clark, Loop subdivision memory**:\
Due to the nature of subdivision, the memory requirements of subdivision surfaces are generally higher than that of other primitive types. This category tracks the memory usage over and above that which is normally tracked in the GPrim memory category.

**Texture cache**:\
Memory associated with the texture system. Most of this is reserved for caching textures read from disk. The maximum amount of memory in the cache can be controlled by setting the `"texturememory"` limit; for example, in this particular scene, it was set with `Option "limits" "texturememory" [20480]`. See the [Texture Memory section](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#texture-memory) of the *PRMan Options* documentation for more details.

**Deep shadow cache**:\
Memory associated with the deep shadow system. Most of this is reserved for caching deep shadows read from disk. The maximum amount of memory in the cache can be controlled by setting the `"deepshadowtiles"` limit; See the [Texture Memory section](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#texture-memory) of the *PRMan Options* documentation for more details.

**Ptexture cache**\
Memory associated with the Ptexture system. Ptexture maintains a separate cache from the main texture cache. This is used for caching texture and metadata information for Ptexture files read from disk. The amount of memory can be controlled by setting the `"ptexturememory"` limit; See the [Texture Memory section](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#texture-memory) of the *PRMan Options* documentation for more details.

**Visible points**:\
Memory associated with each subpixel z-buffer sample. This includes color, opacity, and depth information about the micropolygons overlapping the sample, sorted by depth; these are composited together to compute the final color of the pixel. The amount of memory devoted to visible point memory is directly related to the [pixel samples](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#ripixelsamples) setting, the [size of the bucket](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-bucketsize), and the amount of transparent geometry in the scene. The effect of the latter may be mitigated through usage of the [opacity culling option](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-othreshold).

**Micropolygons**:\
Memory needed for allocating micropolygons. This category is especially important to monitor when dealing with issues such as displacement bounds that are too loose. If memory in micropolygons becomes an issue, it may be mitigated through the use of the [micropolygon caching](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#mpcache) option.

The memory breakdown is useful when tweaking the various knobs in the renderer in order to trade off memory against speed against quality. Lowering the shading rate will improve quality at the expense of more micropolygons (and more memory needed to store them). Raising the bucket and grid sizes directly increases memory usage, but increases the renderer's efficiency, up to a point. The [Optimized Rendering](/references/pixars-renderman/rispec-33/appnotes/prman-20/an-03/) application note provides more information on these tradeoffs.

#### Geometry Statistics {#geometry-statistics}

The geometry statistics present detailed information about some of the geometry types handled by PRMan, as well as some information about diced grid sizes and vertex vectors (data structures which store vertex variables associated with primitives).

<table>
<tbody>
<tr>
<td>Range<br>
</td>
<td>Current<br>
</td>
<td><br>
</td>
<td>Total<br>
</td>
<td><br>
</td>
<td>Peak<br>
</td>
<td><br>
</td>
<td>Average<br>
</td>
<td><br>
</td>
<td>Number<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grid size</span><br>
</td>
<td>430<br>
</td>
<td><br>
</td>
<td>82933723<br>
</td>
<td><br>
</td>
<td>867<br>
</td>
<td><br>
</td>
<td>5.45<br>
</td>
<td><br>
</td>
<td>15222285<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Vertex vector count</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td>10212<br>
</td>
<td><br>
</td>
<td>9406<br>
</td>
<td><br>
</td>
<td>1.00<br>
</td>
<td><br>
</td>
<td>10212<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grids allocated</span><br>
</td>
<td>15222285<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Procedurals created</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Procedurals expanded</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

**Grid size, Grids allocated**:\
Statistics about the number and sizes of the diced grids in PRMan. The [maximum size of diced grids](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-gridsize) is controlled by `Option "limits" "gridsize"`.

**Procedurals created, Procedurals expanded**:\
The number of [RiProcedural](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/geometricPrimitives.html#riprocedural)s that are created, and the number of those that are expanded due to bounding box intersection or visibility.

#### REYES Rendering Statistics {#reyes-rendering-statistics}

The REYES rendering statistics shows general information about the REYES algorithm used by PRMan.

<table>
<tbody>
<tr>
<td><span>Gprims extracted from buckets</span><br>
</td>
<td>552187<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Gprims found not to be visible</span><br>
</td>
<td>205131<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grids backfaced culled</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grids diced</span><br>
</td>
<td>249128<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grids shaded</span><br>
</td>
<td>109952<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grids pushed at least once</span><br>
</td>
<td>18548<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grids pushed more than once</span><br>
</td>
<td>30367<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grids culled during VP shade loop</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Points in backface culled grids</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Points in diced grids</span><br>
</td>
<td>12975494<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Grids disp shaded before pre-hide</span><br>
</td>
<td>1651039<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Points in shaded grids</span><br>
</td>
<td>8513282<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Number of grid pushes</span><br>
</td>
<td>54438<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Diced grids pushed right</span><br>
</td>
<td>29690<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Diced grids pushed down</span><br>
</td>
<td>22014<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Diced grids pushed far down</span><br>
</td>
<td>2734<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Number of extreme displacements</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Number of 'second sides' rejected</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><span>Backface culled</span><br>
</td>
<td colspan="0">
<br>
</td>
</tr>
<tr>
<td><span>Frustum culled</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>original</span><br>
</td>
<td>3<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>split</span><br>
</td>
<td>6180<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>Placed in a bucket</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>original</span><br>
</td>
<td>4812<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>split</span><br>
</td>
<td>392070<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>grid</span><br>
</td>
<td>54438<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>Arbitrary clip planes culled</span><br>
</td>
<td colspan="0">
<br>
</td>
</tr>
<tr>
<td><span>Occlusion culled</span><br>
</td>
<td colspan="0">
<p><table>
</table></p>
<p><table>
<tbody>
<tr>
<td><span>original</span><br>
</td>
<td>218<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>split</span><br>
</td>
<td>44136<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>grid</span><br>
</td>
<td>5472<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>Normal split</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>original</span><br>
</td>
<td>4351<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>split</span><br>
</td>
<td>94923<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>Diced into a grid</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>original</span><br>
</td>
<td>243<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>split</span><br>
</td>
<td>253011<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>grid</span><br>
</td>
<td>49563<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>Histogram of the size of diced grids</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|
| 2 | 4 | 8 | 16 | 32 | 64 | 128 | 256 | more |
| 3 | 60573 | 37538 | 46598 | 18798 | 21133 | 21353 | 37082 | 6050 |</p>
<br>
</td>
</tr>
<tr>
<td><span>Histogram of the size of shaded grids</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|
| 2 | 4 | 8 | 16 | 32 | 64 | 128 | 256 | more |
| 0 | 118 | 177 | 460 | 527 | 1634 | 7591 | 30425 | 6380 |</p>
<br>
</td>
</tr>
</tbody>
</table>

**Gprims extracted**:\
In PRMan, geometric primitives are placed in a list attached to the first bucket where it will matter, based on which buckets its bounding box overlaps. The "Gprims extracted" number indicates the number of times a geometric primitive is taken out of a bucket list.

**Grids pushed**:\
If the primitive which is taken out of the list for a bucket can be determined to be invisible in that bucket, it is "pushed" forward to a future bucket for future processing. These may be pushed right or pushed down, depending on factors such as displacement bounds or motion blur.

**Grids backface culled, Points in backface culled grids**:\
The number of grids that can be backface culled (have Sides 1 and face away from the camera). This only counts the geometry that have to be diced before backface culling can take place; most geometry types can do the determination before dicing.

**Frustum box, Arbitrary clip planes culled**:\
Geometric primitives undergo checks against the viewing frustum and arbitrary clip planes. Ones that lie completely outside the frustum or outside the arbitrary clipping planes are culled, while ones that are completely inside the regions of interest can be optimized against further checks. The categories listed here describe the "source" of the geometry (high level geometry, geometry that was created from splits, geometry created by procedurals, intermediate grid representations).

**Occlusion culled**:\
Geometric primitives which are entirely behind opaque geometry can undergo occlusion culling, and be removed early on. Scenes with highly transparent geometry do not lend themselves to much occlusion culling, and consequently can take much longer to render. The categories listed here describe the "source" of the geometry (high level geometry, geometry that was created from splits, geometry created by procedurals, intermediate grid representations).

**Normal split**:\
In the REYES algorithm, geometry which is not "flat" and can't be diced directly will undergo splitting. This statistic measures the amount of splitting that occurs. The categories listed here describe the "source" of the geometry undergoing splitting (high level geometry, geometry that was itself created from splits, geometry created by procedurals, intermediate grid representations).

**Diced into a grid**:\
In the REYES algorithm, geometry which is "flat" will be diced into a "grid" (an aggregate of micropolygons). This statistic measures the amount of dicing that occurs. The categories listed here describe the "source" of the geometry undergoing splitting (high level geometry, geometry that was created from splits, geometry created by procedurals, intermediate grid representations that will be "rediced").

**Histogram of the size of diced grids**:\
This histogram displays the number of points in all diced grids, where each grid corresponds to one piece of flat geometry. This should not be confused with the number of points in shaded grids.

**Histogram of the size of shaded grids**:\
This histogram displays the number of points in all shaded aggregate grids. Due to combined shading, each shaded grid may actually correspond to multiple pieces of geometry; hence, this number should not be confused with the number of points in diced grids (above).

#### Hider Statistics {#hider-statistics}

<table>
<tbody>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td>Range<br>
</td>
<td>Current<br>
</td>
<td><br>
</td>
<td>Total<br>
</td>
<td><br>
</td>
<td>Peak<br>
</td>
<td><br>
</td>
<td>Average<br>
</td>
<td><br>
</td>
<td>Number<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Visible points contributing to image</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td>1.10723e+007<br>
</td>
<td><br>
</td>
<td>6.66829e+006<br>
</td>
<td><br>
</td>
<td>1.00<br>
</td>
<td><br>
</td>
<td>1.10723e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Gprims occlusion culled</span><br>
</td>
<td>48359<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Micro-polygons occlusion culled</span><br>
</td>
<td>2806901<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Micro-polygons created</span><br>
</td>
<td>7107490<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Micro-polygons needing to be split</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Micro-polygons frustum culled</span><br>
</td>
<td>96194<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Micro-polygons back faced culled</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Micro-polygons trim culled</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Visible points occlusion culled</span><br>
</td>
<td>2.17364e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Visible points opacity culled</span><br>
</td>
<td>1.00724e+006<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Visible points with wrong LOD</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Samples that hit a micro-polygon</span><br>
</td>
<td>1.10723e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Samples that missed a micro-polygon</span><br>
</td>
<td>3.05916e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><span>Histogram of the depth of visible points</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | more |
| 8228856 | 1169656 | 106399 | 32374 | 3810 | 4416 | 1272 | 85 | 29 | 5 | 2 |</p>
<br>
</td>
</tr>
</tbody>
</table>

**Visible points contributing to image**:\
A visible point contains information associated with each subpixel z-buffer sample. This includes color, opacity, and depth information about the micropolygons overlapping the sample, sorted by depth; these are composited together to compute the final color of the pixel. The number of visible points is directly related to the [pixel samples](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#ripixelsamples) setting, the [size of the bucket](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-bucketsize), and the amount of transparent geometry in the scene. The effect of the latter may be mitigated through usage of the [opacity culling option](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-othreshold).

**Histogram of the depth of visible points**:\
Each subpixel sample in the render keeps track of a list of visible points, since a subpixel sample can overlap multiple micropolygons. This histogram displays the length of all of these lists. Usually these lists are small (1 or so) after backface culling, although if there is transparency in the scene, the lists can be larger - these visible points will need to be composited together for the final subpixel value. The length of the lists may be shortened through usage of the [opacity culling option](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-othreshold).

**Samples that hit/missed a micro-polygon**:\
After micropolygons are shaded, they are tested against pixel subsamples to determine visible point information. These two statistics measure the hit and miss rate of sampling.

#### Shading Statistics {#shading-statistics}

This section displays information about the shading done in PRMan. In the web view of the statistics, a drop-down box allows you to view shading statistics for either all shading, REYES-only or ray-hit only shading.

<table>
<tr>
<td>Timer</td>
<td>Elapsed</td>
<td colspan="4"></td>
</tr>
<tr>
<td><span>Shader definition cache timer</span></td>
<td>0:00.1</td><td colspan="4"></td>
</tr>
<tr><td colspan="6"></td></tr>
<tr>
<td>Memory</td> <td>Peak MB</td> <td></td> <td>Current MB</td> <td colspan="2"></td>
</tr>
<tr>
<td><span>Shader definition storage</span></td>
<td>0.36</td>
<td></td>
<td>0.36</td>
<td colspan="2"></td>
</tr>
<tr>
<td><span>Shader tag storage</span></td>
<td>0.00</td>
<td></td>
<td>0.00</td>
<td colspan="2"></td>
</tr>
<tr>
<td><span>Shader argument storage</span></td>
<td>0.01</td>
<td></td>
<td>0.01</td>
<td colspan="2"></td>
</tr>
<tr>
<td><span>Shader instance storage</span></td>
<td>0.00</td>
<td></td>
<td>0.00</td>
<td colspan="2"></td>
</tr>
<tr>
<td><span>Vertex instance storage</span></td>
<td>0.00</td>
<td></td>
<td>0.00</td>
<td colspan="2"></td>
</tr>
<tr>
<td><span>Shader object storage</span></td>
<td>0.11</td>
<td></td>
<td>0.01</td>
<td colspan="2"></td>
</tr>
<tr>
<td><span>Local storage</span></td>
<td>2.36</td>
<td></td>
<td>2.36</td>
<td colspan="2"></td>
</tr>
<tr>
<td><span>Sample storage</span></td>
<td>5.42</td>
<td></td>
<td>0.00</td>
<td colspan="2"></td>
</tr>
<tr>
<td><span>Shader profiler storage</span></td>
<td>0.00</td>
<td></td>
<td>0.00</td>
<td colspan="2"></td>
</tr>
<tr><td colspan="6"></td></tr>
<tr>
<td><span>Shader definition cache hit ratio</span></td>
<td>0</td>
<td colspan="4"></td>
</tr>
<tr>
<td><span>Shader definition cache misses</span></td>
<td>4</td>
<td colspan="4"></td>
</tr>
<tr>
<td><span>Shader object cache hit ratio</span></td>
<td>0</td>
<td colspan="4"></td>
</tr>
</table>

##### All Shading/REYES Shading/Ray-hit Shading {#all-shading-reyes-shading-ray-hit-shading}

<table>
<tr>
<td>Timer</td>
<td>Elapsed</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>All shading</span></td>
<td>0:22.9</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Shading setup time</span></td>
<td>0:00.0</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Displacement shading time</span></td>
<td>0:00.0</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Opacity shading time</span></td>
<td>0:00.0</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Surface shading time</span></td>
<td>0:01.9</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Light shading time</span></td>
<td>0:00.0</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Atmosphere shading time</span></td>
<td>0:00.0</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Time spent in shader methods</span></td>
<td>0:20.9</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Imager shading time</span></td>
<td>0:00.0</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Refinement method time</span></td>
<td>0:00.0</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Shader Rewrite time</span></td>
<td>0:00.0</td>
<td colspan="10"></td>
</tr>
<tr><td colspan=12"></td></tr>
<tr>
<td>Memory</td>
<td>Peak MB</td>
<td></td>
<td>Current MB</td>
<td></td>
<td>Total MB</td>
<td></td>
<td>Count</td>
<td colspan="4"></td>
</tr>
<tr>
<td><span>Local storage</span></td>
<td>2.36</td>
<td></td>
<td>2.36</td>
<td colspan="8"></td>
</tr>
<tr>
<td><span>Sample storage</span></td>
<td>5.42</td>
<td></td>
<td>0.00</td>
<td colspan="8"></td>
</tr>
<tr><td colspan="12"></td></tr>
<tr>
<td>Range</td>
<td>Current</td>
<td></td>
<td>Total</td>
<td></td>
<td>Peak</td>
<td></td>
<td>Average</td>
<td></td>
<td>Number</td>
<td colspan="2"></td>
</tr>
<tr>
<td><span>Points shaded (and gridding)</span></td>
<td>168</td>
<td></td>
<td>132,877</td>
<td></td>
<td>454</td>
<td></td>
<td>188.48</td>
<td></td>
<td>705</td>
<td colspan="2"></td>
</tr>
<tr><td colspan="12"></td></tr>
<tr>
<td><span>Points trimmed</span></td>
<td>0</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Areashadow estimate rays</span></td>
<td>215,524</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Areashadow pruned rays</span></td>
<td>5,675,614</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Light cache hits</span></td>
<td>0</td>
<td colspan="10"></td>
</tr>
<tr>
<td><span>Light cache misses</span></td>
<td>186</td>
<td colspan="10"></td>
</tr>
</table>

**Shader definition cache time**:\
The time spent retrieving shader definitions from the cache, or loading them if not available.

**Shader definition storage**:\
This is the storage used for the in-memory representation of `.slo` files.

**Shader tag storage**:\
The symbol table storage used by shader handles.

**Shader argument storage**:\
Storage used to bind values from the graphics state and primitives to shader parameters.

**Shader instance storage**:\
The subset of bindings that are different between two gprims sharing a shader tag, and thus overridden on the second one. This category is all instances other than vertex instances.

**Vertex instance storage**:\
An instance where one of the binding differences is a vertex/varying/facevarying primvar bound to a parameter.

**Shader object storage**:\
This is the storage used to create a shader object that executes a shader.

**Shader profiler storage**:\
Memory used to store profiling data when shader profiling is enabled.

**Shader definition cache hit ratio**:\
Ratio of shader definition cache hits to total accesses.

**Shader definition cache misses**:\
Number of times a shader definition was not found in the cache and had to be read from the .slo file. Includes compulsory misses.

**Shader object cache hit ratio**:\
Ratio of shader object cache hits to total accesses. This a symptotically approaches 1.0 with good cache re-use, but can never reach it due to compulsory misses. For low values, consider increasing the ["shading" "objectcache"](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#shading) size.

**Shading setup time**:\
This is the time spent setting up the shaders for execution, such as creating the shading variables and preping shaders and coshaders.

**Displacement shading time**:\
This is the time spent executing displacement shaders/methods.

**Opacity/Surface/LightAtmosphere/Imager/Refinement shading time**:\
This is the time spent in the corresponding type of shader/method.

**Time spent in shader methods**:\
This is the time spent in custom methods in shaders.

**Shader Rewrite time**:\
This is the time spent optimizing shaders at load time.

**Local storage**:\
This is the storage used by local variables during shader execution.

**Sample storage**:\
This is the storage used for sampling in the physically plausible shading framework.

**Points shaded (and gridding)**:\
The total represents the cumulative number of points shaded, while the average represents the average number of points shaded together. High averages represent large grids/good grid combining.

**Points trimmed**:\
Shading points that were deemed to not need shading.

**Light cache hits/misses**:\
This is the number of hits and misses for cached results of light shader invocations between multiple calls to illuminance.

#### Per-shader Statistics {#per-shader-statistics}

This section displays statistics for individual shaders. Note that PRMan only tracks statistics per `.slo` file, so if a single shader class has both displacement and surface methods, that shader (and the same statistics) will be duplicated in both categories. The statistics are the cumulative values across all categories that shader belongs to.

**displacement shaders**

<table>
<tr>
<td><span>plausibleConductor2Lobe</span></td>
<td>
<p><table>
<tr>
<td><span>Total time</span></td>
<td>0:08.9</td>
<td></td>
</tr>
<tr>
<td><span>Points shaded</span></td>
<td>1,299,490</td>
<td></td>
<td colspan="0"></td>
</tr>
</table></p>
</td>
</tr>
</table>

**surface shaders**

<table>
<tr>
<td><span>lambert1_rfm</span></td>
<td>
<p><table>
<tr>
<td><span>Total time</span></td>
<td>0:00.0</td>
<td></td>
</tr>
<tr>
<td><span>Points shaded</a></span></td>
<td>2,952</td>
<td></td>
<td colspan="0"></td>
</tr>
</table></p>
</td>
</tr>
</table>

**volume shaders**

**light shaders**

<table>
<tr>
<td><span>plausibleArealight</span></td>
<td>
<p><table>
<tr>
<td><span>Total time</span></td>
<td>0:14.0</td>
<td></td>
</tr>
<tr>
<td><span>Points shaded</span></td>
<td>1,311,058</td>
<td></td>
<td colspan="0"></td>
</tr>
</table></p>
</td>
</tr>
</table>

**method shaders**

<table>
<tr>
<td><span>plausibleArealight</span></td>
<td>
<p><table>
<tr>
<td><span>Total time</span></td>
<td>0:14.0</td>
<td></td>
</tr>
<tr>
<td><span>Points shaded</a></span></td>
<td>1,311,058</td>
<td></td>
<td colspan="0"></td>
</tr>
</table></p>
</td>
</tr>
<tr>
<td><span>plausibleConductor2Lobe</span></td>
<td>
<p><table>
<tr>
<td><span>Total time</a></span></td>
<td>0:08.9</td>
<td></td>
</tr>
<tr>
<td><span>Points shaded</a></span></td>
<td>1,299,490</td>
<td></td>
<td colspan="0"></td>
</tr>
</table></p>
</td>
</tr>
</table>

**imager shaders**

**Displacement/surface/volume/light/method/imager shaders**:\
The shader statistics are broken up into these categories. A shader may appear in more than one category if it contains methods for multiple categories, however the results are cumulative across categories.

**Total time**:\
The total time spent shading by that shader.

**Points shaded**:\
The total points shaded by methods of the shader. If the same points are shaded by multiple methods, the result is cumulative - 100 points shaded by 2 methods will display 200 points shaded.

#### Ray Accelerator Statistics {#ray-accelerator-statistics}

This section of the XML statistics displays information about the ray acceleration data structures used by the renderer.

<table>
<tbody>
<tr>
<td><span>Traceable prims</span><br>
</td>
<td>4815<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Prims after splits</span><br>
</td>
<td>414342<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Disabled prims</span><br>
</td>
<td>97356<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total rays</span><br>
</td>
<td>28413112<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>BBox tests</span><br>
</td>
<td>3462933030<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Re-bbox nodes</span><br>
</td>
<td>13362599<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Re-bbox prims</span><br>
</td>
<td>550855<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Primitive tests</span><br>
</td>
<td>105832198<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Primitive hits</span><br>
</td>
<td>27350862<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Useful hits</span><br>
</td>
<td>18665356<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Ray continuations</span><br>
</td>
<td>17080<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total ray length</span><br>
</td>
<td>1.50192e+010<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><span>Primitive tests by type</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>sphere</span><br>
</td>
<td>14329248<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>nurb</span><br>
</td>
<td>30538890<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>curve</span><br>
</td>
<td>2985979<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>points</span><br>
</td>
<td>3000209<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>implicit</span><br>
</td>
<td>891635<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>catmarkface</span><br>
</td>
<td>25111095<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>bsplinepatch</span><br>
</td>
<td>28975142<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>Primitive hits by type</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>sphere</span><br>
</td>
<td>14329248<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>nurb</span><br>
</td>
<td>4844432<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>curve</span><br>
</td>
<td>167339<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>points</span><br>
</td>
<td>77806<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>implicit</span><br>
</td>
<td>197243<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>catmarkface</span><br>
</td>
<td>3246764<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>bsplinepatch</span><br>
</td>
<td>4488030<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>Rays by type</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>specular</span><br>
</td>
<td>1.81523e+006<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>diffuse</span><br>
</td>
<td>1.23656e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>transmission</span><br>
</td>
<td>1.42323e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>Ray depth histogram</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|---|
| 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 9 | more |
| 27386632 | 1026480 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |</p>
<br>
</td>
</tr>
</tbody>
</table>

**Traceable prims**:\
The count of high level primitives in the scene that are visible to ray tracing.

**Prims after splits**:\
The count of primitives (after all splits) in the scene that are visible to ray tracing.

**Total rays**:\
The total number of rays fired during ray tracing.

**BBox tests**:\
The total number of bounding boxes tested during ray tracing. Generally, this is the dominating cost in ray tracing.

**Primitive tests and hits**:\
The total number of tests and successful hits of geometric primitives during ray tracing. Generally, this number should be much lower than the number of bounding box tests.

**Useful hits**:\
The number of primitive hits that are "useful", in the sense that the hit object was opaque enough to be counted as an actual hit. The hit object's opacity and the [shading hit-mode attributes](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/attributes.html#shade-hitmode) have a direct control over this statistic.

**Ray continuations**:\
The number of trace or gather rays that are fired due to continuation through partially transparent surfaces.

**Total ray length**:\
The sum length of all rays fired in the system.

**Primitive tests, hits by type**:\
The total number of tests and successful hits of geometric primitives during ray tracing, broken down by the type of primitive.

**Rays by type**:\
The total number of rays fired during ray tracing, broken down by ray type. The ray types are determined by the shadeop being used (occlusion, gather, trace, etc) and the width of the cone used in the shadeop.

**Rays depth histogram**:\
This histogram breaks down the depths of all rays in the system. A scene with very many shiny objects may exhibit a histogram with many deep rays, whereas a scene with only a single level of occlusion may exhibit a histogram with rays only at depth one. The histogram may be directly tweaked via the use of [Attribute "trace"](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/attributes.html#trace) `"maxdiffusedepth"` and `"maxspeculardepth"` as well as [Option "trace" "maxdepth"](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#ray-tracing).

#### Ray Geometry Statistics {#ray-geometry-statistics}

This section of the XML statistics displays information about ray tracing, specifically in its handling of the geometry in the scenes rendered.

<table>
<tbody>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Hemisphere samplings</span><br>
</td>
<td>83943<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Stored HSRs</span><br>
</td>
<td>83943<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Triangle hit tests</span><br>
</td>
<td>99193670<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Triangle hits</span><br>
</td>
<td>13024998<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Flat BLP hit tests</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Flat BLP hits</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Curved BLP hit tests</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Curved BLP hits</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Rejected hits due to Sides 1</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>NURB hits</span><br>
</td>
<td>4844432<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>NURB hits that were trimmed</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Catmark grid cache hits</span><br>
</td>
<td>1015753<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Catmark grid cache misses</span><br>
</td>
<td>542182<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><span>GUT cache cold tessellations</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>firstTessellationsSum_0</span><br>
</td>
<td>475867<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>firstTessellationsSum_1</span><br>
</td>
<td>331866<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>firstTessellationsSum_2</span><br>
</td>
<td>153865<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>GUT cache lookups</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>lookupsSum_0</span><br>
</td>
<td>1.49628e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>lookupsSum_1</span><br>
</td>
<td>1.67528e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>lookupsSum_2</span><br>
</td>
<td>5.4934e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>GUT cache hits</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>hitsSum_0</span><br>
</td>
<td>1.42927e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>hitsSum_1</span><br>
</td>
<td>1.5785e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>hitsSum_2</span><br>
</td>
<td>5.41903e+007<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
<tr>
<td><span>GUT cache misses</span><br>
</td>
<td colspan="0">
<p><table>
<tbody>
<tr>
<td><span>missesSum_0</span><br>
</td>
<td>670079<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>missesSum_1</span><br>
</td>
<td>967746<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>missesSum_2</span><br>
</td>
<td>743687<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table></p>
<br>
</td>
</tr>
</tbody>
</table>

**Hemisphere samplings**:\
The number of points where a hemisphere sampling is done for computation of ambient occlusion and/or indirect diffuse illumination.

**Stored HSRs**:\
The number of points where hemisphere sampling results are stored (and possibly shared).

**Triangle hit tests and hits**:\
The number of triangle tests and successful intersections that occur during ray tracing. Most curved geometry is ultimately hit tested as triangles.

**Flat and Curved BLP hit tests and hits**:\
The number of bilinear patch tests and successful intersections that occur during ray tracing. Patch "bilinear" and Polygons are hit tested as either flat or curved bilinear patches.

**Rejected hits due to Sides 1**:\
The number of successful intersections that are rejected due to intersection on the wrong side of objects marked with Sides 1.

**GUT cache cold tessellations**:\
The number of compulsory tessellations that occur when accessing the tessellation cache used for ray tracing of curved surfaces. A compulsory tessellation can not be avoided by resizing of the GUT cache. This statistic is collected for each of the three levels of the tessellation cache.

**GUT cache lookups, hits, misses**:\
The GUT cache refers to the cache used to store tessellations of curved geometry. Since these are generally impossible to store for all geometry entirely in memory, PRMan uses a multi-level caching scheme. The statistics gathered here relate to the efficacy of the tessellation cache. If the cache misses begin to dominate the number of lookups, it indicates that the amount of geometry in the scene or the incoherency of the rays are too much for the GUT cache size. This will lead to slowdowns in ray tracing performance. The size of the GUT cache can be adjusted by changing [Option "limits" "int geocachememory"](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#ray-tracing-memory).

#### Unusual Displacements {#unusual-displacements}

This section of the XML statistics displays information about unusual displacements encountered during the render.

<table>
<tbody>
<tr>
<td>Disp<br>
</td>
<td>Bound<br>
</td>
<td>Ratio<br>
</td>
<td>Object/Shaders<br>
</td>
</tr>
<tr>
<td>2.107<br>
</td>
<td>1.347<br>
</td>
<td>1.564<br>
</td>
<td>|group80|nurbsSphere1|nurbsSphereShape1<br>
displacement: rmanshader/Lunar_Bump_0<br>
<br>
</td>
</tr>
<tr>
<td>4.626<br>
</td>
<td>3.596<br>
</td>
<td>1.286<br>
</td>
<td>|group80|nurbsSphere4|nurbsSphereShape4<br>
displacement: rmanshader/Combine_2_0<br>
<br>
</td>
</tr>
<tr>
<td>15.640<br>
</td>
<td>13.400<br>
</td>
<td>1.167<br>
</td>
<td>|group81|nurbsSphere4|nurbsSphereShape4<br>
displacement: rmanshader/Combine_2_0<br>
<br>
</td>
</tr>
</tbody>
</table>

Geometry that undergoes displacement typically requires a [displacement bound](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/attributes.html#displacementbound) to be set. If the magnitude of this displacement falls far below the displacement bound, it is generally being inefficiently rendered, both in speed and in memory. On the other hand, if the magnitude of displacement is above the displacement bound, this may lead to tearing artifacts. Geometry whose displacement is in one of these two categories is reported in these statistics. The table consists of the amount of displacement, the displacement bound, and the ratio of displacement to bound, as well as the [name identifier](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/attributes.html#identifier-name) and the shaders bound to the geometry. The verbosity of this table is controlled by the [statistics](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#stats) Option *displace_ratios*.

#### Texture Statistics {#texture-statistics}

PRMan uses a very efficient texturing system which brings in texture data from disk only when necessary. Texture data is brought in as tiles which are stored in a cache, and organized to optimize cache hit rates. Detailed information about the operation of the cache is printed in a table similar to the following.

##### Texture Cache {#texture-cache}

<table>
<tbody>
<tr>
<td>Timer<br>
</td>
<td>Elapsed<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Read</span><br>
</td>
<td>0:20.1<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Decompress</span><br>
</td>
<td>0:03.0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td>Memory<br>
</td>
<td>Peak MB<br>
</td>
<td><br>
</td>
<td>Current MB<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Cache size</span><br>
</td>
<td>10.01<br>
</td>
<td><br>
</td>
<td>10.01<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Max tiles</span><br>
</td>
<td>2560<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Num tiles used</span><br>
</td>
<td>2560<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Lookups</span><br>
</td>
<td>116461473<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Hits</span><br>
</td>
<td>116413284<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Misses</span><br>
</td>
<td>48189<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Bytes read</span><br>
</td>
<td>80591653<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

**Read**:\
The time taken to read tiles from disk that are not found in the cache.

**Decompress**:\
The time taken to decompress tiles read from disk.

**Cache size**:\
The size, in bytes, of the cache.

**Max tiles**:\
The maximum number of tiles allowed.

**Num tiles**:\
The number of tiles actually used.

**Lookups**:\
The number times a tile is requested from the cache.

**Hits**:\
The number times a requested tile is found.

**Misses**:\
The number times a requested tile is not found.

**Bytes read**:\
The number of bytes read from disk. Because of compression, this is typically smaller than the number of misses times the size of a tile.

##### Texture Filtering {#texture-filtering}

<table>
<tbody>
<tr>
<td>Timer<br>
</td>
<td>Elapsed<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Filtering time</span><br>
</td>
<td>0:00.5<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Requests</span><br>
</td>
<td>74959<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Samples</span><br>
</td>
<td>1075543<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<td><span># samples per request</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 2 | 4 | 8 | 16 | 32 | 64 | 128 | 256 | 512 | 1024 | 2048 | 4096 | more |
| 0 | 5525 | 20587 | 43167 | 4189 | 992 | 268 | 80 | 26 | 86 | 31 | 8 | 0 |</p>
<br>
</td>
</tr>
</tbody>
</table>

\

<table>
<tbody>
<tr>
<td><span>Max filter width</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | more |
| 0 | 5525 | 12035 | 44018 | 2676 | 4547 | 939 | 1440 | 657 | 975 | 244 | 328 | 1575 |</p>
<br>
</td>
</tr>
</tbody>
</table>

**Filtering time**:\
Time spent in texture filtering. This includes the time spent reading data from disk.

**Requests**:\
The number of points textured.

**Samples**:\
The number of texels used to create filtered values.

**\# samples per request**:\
A histogram of the number of texels used to create each filtered value. This gives an idea of the average area of filter footprints.

**max filter width**:\
The largest dimension, in texels, of a filter footprint.

##### Environment Filtering {#environment-filtering}

Environment filtering stats follow the same format as texture filtering.

##### Shadow Filtering {#shadow-filtering}

Shadow filtering stats follow the same format as texture filtering.

##### Soft Shadow Filtering {#soft-shadow-filtering}

<table>
<tbody>
<tr>
<td>Timer<br>
</td>
<td>Elapsed<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>filtering time</span><br>
</td>
<td>0:00.0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Line walks</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Surf Samps</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Hi Res Hits</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Num Same Hits Blck</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Num Same Hits Clr</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Max Hit Pt List Size</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total Hit Pt List Size</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Num Warp Iterations</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><span>depth of minmax accesses</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | more |
| 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |</p>
<br>
</td>
</tr>
<tr>
<td><span># minmax drawn</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|
| 2 | 4 | 8 | 16 | 32 | 64 | more |
| 0 | 0 | 0 | 0 | 0 | 0 | 0 |</p>
<br>
</td>
</tr>
</tbody>
</table>

**Filtering time**:\
Time spent in doft shadow filtering. This includes the time spent reading data from disk.

**Line walks**:

**Surf sampls**:

**Hi res hits**:

**Num Same Hits Blk**:

**Num Same Hits Clr**:

**Max hit pt list size**:

**Total hit pt list size**:

**Num warp iterations**:

**depth of minmax accesses**:\
A histogram of how far back the minmax accesses were.

**\# minmax drawn**:\
Histogram of how many minmax drawn.

##### Deep Shadow Cache {#deep-shadow-cache}

<table>
<tbody>
<tr>
<td>Timer<br>
</td>
<td>Elapsed<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Read</span><br>
</td>
<td>0:02.1<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Decompress</span><br>
</td>
<td>0:20.3<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td>Memory<br>
</td>
<td>Peak MB<br>
</td>
<td><br>
</td>
<td>Current MB<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Cache size</span><br>
</td>
<td>21.01<br>
</td>
<td><br>
</td>
<td>21.01<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Max tiles</span><br>
</td>
<td>66<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Num tiles used</span><br>
</td>
<td>66<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Lookups</span><br>
</td>
<td>9812609<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Hits</span><br>
</td>
<td>9782910<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Misses</span><br>
</td>
<td>29699<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Bytes read</span><br>
</td>
<td>1652795551<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

**Read**:\
The time taken to read tiles from disk that are not found in the cache.

**Decompress**:\
The time taken to decompress tiles read from disk.

**Cache size**:\
The size, in bytes, of the cache.

**Max tiles**:\
The maximum number of tiles allowed.

**Num tiles**:\
The number of tiles actually used.

**Lookups**:\
The number times a tile is requested from the cache.

**Hits**:\
The number times a requested tile is found.

**Misses**:\
The number times a requested tile is not found.

**Bytes read**:\
The number of bytes read from disk. Because of compression, this is typically smaller than the number of misses times the size of a tile.

##### Deep Shadow Filtering {#deep-shadow-filtering}

<table>
<tbody>
<tr>
<td>Timer<br>
</td>
<td>Elapsed<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Filtering time</span><br>
</td>
<td>0:26.6<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Requests</span><br>
</td>
<td>91026<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Analytic filters</span><br>
</td>
<td>52225<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Sampled filters</span><br>
</td>
<td>38801<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<td><span># samples per request</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|---|---|
| 2 | 4 | 8 | 16 | 32 | 64 | 128 | 256 | 512 | 1024 | more |
| 0 | 0 | 0 | 0 | 0 | 0 | 0 | 91206 | 0 | 0 | 0 |</p>
<br>
</td>
</tr>
</tbody>
</table>

\

<table>
<tbody>
<tr>
<td><span>Max filter width</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | more |
| 12103 | 46 | 251 | 783 | 1893 | 4682 | 9605 | 11261 | 8327 | 6161 | 5045 | 4238 | 26631 |</p>
<br>
</td>
</tr>
<tr>
<td><span>walk histogram</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|---|
| 2 | 4 | 8 | 16 | 32 | 64 | 128 | 256 | 512 | more |
| 10212024 | 36641 | 54962 | 78956 | 121239 | 161539 | 38008 | 112297 | 0 | 0 |</p>
<br>
</td>
</tr>
</tbody>
</table>

**Filtering time**:\
Time spent in deep shadow filtering. This includes the time spent reading data from disk.

**Requests**:\
The number of points textured.

**Analytic filters**:\
The number of filter requests computed using an optimized analytic filter.

**Sampled filters**:\
The number of filter requests computed using the standard deep shadow filter.

**\# samples per request**:\
A histogram of the number of texels used to create each filtered value. This gives an idea of the average area of filter footprints.

**max filter width**:\
The largest dimension, in texels, of a filter footprint.

**walk histogram**:\
A histogram of how long the deep-pixel walks were.

##### Ptexture Cache {#ptexture-cache}

<table>
<tbody><tr>
<td>Memory</td>
<td>Peak MB</td>
<td></td>
<td>Current MB</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>Total Memory</span></td>
<td>0.00</td>
<td></td>
<td>0.00</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>Open File Memory</span></td>
<td>0.00</td>
<td></td>
<td>0.00</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>Cached Data Memory</span></td>
<td>0.00</td>
<td></td>
<td>0.00</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr><td colspan="0"></td></tr>
<tr>
<td><span>Peak Files Opened</span></td>
<td>1</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>File Hits</span></td>
<td>317</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>File Misses</span></td>
<td>1</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>Data Hits</span></td>
<td>63,995</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>Data Misses</span></td>
<td>1</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>Bytes read</span></td>
<td>311</td>
<td></td>
<td colspan="0"></td>
</tr>
</tbody></table>

**Total Memory**:\
The memory usage of the Ptexture cache, in megabytes.

**Open File Memory**:\
The memory usage of header and constant information per file for files that are kept open. This is influenced by the ptexturemaxfiles option.

**Cache Data Memory**:\
The memory usage of image data in the cache. This is controled via the ptexturememory option.

**Peak Files Opened**:\
The maximum number of files open at a given time in the Ptexture cache.

**File Hits**:\
Number of times a requested file was already found open.

**File Misses**:\
Number of times a file had to be opened because it was not already in cache.

**Data Hits**:\
Number of times a request was filled by data already in the cache.

**Data Misses**:\
Number of times a request was filled by data read from disk.

**Bytes read**:\
The number of bytes read from disk. Because of compression, this is typically smaller than the total memory usage.

##### Ptexture Filtering {#ptexture-filtering}

<table>
<tbody><tr>
<td>Timer</td>
<td>Elapsed</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>Ptex Filtering Time</span></td>
<td>0:00.0</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>Ptex Env Filtering Time</span></td>
<td>0:00.0</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr><td colspan="0"></td></tr>
<tr>
<td><span>Ptex Requests</span></td>
<td>175,002</td>
<td></td>
<td colspan="0"></td>
</tr>
<tr>
<td><span>Ptex Env Requests</span></td>
<td>0</td>
<td></td>
<td colspan="0"></td>
</tr>
</tbody></table>

**Ptex Filtering Time**:\
Time spent texture filtering.

**Ptex Env Filtering Time**:\
Time spent environment map filtering.

**Ptex Requests**:\
Total number of requests for ptexture data.

**Ptex Env Requests**:\
Total number of requests for ptexture environment map data.

#### Brickmap Statistics {#brickmap-statistics}

<table>
<tbody>
<tr>
<td>Timer<br>
</td>
<td>Elapsed<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total texture3d() time</span><br>
</td>
<td>0:00.0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick read time</span><br>
</td>
<td>0:00.0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick map lookups (texture3d() calls)</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick maps accessed</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick map header bytes read</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Bricks read</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick bytes read</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick cache lookups</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick cache hits</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick cache misses (compulsory and
capacity)</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Compulsory cache misses</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Capacity cache misses</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Size of each brick cache</span><br>
</td>
<td>10485760<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total size of the brick caches</span><br>
</td>
<td>41943040<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Brick slots in brick caches</span><br>
</td>
<td>3032<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Actual memory used by brick caches</span><br>
</td>
<td>0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><span>Cache lookup levels</span><br>
</td>
<td colspan="0">
<p>|  |  |  |  |  |  |  |  |  |  |  |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | more |
| 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |</p>
<br>
</td>
</tr>
</tbody>
</table>

**Brick map lookups**:\
The number of texture3d() calls looking up in a brick map file. Each brick map lookup (texture3d() call) will typically result in more than one brick cache lookup.

**Brick maps accessed**:\
The number of brick map files that have been opened for reading.

**Brick map header bytes read**:\
The size of brick map header information that was read from file (in bytes). This includes a table of brick locations for each brick map file.

**Bricks read**:\
The number of bricks read from file.

**Brick bytes read**:\
The total size (on disk) of all bricks read from file (in bytes).

**Brick cache lookups**:\
The number of lookups in the brick cache. Each cache lookup will result in either a hit or a miss.

**Brick cache hits**:\
The number of brick cache hits.

**Brick cache misses**:\
The number of brick cache misses. Cache misses are either compulsory or due to limited cache capacity.

**Compulsory cache misses**:\
The number of compulsory cache misses (a.k.a. "cold misses"). These cache misses happen the first time a given brick is accessed, and cannot be avoided no matter how large the cache size is.

**Capacity cache misses**:\
The number of capacity cache misses, i.e. bricks that are read in that had also previously been read in (but had been since been replaced in the cache). Capacity cache misses can be reduced by increasing the cache size.

**Size of each brick cache**:\
The maximum size of each brick cache (in bytes).

**Total size of the brick caches**:\
The maximum size of the brick caches (in bytes). In multithreaded execution there will be one cache per thread, plus one shared second-level cache.

**Brick slots in brick caches**:\
The number of slots in the brick caches. This number depends on the brick cache size and the size of the bricks (i.e. how much data each brick voxel can contain).

**Actual memory used by brick caches**:\
The actual size of the brick caches (in bytes). This size can be smaller than the maximum brick caches size if few (or no) bricks have been read in. The size can be larger than the maximum brick caches size if the brick map data consist of more than 6 floats per voxel.

#### System Statistics {#system-statistics}

The system statistics presents mostly the same information as the [plain-text statistics summary](#plain-text-statistics-summary) in XML form. In addition, a list of all files accessed during the render is provided.

<table>
<tbody>
<tr>
<td>Timer<br>
</td>
<td>Elapsed<br>
</td>
<td><br>
</td>
<td>User<br>
</td>
<td><br>
</td>
<td>System<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total time</span><br>
</td>
<td>16:06.2<br>
</td>
<td><br>
</td>
<td>27:14.6<br>
</td>
<td><br>
</td>
<td>0:34.0<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td>Memory<br>
</td>
<td>Peak MB<br>
</td>
<td><br>
</td>
<td>Current MB<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Total heap memory</span><br>
</td>
<td>61.60<br>
</td>
<td><br>
</td>
<td>61.60<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>Peak process size</span><br>
</td>
<td>845.35<br>
</td>
<td><br>
</td>
<td>845.35<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>pageFaults</span><br>
</td>
<td>673540<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>peakPageUsage</span><br>
</td>
<td>8.95918e+008<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
<tr>
<td><span>peakPagePoolUsage</span><br>
</td>
<td>42708<br>
</td>
<td><br>
</td>
<td colspan="0"><br>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><span>Files accessed</span><br>
</td>
<td colspan="0">./rmanshader/AdditiveFX_4_0.slo<br>
./rmanshader/BrushedMetal_0.slo<br>
./rmanshader/Chromium_FX.slo<br>
./rmanshader/Combine_2_0.slo<br>
./rmanshader/EnvSphere.slo<br>
./rmanshader/Layer_8_0.slo<br>
./rmanshader/Lunar_Bump_0.slo<br>
./rmanshader/Lunar_Surface_0.slo<br>
./rmanshader/Plastic_0.slo<br>
./rmanshader/Plastic_grass.slo<br>
./rmanshader/imagemap.slo<br>
./rmanshader/magicSurf.slo<br>
./rmanshader/matte.slo<br>
./rmanshader/mirror.slo<br>
./rmanshader/mtorLambert.slo<br>
./rmanshader/points_blinn.slo<br>
./rmanshader/skylight.slo<br>
./rmanshader/visindirectsurf.slo<br>
//c|//home/jfong/projects/rmanext/built/windows.icc81.x86.external/etc//d_tiff.so<br>
//c|//home/jfong/projects/rmanext/built/windows.icc81.x86.external/lib/shaders/defaultsurface.slo<br>
dragons_large.rib<br>
<br>
</td>
</tr>
</tbody>
</table>

#### Options {#options}

##### General Information {#general-information}

This section summarizes some general information about the renderer and the scene being rendered.

<TABLE>
<TBODY>
<TR>
<TD><span>copyright</span><br>
</td>
<TD>copyright (c) 1988-2012 Pixar.<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>version</span><br>
</td>
<TD>Pixar PhotoRealistic RenderMan 17.0<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>linkTime</span><br>
</td>
<TD>linked Thu Oct 11 00:29:44 2012 PDT @1118139<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>build</span><br>
</td>
<TD>build osxLion_x86-64_xcode43icc121_external_release<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>licenseDigest</span><br>
</td>
<TD>  @  @|006lV01:@Tfe|BB&lt;@V459&gt;a4CJ&gt;Q197&lt;R2DI&gt;TBB;AYFF|C8?IPA8GJXE89JfB8LJaB5I?aEF&lt;JV7E|DAI8b3C99f2AH&gt;YC7;NaFAG9e809@PE9<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>timestamp"</span><br>
</td>
<TD>Tue Oct 16 11:00:20 PDT 2012<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>threads</span><br>
</td>
<TD>8<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>xRes</span><br>
</td>
<TD>320<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>yRes</span><br>
</td>
<TD>240<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>xSamples</span><br>
</td>
<TD>3<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>ySamples</span><br>
</td>
<TD>3<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>cropLeft</span><br>
</td>
<TD>0<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>cropRight</span><br>
</td>
<TD>1<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>cropTop</span><br>
</td>
<TD>0<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>cropBottom</span><br>
</td>
<TD>1<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>subPixel</span><br>
</td>
<TD>0<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>bucketXRes</span><br>
</td>
<TD>16<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>bucketYRes</span><br>
</td>
<TD>16<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>bucketOrder</span><br>
</td>
<TD>horizontal<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>gridSize</span><br>
</td>
<TD>289<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>textureMemory</span><br>
</td>
<TD>102400<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>ptextureMemory</span><br>
</td>
<TD>40960<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>ptextureMaxFiles</span><br>
</td>
<TD>128<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>brickMemory</span><br>
</td>
<TD>10240<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>octreeMemory</span><br>
</td>
<TD>10240<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>pointMemory</span><br>
</td>
<TD>10240<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>deepShadowTiles</span><br>
</td>
<TD>1000<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>deepShadowMemory</span><br>
</td>
<TD>102400<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>geoCacheMemory</span><br>
</td>
<TD>204800<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>radiosityCacheMemory</span><br>
</td>
<TD>102400<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>proceduralMemory</span><br>
</td>
<TD>0<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>gridMemory</span><br>
</td>
<TD>0<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>memoryLimit</span><br>
</td>
<TD>0<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>zThreshR</span><br>
</td>
<TD>0.996<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>zThreshG</span><br>
</td>
<TD>.996<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>zThreshB</span><br>
</td>
<TD>0.996<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>oThreshR"</span><br>
</td>
<TD>0.996<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>oThreshG</span><br>
</td>
<TD>0.996<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>oThreshB</span><br>
</td>
<TD>0.996<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
</tbody>
</table>

**version, linkTime**:\
The version of the renderer used. This should be the same string reported by `prman -version`.

**timestamp**:\
The time at which the rendering took place.

**xRes, yRes**:\
The dimensions of the image rendered. Corresponds to the `xresolution` and `yresolution` passed to [RiFormat](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#riformat).

**xSamples, ySamples**:\
The [pixel samples](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#ripixelsamples) setting used when rendering the image.

**cropLeft, cropRight, cropTop, cropBottom**:\
The [crop window](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#ricropwindow) setting used when rendering the image.

**bucketXres, bucketYres**:\
The [size of the bucket](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-bucketsize) used when rendering the image.

**gridSize**:\
The [maximum size of diced grids](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-gridsize), set when rendering the image.

**zThreshR, zThreshG, zThreshB**:\
The RGB settings of the [opacity threshold option](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-zthreshold).

**oThreshR, oThreshG, oThreshB**:\
The RGB settings of the [opacity culling option](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/options.html#limits-othreshold).

**Display List**

##### Display Settings {#display-settings}

<TABLE>
<TBODY>
<TR>
<TD><span>name</span><br>
</td>
<TD>renderman/dragon/images/dragon<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>type</span><br>
</td>
<TD>it<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>mode</span><br>
</td>
<TD>rgba<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
<TR>
<TD><span>frame</span><br>
</td>
<TD>1<br>
</td>
<TD><br>
</td>
<TD colspan="0"><br>
</td>
</tr>
</tbody>
</table>
