---
title: "RPS Quick Reference: Options"
draft: true
sidebar: references
weight: 100
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

<table>
<tr>
<th><a><a id="quickref"></a>RIB</a></th>
<td rowspan="135">   </td>
<th>Defaults</th>
</tr>
<tr>
<td>
<pre>Option "bucket" "<a href="../options/#bucket-order">"string order"</a>" [s]</pre>
</td>
<td>
<pre>["horizontal"]</pre>
</td>
</tr>
<tr>
<td>
<pre><a href="../options/#RiImager">Imager</a> "name"</pre>
</td>
<td>
<pre>- none -</pre>
</td>
</tr>
<tr>
<td>
<pre>Hider "hidden" "<a href="../options/#hiderjitter">int jitter</a>" [b]
               "<a href="../options/#lensaperture">float[4] aperture</a>" [nsides angle roundness density]
               "<a href="../options/#shutteropening">float[2] shutteropening</a>" [a b]
               "<a href="../options/#mpcache">int mpcache</a>" [b]
               "<a href="../options/#mpcache">int mpmemory</a>" [i]
               "<a href="../options/#mpcache">string mpcachedir</a>" [s]
               "<a href="../options/#hidersamplemotion">int samplemotion</a>" [b]
               "<a href="../options/#4.10.6.Subpixel.Output">int subpixel</a>" [i]
               "<a href="../options/#Extreme.Motion.Depth.of.Field.Blur">int extrememotiondof</a>" [b]
               "<a href="../options/#hidermaxvpdepth">int maxvpdepth</a>" [i]
	       "<a href="../options/#hider_sigma">int sigma</a>" [i]
	       "<a href="../options/#hider_sigma">float sigmablur</a>" [f]
	       "<a href="../options/#hider_pointfalloff">float pointfalloffpower</a>" [f]</pre>
</td>
<td>
<pre>[1]
[0 0 0 0]
[0.0 1.0]
[0.0]
[1]
[6144]
["."]
[1]
[1]
[0]
[0]
[1.0]
[1.0]</pre>
</td>
</tr>
<tr>
<td>
<pre>Hider "<a href="../options/#hider-photon">photon</a>" <i>options</i></pre>
</td>
<td>
<pre>- none -</pre>
</td>
</tr>
<tr>
<td>
<pre>Hider "<a href="../options/#Sample-Resolution.Z-Stencil.Depthmask.Hider">depthmask</a>" "string zfile" [s]
                  "int reversesign" [i]
                  "float depthbias" [f]</pre>
</td>
<td>
<pre>- none -
[0]
[0.01]</pre>
</td>
</tr>
<tr>
<td>
<pre><a href="../options/#RiDisplay">Display</a> "name" "type" "mode" "merge" [b]
                             "origin" [i i]
                             "resolution" [s]
                             "resolutionunit" [i i]</pre>
</td>
<td>
<pre>[0]
[0 0]
- none -
- none -</pre>
</td>
</tr>
<tr>
<td>
<pre>Display <a href="../options/#aov">"+name" "type" "mode" "merge"</a> [b]</pre>
</td>
<td>
<pre>- none -</pre>
</td>
</tr>
<tr>
<td>
<pre>Option "limits" "<a href="../options/#limits_bucketsize">bucketsize</a>" [i i]
                "<a href="../options/#limits_gridsize">int gridsize</a>" [i]
                "<a href="../options/#limits_texturememory">int texturememory</a>" [i]
                "<a href="../options/#limits_texturememory">int brickmemory</a>" [i]
                "<a href="../options/#limits_texturememory">int deepshadowtiles</a>" [i]
                "<a href="../options/#Ray.Tracing.Options">int geocachememory</a>" [i]
                "<a href="../options/#limits_zthreshold">color zthreshold</a>" [f f f]
                "<a href="../options/#limits_othreshold">color othreshold</a>" [f f f]
	  </pre>
