---
title: "Application Note #30 — Interpreting Frame Statistics"
draft: true
sidebar: references
weight: 30
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

March 2006

*NOTE: This document is under construction and subject to change.*

### Introduction

It has been possible to gather statistics about the renderer
since PRMan 3.8, and with the 13.0 release this output has been
greatly expanded and improved. This Application Note describes
how to interpret these statistics.

### Enabling Statistics Output

Control over the printing of statistics is described elsewhere
(see [Using XML Frame Statistics](../xmlstats/)). In
brief, the printing of statistics at the end of the frame is
controlled by the "statistics" Option:

```
    Option "statistics" "endofframe" [1] "filename" ["stats.txt"] "xmlfilename" ["stats.xml"]
```

- [Plain-Text Statistics Summary](#textsummary)
- [XML Statistics](#xmlstats)
  - [Timing Summary](#timingSummary)
  - [Memory Summary](#memorySummary)
  - [Geometry Statistics](#geometry)
  - [Reyes Rendering Statistics](#reyes)
  - [Hider Statistics](#hider)
  - [Shading Statistics](#shading)
  - [Ray Accelerator Statistics](#rayAccel)
  - [Ray Geometry Statistics](#rayGprim)
  - [Unusual Displacements](#dispBound)
  - [Texture Statistics](#texture)
  - [Brickmap Statistics](#brickmap)
  - [System Statistics](#system)
  - [General Information](#options)

<a id="textsummary"></a>

### Plain-Text Statistics Summary

The plain-text output of Option "statistics" "filename"
summarizes renderer version information, image format
information, and overall resource usage (time and memory).

> ```
> Pixar PhotoRealistic RenderMan 13.0b3 (Win32.iP4)
> Copyright (c) 1988-2006 Pixar.
> linked Thu Mar 23 15:19:35 PST 2006
>
> Rendered on Fri Mar 24 14:29:08 PST 2006
> Rendering at 640x480 pixels, 3x3 samples
>         "dragons.tif" (mode = rgba, type = tiff)
>        Memory:        48.87 MB
>        Real time:     06:16
>        User time:     05:04
>        Sys time:      00:06
>        Max resident mem: 52.40 MB
>        Page faults: 0, Page reclaims: 63
> ```

*<a id="pt_mem"></a>Memory*:
:   The maximum amount of memory allocated on the heap over the
    lifetime of the render. On some platforms, this number may not
    include stack memory or the code and data segments, so the
    renderer may need more memory than this to operate
    effectively.

*<a id="pt_rt"></a>Real time*:
:   The amount of "wall clock" time elapsed since the beginning of
    the frame render.

*<a id="pt_ut"></a>User time*:
:   The amount of time spent executing user instructions on behalf
    of the renderer. Note that in multithreaded renders, the
    amount of user time is summed over all CPUs, so this number may be
    more than the real time.

*<a id="pt_st"></a>Sys time*:
:   The total amount of time spent in the operating system kernel
    executing instructions on behalf of the renderer. The sum of
    this time and the user time is a good indication of the total
    CPU time (summed over all CPUs).

*<a id="pt_maxrss"></a>Max resident mem*:
:   The maximum resident set size used by the renderer, measured
    in megabytes. Basically, this is the maximum amount of
    physical memory which the operating system sets aside for the
    renderer.

*<a id="pt_pf"></a>Page faults*:
:   The number of "hard" page faults - the number of times that a
    page of virtual memory in use by the renderer had to be
    swapped out to disk.

*<a id="pt_pr"></a>Page reclaims* (platform dependent):
:   The number of page faults serviced without any I/O activity
    (i.e. having to swap to disk); here I/O activity is avoided by
    "reclaiming" a page frame from the list of pages awaiting
    reallocation.

*Peak pagefile usage* (platform dependent):
:   The maximum amount of space of page-file storage used by the
    rendering process.

*Peak paged pool usage* (platform dependent):
:   The maximum amount of paged pool used by the rendering
    process.

This resource usage summary is useful for timing renders as well
as monitoring memory usage. For example, when the system memory
is low the operating system may undergo excessive virtual memory
paging ("thrashing"). This is something that should generally be
avoided, as shown by the wall clock time in the summary below
generated for the same scene above, rendered in a low memory
situation. Note the number of page faults, and compare the
maximum resident memory with the memory allocated by the
renderer.

> ```
>        Memory:        50.41 MB
>        Real time:     40:04
>        User time:     13:45
>        Sys time:      00:29
>        Max resident mem: 35.94 MB
>        Page faults: 24609,  Page reclaims: 47207
> ```

<a id="timingSummary"></a>

#### Timing Summary

The timing summary portion of the XML statistics displays
information about where the time went in the major subsystems of
the renderer. It summarizes on a single page all the timing
information collected, and will typically look like the
following:

> <table>
> <tbody>
> <tr>
> <td><br/>
> </td>
> <td>Elapsed</td>
> <td><br/>
> </td>
> <td>User</td>
> <td><br/>
> </td>
> <td>System</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Total time</td>
> <td>16:06.2</td>
> <td><br/>
> </td>
> <td>27:14.6</td>
> <td><br/>
> </td>
> <td>0:34.0</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#time_proc">All procedurals</a></td>
> <td>0:06.1</td>
> <td><br/>
> </td>
> <td>0:05.3</td>
> <td><br/>
> </td>
> <td>0:00.2</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>./menger.so</td>
> <td>0:06.1</td>
> <td><br/>
> </td>
> <td>0:05.3</td>
> <td><br/>
> </td>
> <td>0:00.2</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>All shading</td>
> <td>52:00.7</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Displacement shading time</td>
> <td>1:06.9</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Surface shading time</td>
> <td>48:23.9</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Atmosphere shading time</td>
> <td>0:00.0</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Light shading time</td>
> <td>5:18.7</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Reyes shading</td>
> <td>28:35.9</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Displacement shading time</td>
> <td>0:26.9</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Surface shading time</td>
> <td>27:11.9</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Atmosphere shading time</td>
> <td>0:00.0</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Light shading time</td>
> <td>1:20.6</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Ray hit shading</td>
> <td>23:24.8</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Displacement shading time</td>
> <td>0:40.0</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Surface shading time</td>
> <td>21:12.0</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Atmosphere shading time</td>
> <td>0:00.0</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Light shading time</td>
> <td>3:58.0</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Total texture3d() time</td>
> <td>0:00.0</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Brick read time</td>
> <td>0:00.0</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Texture</td>
> <td>0:37.2</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> </tbody>
> </table>

<a id="time_proc"></a>*All procedurals*:
:   Total time spent executing user procedurals ([RiProcedural](../../section-5/#RiProcedural)). This
    category is followed by time reported on a per-procedural
    basis.

<a id="memorySummary"></a>

#### Memory Summary

The memory summary gives detailed information on the current and
peak amount of memory allocated on the heap by different aspects
of the renderer.

> <table>
> <tbody>
> <tr>
> <td><br/>
> </td>
> <td>Peak MB</td>
> <td><br/>
> </td>
> <td>Current MB</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_trace">Ray accelerator memory</a></td>
> <td>55.31</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_trace">Traceable prim memory</a></td>
> <td>41.23</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_gut">GUT caches</a></td>
> <td>119.98</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Shaded curve memory</td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_gs">GSM memory</a></td>
> <td>0.01</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_grid">Grid memory</a></td>
> <td>37.65</td>
> <td><br/>
> </td>
> <td>3.22</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_gprim">GPrim memory</a></td>
> <td>52.81</td>
> <td><br/>
> </td>
> <td>-0.01</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_gs">Static GOP memory</a></td>
> <td>0.96</td>
> <td><br/>
> </td>
> <td>0.01</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_gs">Dynamic GOP memory</a></td>
> <td>20.57</td>
> <td><br/>
> </td>
> <td>0.02</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_stitch">Crack reduction memory</a></td>
> <td>2.08</td>
> <td><br/>
> </td>
> <td>2.08</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_vvector">Vertex vector memory</a></td>
> <td>24.38</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_vvector">Vertex vector overhead memory</a></td>
> <td>0.72</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_subdiv">Catmull-Clark subdivision memory</a></td>
> <td>330.23</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_subdiv">Loop subdivision memory</a></td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_trim">Trim curve memory</a></td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_trim">Trim data memory</a></td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Total shading storage</td>
> <td>6.82</td>
> <td><br/>
> </td>
> <td>6.63</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Shader definition storage</td>
> <td>0.99</td>
> <td><br/>
> </td>
> <td>0.99</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Shader tag storage</td>
> <td>0.24</td>
> <td><br/>
> </td>
> <td>0.12</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Shader argument storage</td>
> <td>0.59</td>
> <td><br/>
> </td>
> <td>0.59</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Shader instance storage</td>
> <td>0.50</td>
> <td><br/>
> </td>
> <td>0.50</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Vertex instance storage</td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Executable storage</td>
> <td>0.38</td>
> <td><br/>
> </td>
> <td>0.38</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Local storage</td>
> <td>4.11</td>
> <td><br/>
> </td>
> <td>4.05</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_vp">Visible points storage</a></td>
> <td>0.71</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_mp">VP shading memory</a></td>
> <td>11.33</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_mp">Brick location table memory</a></td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_mp">Brick map octree memory</a></td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_mp">Texture cache</a></td>
> <td>10.01</td>
> <td><br/>
> </td>
> <td>10.01</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td><a href="#mem_mp">Deep shadow cache</a></td>
> <td>21.01</td>
> <td><br/>
> </td>
> <td>21.01</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> <tr>
> <td>Arbitrary output variable (AOV) storage</td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td>0.00</td>
> <td><br/>
> </td>
> <td colspan="0"><br/>
> </td>
> </tr>
> </tbody>
> </table>

<a id="mem_trace"></a>*Ray accelerator, Traceable prim*:
:   Memory needed to maintain acceleration data structures for ray
    tracing. This memory is generally proportional to the amount
    of geometry visible to ray tracing.

<a id="mem_gut"></a>*GUT caches*:
:   Memory devoted to tessellation caches for ray tracing. This
    memory is a fixed cost per thread, and the amount dedicated to
    the cache can be controlled with [Option
    "limits" "int geocachememory"](../../quickref/options/#Ray.Tracing.Options).

*<a id="mem_gprim"></a>GPrim*:
:   Memory allocated to store geometric primitive information,
    exclusive of vertex variable information and extra subdivision
    overhead.

*<a id="mem_gs"></a>GSM and GOP*:
:   Memory allocated to store graphics state
    information.

*<a id="mem_trim"></a>Trim curve and data*:
:   Trim curves store the trim definition as defined with
    RiTrimCurve at parsing time. Trim data is generated
    at render time to determine which micropolygons are will be
    affected by trim curves.

*<a id="mem_vvector"></a>Vertex vectors*:
:   Memory for vertex vectors, which store vertex variables
    (including P and user-defined variables) associated with
    primitives.

*<a id="mem_grid"></a>Grids*:
:   Memory allocated for grids (two-dimensional arrays of
    micropolygons which are shaded in parallel).

*<a id="mem_stitch"></a>Crack reduction memory*:
:   Memory allocated for stitching (used for [crack elimination](https://hradec.com/ebooks/CGI/RPS_13.5/administration/release_notes/prman/rnotes-3.9.html#cracks) in
    single primitives).

*<a id="mem_subdiv"></a>Catmull-Clark, Loop subdivision memory*:
:   Due to the nature of subdivision, the memory requirements of
    subdivision surfaces are generally higher than that of other
    primitive types. This category tracks the memory usage over
    and above that which is normally tracked in the GPrim memory
    category.

*Texture cache*:
:   Memory associated with the texture system. Most of this is
    reserved for caching textures read from disk. The maximum
    amount of memory in the cache can be controlled by setting the
    "texturememory" limit; for example, in this
    particular scene, it was set with the following RIB statement:

    ```
        Option "limits" "texturememory" [20480]
    ```

    See the [PRMan Options](../../quickref/options/#limits_texturememory)
    section of the User Manual for more details.

*Deep shadow cache*:
:   Memory associated with the deep shadow system. Most of this is
    reserved for caching deep shadows read from disk. The maximum
    amount of memory in the cache can be controlled by setting the
    "deepshadowtiles" limit;
    See the [PRMan Options](../../quickref/options/#limits_texturememory)
    section of the User Manual for more details.

*<a id="mem_vp"></a>Visible points*:
:   Memory associated with each subpixel z-buffer sample. This
    includes color, opacity, and depth information about the
    micropolygons overlapping the sample, sorted by depth; these
    are composited together to compute the final color of the
    pixel. The amount of memory devoted to visible point memory
    is directly related to the [pixel
    samples](../../section-4/#RiPixelSamples) setting, the [size of
    the bucket](../../quickref/options/#limits_bucketsize), and the amount of transparent geometry in the
    scene. The effect of the latter may be mitigated through usage
    of the [opacity
    culling option](../../quickref/options/#limits_othreshold).

*<a id="mem_mp"></a>Micropolygons*:
:   Memory needed for allocating micropolygons. This category is
    especially important to monitor when dealing with issues such
    as displacement bounds that are too loose. If memory in
    micropolygons becomes an issue, it may be mitigated through
    the use of the [micropolygon
    caching](../../quickref/options/#mpcache) option.

The memory breakdown is useful when tweaking the various knobs
in the renderer in order to trade off memory against speed
against quality. Lowering the shading rate will improve quality
at the expense of more micropolygons (and more memory needed to
store them). Raising the bucket and grid sizes directly
increases memory usage, but increases the renderer's efficiency,
up to a point.
[Appnote #3](../an-03/) provides more information
on these tradeoffs.

<a id="geometry"></a>

#### Geometry Statistics

The geometry statistics present detailed information about some
of the geometry types handled by PRMan, as well as some
information about diced grid sizes and vertex vectors (data
structures which store vertex variables associated with
primitives).

<table>
<tbody>
<tr>
<td>Range<br/>
</td>
<td>Current<br/>
</td>
<td><br/>
</td>
<td>Total<br/>
</td>
<td><br/>
</td>
<td>Peak<br/>
</td>
<td><br/>
</td>
<td>Average<br/>
</td>
<td><br/>
</td>
<td>Number<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#geom_gridsize">Grid size</a><br/>
</td>
<td>430<br/>
</td>
<td><br/>
</td>
<td>82933723<br/>
</td>
<td><br/>
</td>
<td>867<br/>
</td>
<td><br/>
</td>
<td>5.45<br/>
</td>
<td><br/>
</td>
<td>15222285<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Vertex vector count<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td>10212<br/>
</td>
<td><br/>
</td>
<td>9406<br/>
</td>
<td><br/>
</td>
<td>1.00<br/>
</td>
<td><br/>
</td>
<td>10212<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#geom_gridsize">Grids allocated</a><br/>
</td>
<td>15222285<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#geom_proc">Procedurals created</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#geom_proc">Procedurals expanded</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

*<a id="geom_gridsize"></a>Grid size, Grids allocated*:
:   Statistics about the number and sizes of the diced grids in
    PRMan. The maximum size of diced grids is controlled by [Option
    "limits" "gridsize"](../../quickref/options/#limits_gridsize).

*<a id="geom_proc"></a>Procedurals created, Procedurals expanded*:
:   The number of [RiProcedural](../../section-5/#RiProcedural)s
    that are created, and the number of those that are expanded
    due to bounding box intersection or visibility.

<a id="reyes"></a>

#### Reyes Rendering Statistics

The Reyes rendering statistics shows general information about
the Reyes algorithm used by PRMan.

<table>
<tbody>
<tr>
<td><a href="#reyes_gprimextract">Gprims extracted from buckets</a><br/>
</td>
<td>552187<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Gprims found not to be visible<br/>
</td>
<td>205131<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#reyes_gridsbfculled">Grids backfaced culled</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Grids diced<br/>
</td>
<td>249128<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Grids shaded<br/>
</td>
<td>109952<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#reyes_gridpush">Grids pushed at least once</a><br/>
</td>
<td>18548<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#reyes_gridpush">Grids pushed more than once</a><br/>
</td>
<td>30367<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Grids culled during VP shade
loop<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#reyes_gridsbfculled">Points in backface culled grids</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Points in diced grids<br/>
</td>
<td>12975494<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Grids disp shaded before
pre-hide<br/>
</td>
<td>1651039<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Points in shaded grids<br/>
</td>
<td>8513282<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#reyes_gridpush">Number of grid pushes</a><br/>
</td>
<td>54438<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#reyes_gridpush">Diced grids pushed right</a><br/>
</td>
<td>29690<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#reyes_gridpush">Diced grids pushed down</a><br/>
</td>
<td>22014<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#reyes_gridpush">Diced grids pushed far down</a><br/>
</td>
<td>2734<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Number of extreme displacements<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Number of 'second sides'
rejected<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td>Backface culled<br/>
</td>
<td colspan="0">
<br/>
</td>
</tr>
<tr>
<td><a href="#reyes_frustum">Frustum culled</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>original<br/>
</td>
<td>3<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>split<br/>
</td>
<td>6180<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td>Placed in a bucket<br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>original<br/>
</td>
<td>4812<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>split<br/>
</td>
<td>392070<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>grid<br/>
</td>
<td>54438<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#reyes_frustum">Arbitrary clip planes culled</a><br/>
</td>
<td colspan="0">
<br/>
</td>
</tr>
<tr>
<td><a href="#reyes_occluded">Occlusion culled</a><br/>
</td>
<td colspan="0">
<div>
</div>
<table>
<tbody>
<tr>
<td>original<br/>
</td>
<td>218<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>split<br/>
</td>
<td>44136<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>grid<br/>
</td>
<td>5472<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#reyes_split">Normal split</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>original<br/>
</td>
<td>4351<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>split<br/>
</td>
<td>94923<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#reyes_diced">Diced into a grid</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>original<br/>
</td>
<td>243<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>split<br/>
</td>
<td>253011<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>grid<br/>
</td>
<td>49563<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#reyes_dicehist">Histogram of the size of diced grids</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>2<br/>
</td>
<td>4<br/>
</td>
<td>8<br/>
</td>
<td>16<br/>
</td>
<td>32<br/>
</td>
<td>64<br/>
</td>
<td>128<br/>
</td>
<td>256<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>3<br/>
</td>
<td>60573<br/>
</td>
<td>37538<br/>
</td>
<td>46598<br/>
</td>
<td>18798<br/>
</td>
<td>21133<br/>
</td>
<td>21353<br/>
</td>
<td>37082<br/>
</td>
<td>6050<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#reyes_shadedhist">Histogram of the size of shaded grids</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>2<br/>
</td>
<td>4<br/>
</td>
<td>8<br/>
</td>
<td>16<br/>
</td>
<td>32<br/>
</td>
<td>64<br/>
</td>
<td>128<br/>
</td>
<td>256<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>0<br/>
</td>
<td>118<br/>
</td>
<td>177<br/>
</td>
<td>460<br/>
</td>
<td>527<br/>
</td>
<td>1634<br/>
</td>
<td>7591<br/>
</td>
<td>30425<br/>
</td>
<td>6380<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
</tbody>
</table>

*<a id="reyes_gprimextract"></a>Gprims extracted*:
:   In PRMan, geometric primitives are placed in a list attached
    to the first bucket where it will matter, based on which
    buckets its bounding box overlaps. The "Gprims extracted"
    number indicates the number of times a geometric primitive is
    taken out of a bucket list.

*<a id="reyes_gridpush"></a>Grids pushed*:
:   If the primitive which is taken out of the list for a bucket
    can be determined to be invisible in that bucket, it is
    "pushed" forward to a future bucket for future
    processing. These may be pushed right or pushed down,
    depending on factors such as displacement bounds or motion blur.

*<a id="reyes_gridbfculled"></a>Grids backface culled, Points in backface culled grids*:
:   The number of grids that can be backface culled (have Sides 1
    and face away from the camera). This only counts the geometry
    that have to be diced before backface culling can take place;
    most geometry types can do the determination before dicing.

*<a id="reyes_frustum"></a>Frustum box, Arbitrary clip planes culled*:
:   Geometric primitives undergo checks against the viewing
    frustum and arbitrary clip planes. Ones that lie completely
    outside the frustum or outside the arbitrary clipping planes
    are culled, while ones that are completely inside the regions
    of interest can be optimized against further checks. The
    categories listed here describe the "source" of the geometry
    (high level geometry, geometry that was created from splits,
    geometry created by procedurals, intermediate grid
    representations).

*<a id="reyes_occluded"></a>Occlusion culled*:
:   Geometric primitives which are entirely behind opaque geometry
    can undergo occlusion culling, and be removed early on. Scenes
    with highly transparent geometry do not lend themselves to
    much occlusion culling, and consequently can take much longer
    to render. The categories listed here describe the "source" of
    the geometry (high level geometry, geometry that was created
    from splits, geometry created by procedurals, intermediate
    grid representations).

*<a id="reyes_split"></a>Normal split*:
:   In the REYES algorithm, geometry which is not "flat" and can't
    be diced directly will undergo splitting. This statistic
    measures the amount of splitting that occurs. The categories
    listed here describe the "source" of the geometry undergoing
    splitting (high level geometry, geometry that was itself
    created from splits, geometry created by procedurals,
    intermediate grid representations).

*<a id="reyes_diced"></a>Diced into a grid*:
:   In the REYES algorithm, geometry which is "flat" will be diced
    into a "grid" (an aggregate of micropolygons). This statistic
    measures the amount of dicing that occurs. The categories
    listed here describe the "source" of the geometry undergoing
    splitting (high level geometry, geometry that was created from
    splits, geometry created by procedurals, intermediate grid
    representations that will be "rediced").

*<a id="reyes_dicehist"></a>Histogram of the size of diced grids*:
:   This histogram displays the number of points in all diced
    grids, where each grid corresponds to one piece of flat
    geometry. This should not be confused with the number of
    points in shaded grids.

*<a id="reyes_shadedhist"></a>Histogram of the size of shaded grids*:
:   This histogram displays the number of points in all shaded
    aggregate grids. Due to combined shading, each shaded grid may
    actually correspond to multiple pieces of geometry; hence,
    this number should not be confused with the number of points
    in diced grids (above).

<a id="hider"></a>

#### Hider Statistics

<table>
<tbody>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Range<br/>
</td>
<td>Current<br/>
</td>
<td><br/>
</td>
<td>Total<br/>
</td>
<td><br/>
</td>
<td>Peak<br/>
</td>
<td><br/>
</td>
<td>Average<br/>
</td>
<td><br/>
</td>
<td>Number<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#hider_vp">Visible points contributing to image</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td>1.10723e+007<br/>
</td>
<td><br/>
</td>
<td>6.66829e+006<br/>
</td>
<td><br/>
</td>
<td>1.00<br/>
</td>
<td><br/>
</td>
<td>1.10723e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Gprims occlusion culled<br/>
</td>
<td>48359<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Micro-polygons occlusion
culled<br/>
</td>
<td>2806901<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Micro-polygons created<br/>
</td>
<td>7107490<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Micro-polygons needing to be
split<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Micro-polygons frustum culled<br/>
</td>
<td>96194<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Micro-polygons back faced
culled<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Micro-polygons trim culled<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Visible points occlusion
culled<br/>
</td>
<td>2.17364e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Visible points opacity culled<br/>
</td>
<td>1.00724e+006<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Visible points with wrong LOD<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#hider_mp_hittest">Samples that hit a micro-polygon</a><br/>
</td>
<td>1.10723e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#hider_mp_hittest">Samples that missed a micro-polygon</a><br/>
</td>
<td>3.05916e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><a href="#hider_depth_histogram">Histogram of the depth of
visible points</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>1<br/>
</td>
<td>2<br/>
</td>
<td>3<br/>
</td>
<td>4<br/>
</td>
<td>5<br/>
</td>
<td>6<br/>
</td>
<td>7<br/>
</td>
<td>8<br/>
</td>
<td>9<br/>
</td>
<td>10<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>8228856<br/>
</td>
<td>1169656<br/>
</td>
<td>106399<br/>
</td>
<td>32374<br/>
</td>
<td>3810<br/>
</td>
<td>4416<br/>
</td>
<td>1272<br/>
</td>
<td>85<br/>
</td>
<td>29<br/>
</td>
<td>5<br/>
</td>
<td>2<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
</tbody>
</table>

*<a id="hider_vp"></a>Visible points contributing to image*:
:   A visible point contains information associated with each
    subpixel z-buffer sample. This includes color, opacity, and
    depth information about the micropolygons overlapping the
    sample, sorted by depth; these are composited together to
    compute the final color of the pixel. The number of visible
    points is directly related to the [pixel
    samples](../../section-4/#RiPixelSamples) setting, the [size of
    the bucket](../../quickref/options/#limits_bucketsize), and the amount of transparent geometry in the
    scene. The effect of the latter may be mitigated through usage
    of the [opacity
    culling option](../../quickref/options/#limits_othreshold).

*<a id="hider_depth_histogram"></a>Histogram of the depth of visible points*:
:   Each subpixel sample in the render keeps track of a list of
    visible points, since a subpixel sample can overlap multiple
    micropolygons. This histogram displays the length of all of
    these lists. Usually these lists are small (1 or so) after
    backface culling, although if there is transparency in the
    scene, the lists can be larger - these visible points will
    need to be composited together for the final subpixel
    value. The length of the lists may be shortened through usage
    of the [opacity
    culling option](../../quickref/options/#limits_othreshold).

*<a id="hider_mp_hittest"></a>Samples that hit/missed a micro-polygon*:
:   After micropolygons are shaded, they are tested against pixel
    subsamples to determine visible point information. These two
    statistics measure the hit and miss rate of sampling.

<a id="shading"></a>

#### Shading Statistics

<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>All shading<br/>
</td>
<td>52:00.7<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Surface shading time<br/>
</td>
<td>48:23.9<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Light shading time<br/>
</td>
<td>5:18.7<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Displacement shading time<br/>
</td>
<td>1:06.9<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Atmosphere shading time<br/>
</td>
<td>0:00.0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Atmosphere shading time<br/>
</td>
<td>0:00.0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Executable storage<br/>
</td>
<td>0.38<br/>
</td>
<td><br/>
</td>
<td>0.38<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Local storage<br/>
</td>
<td>4.11<br/>
</td>
<td><br/>
</td>
<td>4.05<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Range<br/>
</td>
<td>Current<br/>
</td>
<td><br/>
</td>
<td>Total<br/>
</td>
<td><br/>
</td>
<td>Peak<br/>
</td>
<td><br/>
</td>
<td>Average<br/>
</td>
<td><br/>
</td>
<td>Number<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Points shaded<br/>
</td>
<td>1214<br/>
</td>
<td><br/>
</td>
<td>52706790<br/>
</td>
<td><br/>
</td>
<td>2025<br/>
</td>
<td><br/>
</td>
<td>4.22<br/>
</td>
<td><br/>
</td>
<td>12498766<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Points trimmed<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

**displacement shaders**

<table>
<tbody>
<tr>
<td>Lunar_Bump_0<br/>
</td>
<td colspan="0">
<div>
<div>
<div>
<div>Full shader name<br/>
</div>
<div>rmanshader/Lunar_Bump_0<br/>
</div>
<div><br/>
</div>
<div colspan="0"><br/>
</div>
</div>
</div>
</div>
<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Lunar_Bump_0<br/>
</td>
<td>0:50.1<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Points shaded<br/>
</td>
<td>862566<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
</td></tr>
</tbody>
</table>

**surface shaders**

<table>
<tbody>
<tr>
<td>visindirectsurf<br/>
</td>
<td colspan="0">
<div>
<div>
<div>
<div>Full shader name<br/>
</div>
<div>visindirectsurf<br/>
</div>
<div><br/>
</div>
<div colspan="0"><br/>
</div>
</div>
</div>
</div>
<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>visindirectsurf<br/>
</td>
<td>24:45.6<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Points shaded<br/>
</td>
<td>8981066<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
</td>
</tr>
<tr>
<td>Chromium_FX<br/>
</td>
<td colspan="0">
<div>
<div>
<div>
<div>Full shader name<br/>
</div>
<div>rmanshader/Chromium_FX<br/>
</div>
<div><br/>
</div>
<div colspan="0"><br/>
</div>
</div>
</div>
</div>
<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Chromium_FX<br/>
</td>
<td>5:46.0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Points shaded<br/>
</td>
<td>14396203<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<br/>
</tbody>
</table>

**atmosphere shaders**

**light shaders**

<table>
<tbody>
<tr>
<td>skylight<br/>
</td>
<td colspan="0">
<div>
<div>
<div>
<div>Full shader name<br/>
</div>
<div>rmanshader/skylight<br/>
</div>
<div><br/>
</div>
<div colspan="0"><br/>
</div>
</div>
</div>
</div>
<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>skylight<br/>
</td>
<td>5:16.2<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Points shaded<br/>
</td>
<td>27602960<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
</tbody>
</table>

<a id="rayAccel"></a>

#### Ray Accelerator Statistics

This section of the XML statistics displays information about
the ray acceleration data structures used by the renderer.

<table>
<tbody>
<tr>
<td><a href="#ra_tprim">Traceable prims</a><br/>
</td>
<td>4815<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#ra_postprim">Prims after splits</a><br/>
</td>
<td>414342<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Disabled prims<br/>
</td>
<td>97356<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#ra_totalrays">Total rays</a><br/>
</td>
<td>28413112<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#ra_bboxtests">BBox tests</a><br/>
</td>
<td>3462933030<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Re-bbox nodes<br/>
</td>
<td>13362599<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Re-bbox prims<br/>
</td>
<td>550855<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#ra_primtests">Primitive tests</a><br/>
</td>
<td>105832198<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#ra_primtests">Primitive hits</a><br/>
</td>
<td>27350862<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#ra_usefulhits">Useful hits</a><br/>
</td>
<td>18665356<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#ra_raycont">Ray continuations</a><br/>
</td>
<td>17080<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#ra_raylength">Total ray length</a><br/>
</td>
<td>1.50192e+010<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><a href="#ra_primbytype">Primitive tests by type</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>sphere<br/>
</td>
<td>14329248<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>nurb<br/>
</td>
<td>30538890<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>curve<br/>
</td>
<td>2985979<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>points<br/>
</td>
<td>3000209<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>implicit<br/>
</td>
<td>891635<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>catmarkface<br/>
</td>
<td>25111095<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>bsplinepatch<br/>
</td>
<td>28975142<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#ra_primbytype">Primitive hits by type</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>sphere<br/>
</td>
<td>14329248<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>nurb<br/>
</td>
<td>4844432<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>curve<br/>
</td>
<td>167339<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>points<br/>
</td>
<td>77806<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>implicit<br/>
</td>
<td>197243<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>catmarkface<br/>
</td>
<td>3246764<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>bsplinepatch<br/>
</td>
<td>4488030<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#ra_raybytype">Rays by type</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>specular<br/>
</td>
<td>1.81523e+006<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>diffuse<br/>
</td>
<td>1.23656e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>transmission<br/>
</td>
<td>1.42323e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#ra_raydepth">Ray depth histogram</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>2<br/>
</td>
<td>3<br/>
</td>
<td>4<br/>
</td>
<td>5<br/>
</td>
<td>6<br/>
</td>
<td>7<br/>
</td>
<td>8<br/>
</td>
<td>9<br/>
</td>
<td>9<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>27386632<br/>
</td>
<td>1026480<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
</tbody>
</table>

*<a id="ra_tprim"></a>Traceable prims*:
:   The count of high level primitives in the scene that are visible to ray tracing.

*<a id="ra_postprim"></a>Prims after splits*:
:   The count of primitives (after all splits) in the scene that are visible to ray tracing.

*<a id="ra_totalrays"></a>Total rays*:
:   The total number of rays fired during ray tracing.

*<a id="ra_bboxtests"></a>BBox tests*:
:   The total number of bounding boxes tested during ray tracing.
    Generally, this is the dominating cost in ray tracing.

*<a id="ra_primtests"></a>Primitive tests and hits*:
:   The total number of tests and successful hits of geometric
    primitives during ray tracing. Generally, this number should
    be much lower than the number of bounding box tests.

*<a id="ra_usefulhits"></a>Useful hits*:
:   The number of primitive hits that are "useful", in the sense
    that the hit object was opaque enough to be counted as an
    actual hit. The hit object's opacity and the [shading
    hit-mode attributes](../../quickref/attributes/#shade_hitmode) have a direct control over this
    statistic.

*<a id="ra_raycont"></a>Ray continuations*:
:   The number of trace or gather rays that are fired due to
    continuation through partially transparent surfaces. Directly
    controlled by [Option
    "trace" "int continuationbydefault"](../../quickref/options/#Ray.Tracing.Options).

*<a id="ra_raylength"></a>Total ray length*:
:   The sum length of all rays fired in the system.

*<a id="ra_primbytype"></a>Primitive tests, hits by type*:
:   The total number of tests and successful hits of geometric
    primitives during ray tracing, broken down by the type of primitive.

*<a id="ra_raybytype"></a>Rays by type*:
:   The total number of rays fired during ray tracing, broken down
    by ray type. The ray types are determined by the shadeop being
    used (occlusion, gather, trace, etc) and the width of the cone
    used in the shadeop.

*<a id="ra_raydepth"></a>Rays depth histogram*:
:   This histogram breaks down the depths of all rays in the
    system. A scene with very many shiny objects may exhibit a
    histogram with many deep rays, whereas a scene with only a
    single level of occlusion may exhibit a histogram with rays
    only at depth one. The histogram may be directly tweaked via
    the use of [Attribute
    "trace" "maxdiffusedepth" and "maxspeculardepth"](../../quickref/attributes/#5.13.Trace) as well as
    [Option
    "trace" "maxdepth"](../../quickref/options/#Ray.Tracing.Options).

<a id="rayGprim"></a>

#### Ray Geometry Statistics

This section of the XML statistics displays information about
ray tracing, specifically in its handling of the geometry in the
scenes rendered.

<table>
<tbody>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#rg_hemisamps">Hemisphere samplings</a><br/>
</td>
<td>83943<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#rg_hemistores">Stored HSRs</a><br/>
</td>
<td>83943<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#rg_trihitandtest">Triangle hit tests</a><br/>
</td>
<td>99193670<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#rg_trihitandtest">Triangle hits</a><br/>
</td>
<td>13024998<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#rg_blphitandtest">Flat BLP hit tests</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#rg_blphitandtest">Flat BLP hits</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#rg_blphitandtest">Curved BLP hit tests</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#rg_blphitandtest">Curved BLP hits</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#rg_sides">Rejected hits due to Sides 1</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>NURB hits<br/>
</td>
<td>4844432<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>NURB hits that were trimmed<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Catmark grid cache hits<br/>
</td>
<td>1015753<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Catmark grid cache misses<br/>
</td>
<td>542182<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td><a href="#rg_gutcold">GUT cache cold tessellations</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>firstTessellationsSum_0<br/>
</td>
<td>475867<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>firstTessellationsSum_1<br/>
</td>
<td>331866<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>firstTessellationsSum_2<br/>
</td>
<td>153865<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#rg_gut">GUT cache lookups</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>lookupsSum_0<br/>
</td>
<td>1.49628e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>lookupsSum_1<br/>
</td>
<td>1.67528e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>lookupsSum_2<br/>
</td>
<td>5.4934e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#rg_gut">GUT cache hits</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>hitsSum_0<br/>
</td>
<td>1.42927e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>hitsSum_1<br/>
</td>
<td>1.5785e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>hitsSum_2<br/>
</td>
<td>5.41903e+007<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td><a href="#rg_gut">GUT cache misses</a><br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>missesSum_0<br/>
</td>
<td>670079<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>missesSum_1<br/>
</td>
<td>967746<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>missesSum_2<br/>
</td>
<td>743687<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
</tbody>
</table>

*<a id="rg_hemisamps"></a>Hemisphere samplings*:
:   The number of points where a hemisphere sampling is done for
    computation of ambient occlusion and/or indirect diffuse illumination.

*<a id="rg_hemistores"></a>Stored HSRs*:
:   The number of points where hemisphere sampling results are stored
    (and possibly shared).

*<a id="rg_trihitandtest"></a>Triangle hit tests and hits*:
:   The number of triangle tests and successful intersections that
    occur during ray tracing. Most curved geometry is ultimately
    hit tested as triangles.

*<a id="rg_blphitandtest"></a>Flat and Curved BLP hit tests and hits*:
:   The number of bilinear patch tests and successful
    intersections that occur during ray tracing. Patch "bilinear"
    and Polygons are hit tested as either flat or curved bilinear
    patches.

*<a id="rg_sides"></a>Rejected hits due to Sides 1*:
:   The number of successful intersections that are rejected due
    to intersection on the wrong side of objects marked with Sides
    1.

*<a id="rg_gutcold"></a>GUT cache cold tessellations*:
:   The number of compulsory tessellations that occur when
    accessing the tessellation cache used for ray tracing of
    curved surfaces. A compulsory tessellation can not be avoided
    by resizing of the GUT cache. This statistic is collected for
    each of the three levels of the tessellation cache.

*<a id="rg_gut"></a>GUT cache lookups, hits, misses*:
:   The GUT cache refers to the cache used to store tessellations
    of curved geometry. Since these are generally impossible to
    store for all geometry entirely in memory, PRMan uses a
    multi-level caching scheme. The statistics gathered here
    relate to the efficacy of the tessellation cache. If the cache
    misses begin to dominate the number of lookups, it indicates
    that the amount of geometry in the scene or the incoherency of
    the rays are too much for the GUT cache size. This will lead
    to slowdowns in ray tracing performance. The size of the GUT
    cache can be adjusted by changing [Option
    "limits" "int geocachememory"](../../quickref/options/#Ray.Tracing.Options).

<a id="dispBound"></a>

#### Unusual Displacements

This section of the XML statistics displays information about
unusual displacements encountered during the render.

<table>
<tbody>
<tr>
<td>Disp<br/>
</td>
<td>Bound<br/>
</td>
<td>Ratio<br/>
</td>
<td>Object/Shaders<br/>
</td>
</tr>
<tr>
<td>2.107<br/>
</td>
<td>1.347<br/>
</td>
<td>1.564<br/>
</td>
<td>|group80|nurbsSphere1|nurbsSphereShape1<br/>
displacement: rmanshader/Lunar_Bump_0<br/>
<br/>
</td>
</tr>
<tr>
<td>4.626<br/>
</td>
<td>3.596<br/>
</td>
<td>1.286<br/>
</td>
<td>|group80|nurbsSphere4|nurbsSphereShape4<br/>
displacement: rmanshader/Combine_2_0<br/>
<br/>
</td>
</tr>
<tr>
<td>15.640<br/>
</td>
<td>13.400<br/>
</td>
<td>1.167<br/>
</td>
<td>|group81|nurbsSphere4|nurbsSphereShape4<br/>
displacement: rmanshader/Combine_2_0<br/>
<br/>
</td>
</tr>
</tbody>
</table>

Geometry which undergoes displacement typically requires a [displacement
bound](../../quickref/attributes/#displacementbound) to be set. If the magnitude of this displacement falls
far below the displacement bound, it is generally being
inefficiently rendered both in speed and in memory. On the other
hand, if the magnitude of displacement is above the displacement
bound, this may lead to tearing artifacts. Geometry whose
displacement is in one of these two categories is reported in
these statistics. The table consists of the amount of
displacement, the displacement bound, and the ratio of
displacement to bound, as well as the [name
identifier](../../quickref/attributes/#identifier_name) and the shaders bound to the geometry. The
verbosity of this table is controlled by [Options "stats"
"displace\_ratios"](../../quickref/options/#stats).

<a id="texture"></a>

#### Texture Statistics

PRMan uses a very efficient texturing system which brings in
texture data from disk only when necessary. Texture data is
brought in as tiles which are stored in a cache, and organized
to optimize cache hit rates. Detailed information about the
operation of the cache is printed in a table similar to the
following.

<a id="texture.cache"></a>

##### Texture cache

<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Read<br/>
</td>
<td>0:20.1<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Decompress<br/>
</td>
<td>0:03.0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Memory<br/>
</td>
<td>Peak MB<br/>
</td>
<td><br/>
</td>
<td>Current MB<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Cache size<br/>
</td>
<td>10.01<br/>
</td>
<td><br/>
</td>
<td>10.01<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Max tiles<br/>
</td>
<td>2560<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Num tiles used<br/>
</td>
<td>2560<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Lookups<br/>
</td>
<td>116461473<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Hits<br/>
</td>
<td>116413284<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Misses<br/>
</td>
<td>48189<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Bytes read<br/>
</td>
<td>80591653<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

*Read*:
:   The time taken to read tiles from disk that are not found in the cache.

*Decompress*:
:   The time taken to decompress tiles read from disk.

*Cache size*:
:   The size, in bytes, of the cache.

*Max tiles*:
:   The maximum number of tiles allowed.

*Num tiles*:
:   The number of tiles actually used.

*Lookups*:
:   The number times a tile is requested from the cache.

*Hits*:
:   The number times a requested tile is found.

*Misses*:
:   The number times a requested tile is not found.

*Bytes read*:
:   The number of bytes read from disk. Because of compression,
    this is typically smaller than the number of misses times the
    size of a tile.

<a id="texture.cache"></a>

##### Texture filtering

<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Filtering time<br/>
</td>
<td>0:00.5<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Requests<br/>
</td>
<td>74959<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Samples<br/>
</td>
<td>1075543<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<td># samples per request<br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>2<br/>
</td>
<td>4<br/>
</td>
<td>8<br/>
</td>
<td>16<br/>
</td>
<td>32<br/>
</td>
<td>64<br/>
</td>
<td>128<br/>
</td>
<td>256<br/>
</td>
<td>512<br/>
</td>
<td>1024<br/>
</td>
<td>2048<br/>
</td>
<td>4096<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>0<br/>
</td>
<td>5525<br/>
</td>
<td>20587<br/>
</td>
<td>43167<br/>
</td>
<td>4189<br/>
</td>
<td>992<br/>
</td>
<td>268<br/>
</td>
<td>80<br/>
</td>
<td>26<br/>
</td>
<td>86<br/>
</td>
<td>31<br/>
</td>
<td>8<br/>
</td>
<td>0<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tbody>
</table>

<table>
<tbody>
<tr>
<td>Max filter width<br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>1<br/>
</td>
<td>2<br/>
</td>
<td>3<br/>
</td>
<td>4<br/>
</td>
<td>5<br/>
</td>
<td>6<br/>
</td>
<td>7<br/>
</td>
<td>8<br/>
</td>
<td>9<br/>
</td>
<td>10<br/>
</td>
<td>11<br/>
</td>
<td>12<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>0<br/>
</td>
<td>5525<br/>
</td>
<td>12035<br/>
</td>
<td>44018<br/>
</td>
<td>2676<br/>
</td>
<td>4547<br/>
</td>
<td>939<br/>
</td>
<td>1440<br/>
</td>
<td>657<br/>
</td>
<td>975<br/>
</td>
<td>244<br/>
</td>
<td>328<br/>
</td>
<td>1575<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
</tbody>
</table>

*Filtering time*:
:   Time spent in texture filtering. This includes the time spent reading data from disk.

*Requests*:
:   The number of points textured.

*Samples*:
:   The number of texels used to create filtered values.

*# samples per request*:
:   A histogram of the number of texels used to create each filtered value. This gives
    an idea of the average area of filter footprints.

*max filter width*:
:   The largest dimension, in texels, of a filter footprint.

<a id="texture.cache"></a>

##### Environment filtering

Environment filtering stats follow the same format as texture filtering.

<a id="texture.cache"></a>

##### Shadow filtering

Shadow filtering stats follow the same format as texture filtering.

<a id="texture.cache"></a>

##### Soft shadow filtering

<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>filtering time<br/>
</td>
<td>0:00.0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Line walks<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Surf Samps<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Hi Res Hits<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Num Same Hits Blck<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Num Same Hits Clr<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Max Hit Pt List Size<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Total Hit Pt List Size<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Num Warp Iterations<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td>depth of minmax
accesses<br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>1<br/>
</td>
<td>2<br/>
</td>
<td>3<br/>
</td>
<td>4<br/>
</td>
<td>5<br/>
</td>
<td>6<br/>
</td>
<td>7<br/>
</td>
<td>8<br/>
</td>
<td>9<br/>
</td>
<td>10<br/>
</td>
<td>11<br/>
</td>
<td>12<br/>
</td>
<td>13<br/>
</td>
<td>14<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td># minmax drawn<br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>2<br/>
</td>
<td>4<br/>
</td>
<td>8<br/>
</td>
<td>16<br/>
</td>
<td>32<br/>
</td>
<td>64<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
</tbody>
</table>

*Filtering time*:
:   Time spent in doft shadow filtering. This includes the time spent reading data from disk.

*Line walks*:

*Surf sampls*:

*Hi res hits*:

*Num Same Hits Blk*:

*Num Same Hits Clr*:

*Max hit pt list size*:

*Total hit pt list size*:

*Num warp iterations*:

*depth of minmax accesses*:
:   A histogram of how far back the minmax accesses were.

*# minmax drawn*:
:   Histogram of how many minmax drawn.

<a id="texture.cache"></a>

##### Deep shadow cache

<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Read<br/>
</td>
<td>0:02.1<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Decompress<br/>
</td>
<td>0:20.3<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Memory<br/>
</td>
<td>Peak MB<br/>
</td>
<td><br/>
</td>
<td>Current MB<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Cache size<br/>
</td>
<td>21.01<br/>
</td>
<td><br/>
</td>
<td>21.01<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Max tiles<br/>
</td>
<td>66<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Num tiles used<br/>
</td>
<td>66<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Lookups<br/>
</td>
<td>9812609<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Hits<br/>
</td>
<td>9782910<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Misses<br/>
</td>
<td>29699<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Bytes read<br/>
</td>
<td>1652795551<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

*Read*:
:   The time taken to read tiles from disk that are not found in the cache.

*Decompress*:
:   The time taken to decompress tiles read from disk.

*Cache size*:
:   The size, in bytes, of the cache.

*Max tiles*:
:   The maximum number of tiles allowed.

*Num tiles*:
:   The number of tiles actually used.

*Lookups*:
:   The number times a tile is requested from the cache.

*Hits*:
:   The number times a requested tile is found.

*Misses*:
:   The number times a requested tile is not found.

*Bytes read*:
:   The number of bytes read from disk. Because of compression,
    this is typically smaller than the number of misses times the
    size of a tile.

<a id="texture.cache"></a>

##### Deep shadow filtering

<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Filtering time<br/>
</td>
<td>0:26.6<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Requests<br/>
</td>
<td>91026<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Analytic filters<br/>
</td>
<td>52225<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Sampled filters<br/>
</td>
<td>38801<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<td># samples per request<br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>2<br/>
</td>
<td>4<br/>
</td>
<td>8<br/>
</td>
<td>16<br/>
</td>
<td>32<br/>
</td>
<td>64<br/>
</td>
<td>128<br/>
</td>
<td>256<br/>
</td>
<td>512<br/>
</td>
<td>1024<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>91206<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tbody>
</table>

<table>
<tbody>
<tr>
<td>Max filter width<br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>1<br/>
</td>
<td>2<br/>
</td>
<td>3<br/>
</td>
<td>4<br/>
</td>
<td>5<br/>
</td>
<td>6<br/>
</td>
<td>7<br/>
</td>
<td>8<br/>
</td>
<td>9<br/>
</td>
<td>10<br/>
</td>
<td>11<br/>
</td>
<td>12<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>12103<br/>
</td>
<td>46<br/>
</td>
<td>251<br/>
</td>
<td>783<br/>
</td>
<td>1893<br/>
</td>
<td>4682<br/>
</td>
<td>9605<br/>
</td>
<td>11261<br/>
</td>
<td>8327<br/>
</td>
<td>6161<br/>
</td>
<td>5045<br/>
</td>
<td>4238<br/>
</td>
<td>26631<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
<tr>
<td>walk histogram<br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>2<br/>
</td>
<td>4<br/>
</td>
<td>8<br/>
</td>
<td>16<br/>
</td>
<td>32<br/>
</td>
<td>64<br/>
</td>
<td>128<br/>
</td>
<td>256<br/>
</td>
<td>512<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>10212024<br/>
</td>
<td>36641<br/>
</td>
<td>54962<br/>
</td>
<td>78956<br/>
</td>
<td>121239<br/>
</td>
<td>161539<br/>
</td>
<td>38008<br/>
</td>
<td>112297<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
</tbody>
</table>

*Filtering time*:
:   Time spent in deep shadow filtering. This includes the time spent reading data from disk.

*Requests*:
:   The number of points textured.

*Analytic filters*:
:   The number of filter requests computed using an optimized analytic filter.

*Sampled filters*:
:   The number of filter requests computed using the standard deep shadow filter.

*# samples per request*:
:   A histogram of the number of texels used to create each filtered value. This gives
    an idea of the average area of filter footprints.

*max filter width*:
:   The largest dimension, in texels, of a filter footprint.

*walk histogram*:
:   A histogram of how long the deep-pixel walks were.

<a id="brickmap"></a>

#### Brickmap Statistics

<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Total texture3d() time<br/>
</td>
<td>0:00.0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Brick read time<br/>
</td>
<td>0:00.0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Brick map lookups (texture3d() calls)<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Brick maps accessed<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Brick map header bytes read<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Bricks read<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Brick bytes read<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Brick cache lookups<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Brick cache hits<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Brick cache misses
(compulsory and capacity)<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Compulsory cache misses<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Capacity cache misses<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Size of each brick cache<br/>
</td>
<td>10485760<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Total size of the brick caches<br/>
</td>
<td>41943040<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Brick slots in brick caches<br/>
</td>
<td>3032<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Actual memory used by brick caches<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

<table>
<tbody>
<tr>
<td>Cache lookup levels<br/>
</td>
<td colspan="0">
<table>
<tbody>
<tr>
<td>0<br/>
</td>
<td>1<br/>
</td>
<td>2<br/>
</td>
<td>3<br/>
</td>
<td>4<br/>
</td>
<td>5<br/>
</td>
<td>6<br/>
</td>
<td>7<br/>
</td>
<td>8<br/>
</td>
<td>9<br/>
</td>
<td>more<br/>
</td>
</tr>
<tr>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
<td>0<br/>
</td>
</tr>
</tbody>
</table>
<br/>
</td>
</tr>
</tbody>
</table>

*<a id="rg_brickmaplookups"></a>Brick map lookups*:
:   The number of texture3d() calls looking up in a brick map file.
    Each brick map lookup (texture3d() call) will typically result
    in more than one brick cache lookup.

*<a id="rg_brickmapsaccessed"></a>Brick maps accessed*:
:   The number of brick map files that have been opened for reading.

*<a id="rg_headerbytes"></a>Brick map header bytes read*:
:   The size of brick map header information that was read from
    file (in bytes). This includes a table of brick locations for
    each brick map file.

*<a id="rg_bricksread"></a>Bricks read*:
:   The number of bricks read from file.

*<a id="rg_brickbytes"></a>Brick bytes read*:
:   The total size (on disk) of all bricks read from file (in bytes).

*<a id="rg_brickcachelookups"></a>Brick cache lookups*:
:   The number of lookups in the brick cache. Each cache lookup will
    result in either a hit or a miss.

*<a id="rg_brickcachehits"></a>Brick cache hits*:
:   The number of brick cache hits.

*<a id="rg_brickcachemisses"></a>Brick cache misses*:
:   The number of brick cache misses. Cache misses are either compulsory
    or due to limited cache capacity.

*<a id="rg_brickcachemisses"></a>Compulsory cache misses*:
:   The number of compulsory cache misses (a.k.a. "cold misses").
    These cache misses happen the first time a given brick is accessed,
    and cannot be avoided no matter how large the cache size is.

*<a id="rg_brickcachemisses"></a>Capacity cache misses*:
:   The number of capacity cache misses, i.e. bricks that are read in
    that had also previously been read in (but had been since been
    replaced in the cache). Capacity cache misses can be reduced by
    increasing the cache size.

*<a id="rg_brickbytes"></a>Size of each brick cache*:
:   The maximum size of each brick cache (in bytes).

*<a id="rg_brickbytes"></a>Total size of the brick caches*:
:   The maximum size of the brick caches (in bytes). In multi-threaded
    execution, there will be one cache pr. thread plus one shared
    second-level cache.

*<a id="rg_brickslots"></a>Brick slots in brick caches*:
:   The number of slots in the brick caches. This number depends on the
    brick cache size and the size of the bricks (i.e. how much data
    each brick voxel can contain).

*<a id="rg_brickmemory"></a>Actual memory used by brick caches*:
:   The actual size of the brick caches (in bytes). This size can
    be smaller than the maximum brick caches size if few (or no) bricks
    have been read in. The size can be larger than the maximum brick
    caches size if the brick map data consist of more than 6 floats per
    voxel.

<a id="system"></a>

#### System Statistics

The system statistics presents mostly the same information as
the [plain-text statistics summary](#textsummary) in
XML form. In addition, a list of all files accessed during the
render is provided.

<table>
<tbody>
<tr>
<td>Timer<br/>
</td>
<td>Elapsed<br/>
</td>
<td><br/>
</td>
<td>User<br/>
</td>
<td><br/>
</td>
<td>System<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Total time<br/>
</td>
<td>16:06.2<br/>
</td>
<td><br/>
</td>
<td>27:14.6<br/>
</td>
<td><br/>
</td>
<td>0:34.0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Memory<br/>
</td>
<td>Peak MB<br/>
</td>
<td><br/>
</td>
<td>Current MB<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Total heap memory<br/>
</td>
<td>61.60<br/>
</td>
<td><br/>
</td>
<td>61.60<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>Peak process size<br/>
</td>
<td>845.35<br/>
</td>
<td><br/>
</td>
<td>845.35<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>pageFaults<br/>
</td>
<td>673540<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>peakPageUsage<br/>
</td>
<td>8.95918e+008<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>peakPagePoolUsage<br/>
</td>
<td>42708<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

Files accessed

./rmanshader/AdditiveFX\_4\_0.slo
./rmanshader/BrushedMetal\_0.slo
./rmanshader/Chromium\_FX.slo
./rmanshader/Combine\_2\_0.slo
./rmanshader/EnvSphere.slo
./rmanshader/Layer\_8\_0.slo
./rmanshader/Lunar\_Bump\_0.slo
./rmanshader/Lunar\_Surface\_0.slo
./rmanshader/Plastic\_0.slo
./rmanshader/Plastic\_grass.slo
./rmanshader/imagemap.slo
./rmanshader/magicSurf.slo
./rmanshader/matte.slo
./rmanshader/mirror.slo
./rmanshader/mtorLambert.slo
./rmanshader/points\_blinn.slo
./rmanshader/skylight.slo
./rmanshader/visindirectsurf.slo
//c|//home/jfong/projects/rmanext/built/windows.icc81.x86.external/etc//d\_tiff.so
//c|//home/jfong/projects/rmanext/built/windows.icc81.x86.external/lib/shaders/defaultsurface.slo
dragons\_large.rib

<a id="options"></a>

#### General Information

This section summarizes some general information about the
renderer and the scene being rendered.

<table>
<tbody>
<tr>
<td>copyright<br/>
</td>
<td>Copyright (c) 1988-2006 Pixar.<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_version">version</a><br/>
</td>
<td>Pixar PhotoRealistic RenderMan 13.0b3 (Win32.iP4)<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_version">linkTime</a><br/>
</td>
<td>linked Thu Mar 23 15:19:35 PST 2006<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>licenseDigest<br/>
</td>
<td>= #$$Q|mnuOwmoy#uHH|v'xzrpsz-*%o
!sooz.'|m'xzrpqzy,t)y.vot0xy|v'vzsp'zwqvs.-y#v+"(<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_timestamp">timestamp</a><br/>
</td>
<td>Fri Mar 24 15:44:04 PST 2006<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
<tbody>
<tr>
<td><a href="#gen_res">xRes</a><br/>
</td>
<td>1024<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_res">yRes</a><br/>
</td>
<td>576<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_samples">xSamples</a><br/>
</td>
<td>4<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_samples">ySamples</a><br/>
</td>
<td>4<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_crop">cropLeft</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_crop">cropRight</a><br/>
</td>
<td>1<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_crop">cropTop</a><br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_crop">cropBottom</a><br/>
</td>
<td>1<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_bucket">bucketXRes</a><br/>
</td>
<td>16<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_bucket">bucketYRes</a><br/>
</td>
<td>16<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_gridsize">gridSize</a><br/>
</td>
<td>289<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>textureMemory<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>brickMemory<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>deepShadowTiles<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td>geoCacheMemory<br/>
</td>
<td>0<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_zthreshold">zThreshR</a><br/>
</td>
<td>0.996094<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_zthreshold">zThreshG</a><br/>
</td>
<td>0.996094<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_zthreshold">zThreshB</a><br/>
</td>
<td>0.996094<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_othreshold">oThreshR</a><br/>
</td>
<td>0.996094<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_othreshold">oThreshG</a><br/>
</td>
<td>0.996094<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
<tr>
<td><a href="#gen_othreshold">oThreshB</a><br/>
</td>
<td>0.996094<br/>
</td>
<td><br/>
</td>
<td colspan="0"><br/>
</td>
</tr>
</tbody>
</table>

*<a id="gen_version"></a>version, linkTime*
:   The version of the renderer used. This should be the same
    string reported by prman -version.

*<a id="gen_link"></a>timestamp*
:   The time at which the rendering took place.

*<a id="gen_res"></a>xRes, yRes*
:   The dimensions of the image rendered. Corresponds to the
    xresolution and yresolution passed to [RiFormat](../../section-4/#RiFormat).

*<a id="gen_samples"></a>xSamples, ySamples*
:   The [pixel
    samples](../../section-4/#RiPixelSamples) setting used when rendering the image.

*<a id="gen_crop"></a>cropLeft, cropRight, cropTop, cropBottom*
:   The [crop window](../../section-4/#RiCropWindow) setting used when rendering the image.

*<a id="gen_bucket"></a>bucketXres, bucketYres*
:   The [size of
    the bucket](../../quickref/options/#limits_bucketsize) used when rendering the image.

*<a id="gen_gridsize"></a>gridSize*
:   The [maximum
    size of grids](../../quickref/options/#limits_gridsize) set when rendering the image.

*<a id="gen_zthreshold"></a>zThreshR, zThreshG, zThreshB*
:   The RGB settings of the [opacity
    threshold option](../../quickref/options/#limits_zthreshold).

*<a id="gen_othreshold"></a>oThreshR, oThreshG, oThreshB*
:   The RGB settings of the [opacity
    culling option](../../quickref/options/#limits_othreshold).

{{< pixar-permission >}}
