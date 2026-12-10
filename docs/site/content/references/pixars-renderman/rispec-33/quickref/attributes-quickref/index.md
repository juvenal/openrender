---
title: "RPS Quick Reference: Attributes"
draft: true
sidebar: references
weight: 100
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

<table>
<tr>
<th>RIB</th>
<td rowspan="125">   </td>
<th>Defaults</th>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#cull">cull</a>" "int backfacing" [b]
                 "int hidden" [b]
</pre>
</td>
<td>
<pre>[1]
[1]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "derivatives" "<a href="../attributes/#derivatives_centered">int centered</a>" [b]
                        "<a href="../attributes/#derivatives_extrapolated">int extrapolate</a>" [b]
</pre>
</td>
<td>
<pre>[1]
[1]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "dice" "<a href="../attributes/#dice_binary">int binary</a>" [b]
                 "<a href="../attributes/#dice_hair">int hair</a>" [b]
                 "<a href="../attributes/#nonrasterdice">int rasterorient</a>" [b]
                 "<a href="../attributes/#dice_strategy">string strategy</a>" [s]
                 "<a href="../attributes/#dice_strategy">string referencecamera</a>" [s]
</pre>
</td>
<td>
<pre>[0]
[0]
[1]
["planarprojection"]
["worldcamera"]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#displacementbound">displacementbound</a>" "float sphere" [f]
                              "string coordinatesystem" [s]
</pre>
</td>
<td>
<pre>[0.0]
["object"]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#5.13.Grouping">grouping</a>" "string membership" [s]
</pre>
</td>
<td>
<pre>[""]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "stochastic" "<a href="../attributes/#sigma_hide">int sigma</a>" [i]
                 "<a href="../attributes/#pointfalloff">int pointfalloff</a>" [i]
</pre>
</td>
<td>
<pre>[0]
[0]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "identifier" "<a href="../attributes/#identifier_name">string name</a>" [s]</pre>
</td>
<td>
<pre>- none -</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#5.15.Irradiance">irradiance</a> "float maxerror" [f]
                      "float maxpixeldist" [f]
</pre>
</td>
<td>
<pre>[0.5]
[30.0]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#5.16.Photon">photon</a>" "int estimator" [i]
                   "string causticmap" [s]
                   "string globalmap" [s]
                   "string shadingmodel" [s]
</pre>
</td>
<td>
<pre>[50]
[""]
[""]
["matte"]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "sides" "<a href="../attributes/#twoshade">float backfacetolerance</a>" [f]
                  "<a href="../attributes/#doubleshade">int doubleshaded</a>" [b]
</pre>
</td>
<td>
<pre>[0.0]
[0]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#shade_strategy">shade</a>" "string strategy" [s]
                  "string volumeintersectionstrategy" [s]
                  "float volumeintersectionpriority" [f]
                  "string diffusehitmode" [s]
                  "string specularhitmode" [s]
                  "string transmissionhitmode" [s]
                  "string camerahitmode" [s]
                  "relativeshadingrate" [f]
                  "resetrelativeshadingrate" [f]
</pre>
</td>
<td>
<pre>["grids"]
["exclusive"]
[0.0]
["primitive"]
["shader"]
["shader"]
["shader"]
- none -
- none -
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "stitch" "<a href="../attributes/#dice_stitch">int enable</a>" [b]
                   "<a href="../attributes/#dice_stitch">int traceenable</a>" [b]
                   "<a href="../attributes/#stitch_newgroup">int newgroup</a>" [b]
</pre>
</td>
<td>
<pre>[1]
[0]
[0]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#5.13.Trace">trace</a>" "int maxdiffusedepth" [i]
                  "int maxspeculardepth" [i]
                  "int displacements" [b]
                  "float bias" [f]
                  "int samplemotion" [b]
</pre>
</td>
<td>
<pre>[1]
[2]
[0]
[0.01]
[0]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#trimcurve_sense">trimcurve</a>" "string sense" [s]
</pre>
</td>
<td>
<pre>["inside"]
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#user_attribute">user</a>" "myattribute" [x]
</pre>
</td>
<td>
<pre>- none -
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "<a href="../attributes/#5.12.Visibility">visibility</a>" "int camera" [v]
                       "int diffuse" [b]
                       "int specular" [b]
                       "int transmission" [b]
                       "int photon" [b]
                       "int midpoint" [b]
</pre>
</td>
<td>
<pre>[1]
[0]
[0]
[0]
[0]
[0]
</pre>
</td>
</tr>
<tr>
<td>
<pre>GeometricApproximation "<a href="../attributes/#motionfactor">float motionfactor</a>" f
</pre>
</td>
<td>
<pre>0.0
</pre>
</td>
</tr>
<tr>
<td>
<pre>Attribute "procedural" "<a href="../attributes/#procedural_attributes">string attributes</a>" [s]</pre>
</td>
<td>
<pre>[""]
</pre>
</td>
</tr>
<tr>
<td> </td>
<td> </td>
</tr>
</table>

---

<a id="legend"></a>**Legend**

- † indicates that this will be deprecated, but is still implemented.
- ‡ indicates that this has been deprecated and will no longer work with RenderMan-compliant renderers.

---

{{< pixar-permission >}}