</td>
<td>
<pre>[16 16]
[256]
[2048]
[10240]
[100]
[30720]
[0.996 0.996 0.996]
[0.996 0.996 0.996]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Option "rib" "<a href="../options/#rib_format">string format</a>" [s]</pre>
</td>
<td>
<pre>["ascii"]</pre>
</td>
</tr>
<tr>
<td>
<pre>Option "ribparse" "<a href="../options/#parse">string varsubst</a>" [s]</pre>
</td>
<td>
<pre>[""]</pre>
</td>
</tr>
<tr>
<td>
<pre>Option "<a href="../options/#searchpath">searchpath</a>" "string shader" [s]
                    "string texture" [s]
                    "string vfxmaster" [s]
                    "string vfxinstance" [s]
                    "string display" [s]
                    "string archive" [s]
                    "string procedural" [s]
                    "string resource" [s]
                    "string servershader" [s]
                    "string servertexture" [s]
                    "string servervfxmaster" [s]
                    "string servervfxinstance" [s]
                    "string serverdisplay" [s]
                    "string serverarchive" [s]
                    "string serverresource" [s]
                    "<a href="../options/#dirmap">string dirmap</a>" [s]</pre>
</td>
<td>
<pre>[".:${RMANTREE}/lib/shaders"]
[".:${RMANTREE}/lib/textures"]
[".:${RMANTREE}/look/masters"]
[".:${RMANTREE}/look/instances"]
[".:${RMANTREE}/etc"]
["."]
["."]
- none -
[".:${RMANTREE}/lib/shaders"]
[".:${RMANTREE}/lib/textures"]
[".:${RMANTREE}/look/masters"]
[".:${RMANTREE}/look/instances"]
[".:${RMANTREE}/etc"]
["."]
- none -
- none -</pre>
</td>
</tr>
<tr>
<td>
<pre>Option "shading" "<a href="../options/#shading_debug">int debug</a>" [i]
                 "<a href="../options/#shading_checknans">int checknans</a>" [i]
                 "<a href="../options/#shading_objectcache">float objectcache</a>" [i]
</pre>
</td>
<td>
<pre>[1]
[0]
[1.5]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Option "shadow" "<a href="../options/#shadow_bias">float bias</a>" [f]
Option "shutter" "<a href="../options/#shutter_offset">float offset</a>" [f]
                 "<a href="../options/#shutter_clampmotion">int clampmotion</a>" [b]
Option "<a href="../options/#stats">statistics</a>" "int endofframe" [i]
                    "string filename" [filename]
                    "string xmlfilename" [filename]
                    "string stylesheet" [url]
                    "string shaderprofile" [filename]
                    "float[2] displace_ratios" [lower upper]
Option "<a href="../options/#texture_filtering">texture</a>" "float enable gaussian" [f]
                 "float enable lerp" [f]
Option "<a href="../options/#texture_filtering">texture</a>" "string texturefilter" [s]
Option "<a href="../options/#Ray.Tracing.Options">trace</a>" "int maxdepth" [i]
               "float specularthreshold" [f]
Option "user" "<a href="../options/#user_option">myoption</a>" [x]</pre>
</td>
<td>
<pre>[0.225]
[0.0]
[0]
[0]
["stdout"]
[""]
["${RMANTREE}/etc/rmStatsHtml_1.1.xml"]
- none -
[0.1 1.0]
[1.0]
[1.0]
["box"]
[10]
[10.0]
- none -</pre>
</td>
</tr>
<tr>
<td>
<pre><a href="../options/#pixelfilter">PixelFilter</a> "filter" f f</pre>
</td>
<td>
<pre>"gaussian" 2.0 2.0</pre>
</td>
</tr>
</table>

---

<a id="legend"></a>**Legend**

- † indicates that this will be deprecated, but is still implemented.
- ‡ indicates that this has been deprecated and will no longer work with RenderMan-compliant renderers.
- \* indicates that [0] is the equivalent of "disabled".

---

{{< pixar-permission >}}
