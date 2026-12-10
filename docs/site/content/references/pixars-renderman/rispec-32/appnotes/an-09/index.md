---
title: "Application Note #9 — PhotoRealistic RenderMan Options and Attributes"
draft: true
sidebar: references
weight: 9
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

**PhotoRealistic RenderMan\
Application Note \#9**

\

##### May, 1990

This application note outlines in tabular form all the options and attributes available with PhotoRealistic RenderMan. "Options" refer to choices available within the graphics state. All options must be set prior to rendering a frame. Options are grouped by these categories:

- Display Options
- Camera Transformations
- Antialiasing Options
- Quantization
- Miscellaneous Options
- PhotoRealistic RenderMan-specific Options

"Attributes" are parameters in the graphics state that may change while geometric primitives are being defined. Attributes are grouped by these categories:

- Shading Attributes
- Geometric Attributes
- PhotoRealistic RenderMan-specific Attributes

In the following pages, a RIB example using non-default values precedes each set of option descriptions. The descriptions themselves are very brief. Complete descriptions of all options and attributes can be found in the following publications:

- "The RenderMan Interface," version 3.1 (September, 1989), referred to as *Spec*
- "The RenderMan Companion: A Programmer's Guide to Realistic Computer Graphics," by Steve Upstill (Addison-Wesley, 1989), referred to as *Book*
- PhotoRealistic RenderMan 3.0 User's Manual in "PhotoRealistic RenderMan Development Software for Realistic Computer Graphics" documentation (September, 1989), referred to as Manual.

Asterisks in the “Default” column denote values whose defaults depend on values set in other routines.

RenderMan Options

**DISPLAY OPTIONS**

<table>
<thead>
<tr>
<th width="144">Option</th>
<th>Type</th>
<th>Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td width="144">Display "RenderPicture"</td>
<td width="72">"framebuffer"</td>
<td width="108">"rgb"</td>
<td><a href="../../../rispec-31/section-4/#RiDisplay">Spec</a> ; Book p. 155</td>
</tr>
<tr>
<td>name</td>
<td>string</td>
<td>"ri.pic"</td>
<td>Determines whether to display to framebuffer or file.</td>
</tr>
<tr>
<td>type</td>
<td>token</td>
<td>"tiff" *</td>
<td>Name of display device or file</td>
</tr>
<tr>
<td>mode</td>
<td>token</td>
<td>"rgba"</td>
<td>Image output type</td>
</tr>
<tr>
<td colspan="3">Format 640 320 1</td>
<td><a href="../../../rispec-31/section-4/#RiFormat">Spec</a> ; Book p. 156</td>
</tr>
<tr>
<td>xres</td>
<td>int</td>
<td>512 *</td>
<td>output image x resolution</td>
</tr>
<tr>
<td>yres</td>
<td>int</td>
<td>384 *</td>
<td>output image y resolution</td>
</tr>
<tr>
<td>pixelaspectratio</td>
<td>float</td>
<td>1.0 *</td>
<td>ratio of width to height of a single pixel</td>
</tr>
<tr>
<td colspan="3">CropWindow [.3 .5 .6 .9]</td>
<td><a href="../../../rispec-31/section-4/#RiCropWindow">Spec</a> ; Book p. 162</td>
</tr>
<tr>
<td>xmin</td>
<td>float</td>
<td>0</td>
<td>Left edge of partial image</td>
</tr>
<tr>
<td>xmax</td>
<td>float</td>
<td>1</td>
<td>Right edge of partial image</td>
</tr>
<tr>
<td>ymin</td>
<td>float</td>
<td>0</td>
<td>Top edge of partial image</td>
</tr>
<tr>
<td>ymax</td>
<td>float</td>
<td>1</td>
<td>Bottom edge of partial image</td>
</tr>
<tr>
<td colspan="3">FrameAspectRatio 2.0</td>
<td><a href="../../../rispec-31/section-4/#RiFrameAspectRatio">Spec</a> ; Book p. 15</td>
</tr>
<tr>
<td>frameaspectratio</td>
<td>float</td>
<td>4/3 *</td>
<td>Width/height ratio of the output image</td>
</tr>
<tr>
<td colspan="3">Imager "background"</td>
<td><a href="../../../rispec-31/section-4/#RiImager">Spec</a>; Book p. 181</td>
</tr>
<tr>
<td>name</td>
<td>shader</td>
<td>"null"</td>
<td>A procedure defining an image or pixel operator. (partially implemented--<span id="4.1.1">See 4.1.1 in User Manual</span></td>
</tr>
<tr>
<td colspan="3">ScreenWindow [-2.0 2.0 -1 1]</td>
<td><a href="../../../rispec-31/section-4/#RiScreenWindow">Spec</a> ; Book p. 150</td>
</tr>
<tr>
<td>left</td>
<td>float</td>
<td>-4/3 *</td>
<td>Left screen coordinate of the area to be rendered</td>
</tr>
<tr>
<td>right</td>
<td>float</td>
<td>4/3 *</td>
<td>Right screen coordinate of the area to be rendered</td>
</tr>
<tr>
<td>bottom</td>
<td>float</td>
<td>-1 *</td>
<td>Bottom screen coordinate of the area to be rendered</td>
</tr>
<tr>
<td>top</td>
<td>float</td>
<td>1 *</td>
<td>Top screen coordinate of the area to be rendered</td>
</tr>
</tbody>
</table>

**CAMERA TRANSFORMATIONS**

<table>
<thead>
<tr>
<th width="144">Option</th>
<th width="72">Type</th>
<th width="108">Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td colspan="3">Projection "orthographic"</td>
<td><a href="../../../rispec-31/section-4/#RiProjection">Spec</a> ; Book p. 149</td>
</tr>
<tr>
<td>name</td>
<td>token</td>
<td>"orthographic"</td>
<td>The camera to screen projection.</td>
</tr>
<tr>
<td colspan="3">Clipping .1 10000</td>
<td><a href="../../../rispec-31/section-4/#RiClipping">Spec</a>; Book p. 145</td>
</tr>
<tr>
<td>near</td>
<td>float</td>
<td>(epsilon)</td>
<td>Position of the near clipping plane.</td>
</tr>
<tr>
<td>far</td>
<td>float</td>
<td>(infinity)</td>
<td>Position of the far clipping plane.</td>
</tr>
<tr>
<td colspan="3">DepthOfField 22 45 1200</td>
<td><a href="../../../rispec-31/section-4/#RiDepthOfField">Spec</a>; Book p. 185</td>
</tr>
<tr>
<td>fstop</td>
<td>float</td>
<td>(infinity)</td>
<td>Determines the aperture size of the "digital" camera.</td>
</tr>
<tr>
<td>focallength</td>
<td>float</td>
<td>-</td>
<td>Distance between the focal point and the image plane.</td>
</tr>
<tr>
<td>focaldistance</td>
<td>float</td>
<td>-</td>
<td>Distance at which objects appear in focus.</td>
</tr>
<tr>
<td colspan="2">Shutter [0.1 0.9]</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiShutter">Spec</a>; Book p. 190</td>
</tr>
<tr>
<td>min</td>
<td>float</td>
<td>0</td>
<td>The time when the virtual shutter opens.</td>
</tr>
<tr>
<td>max</td>
<td>float</td>
<td>0</td>
<td>The time when the virtual shutter closes.</td>
</tr>
</tbody>
</table>

**ANTIALIASING OPTIONS**

<table>
<thead>
<tr>
<th width="144">Option</th>
<th width="72">Type</th>
<th width="108">Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td colspan="2">PixelVariance 0.01</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiPixelVariance">Spec</a>; Book p. 179</td>
</tr>
<tr>
<td>variation</td>
<td>float</td>
<td>(turned off)</td>
<td>Variance of computed from true pixel value.</td>
</tr>
<tr>
<td colspan="2">PixelSamples 4 2</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiPixelSamples">Spec</a>; Book p. 176</td>
</tr>
<tr>
<td>xsamples</td>
<td>float</td>
<td>2</td>
<td>Supersampling rate in the horizontal direction.</td>
</tr>
<tr>
<td>ysamples</td>
<td>float</td>
<td>2</td>
<td>Supersampling rate in the vertical direction.</td>
</tr>
<tr>
<td colspan="3">PixelFilter "triangle" 3 3</td>
<td><a href="../../../rispec-31/section-4/#RiPixelFilter">Spec</a>; Book p. 176</td>
</tr>
<tr>
<td>filterfunc</td>
<td>function</td>
<td>gaussian</td>
<td>Type of filter.</td>
</tr>
<tr>
<td>xwidth</td>
<td>floats</td>
<td>2</td>
<td>The horizontal width of the filter.</td>
</tr>
<tr>
<td>ywidth</td>
<td>floats</td>
<td>2</td>
<td>The vertical width of the filter.</td>
</tr>
</tbody>
</table>

**QUANTIZATION**

<table>
<thead>
<tr>
<th width="144">Option</th>
<th width="72">Type</th>
<th width="108">Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td>Exposure 2.3 1.0</td>
<td></td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiExposure">Spec</a>; Book p. 180</td>
</tr>
<tr>
<td>gain</td>
<td>float</td>
<td>1.0</td>
<td>Gain of the exposure process.</td>
</tr>
<tr>
<td>gamma</td>
<td>float</td>
<td>1.0</td>
<td>Gamma of the exposure process.</td>
</tr>
<tr>
<td colspan="3">Quantize "rgba" 255 0 255 0.5</td>
<td><a href="../../../rispec-31/section-4/#RiQuantize">Spec</a>; Book p. 183</td>
</tr>
<tr>
<td>one</td>
<td>integer</td>
<td>255</td>
<td>Integer pixel value of white.</td>
</tr>
<tr>
<td>minimum</td>
<td>integer</td>
<td>0</td>
<td>Minimum legal pixel value.</td>
</tr>
<tr>
<td>maximum</td>
<td>integer</td>
<td>255</td>
<td>Maximum legal pixel value.</td>
</tr>
<tr>
<td>ditheramplitude</td>
<td>float</td>
<td>0.5</td>
<td>Random dithering amplitude.</td>
</tr>
<tr>
<td colspan="3">Quantize "z" 32767 0 32767 0</td>
<td><a href="../../../rispec-31/section-4/#RiQuantize">Spec</a>; Book p. 183</td>
</tr>
<tr>
<td>one</td>
<td>integer</td>
<td>0</td>
<td>Integer depth value of far-plane distance.</td>
</tr>
<tr>
<td>minimum</td>
<td>integer</td>
<td>-</td>
<td>Minimum legal depth value.</td>
</tr>
<tr>
<td>maximum</td>
<td>integer</td>
<td>-</td>
<td>Maximum legal depth value.</td>
</tr>
<tr>
<td>ditheramplitude</td>
<td>float</td>
<td>-</td>
<td>Random dithering amplitude.</td>
</tr>
</tbody>
</table>

**MISCELLANEOUS OPTIONS**

| Option | Type | Default | Description |
|----|----|----|----|
| Hider "hidden" |  |  | [Spec](../../../rispec-31/section-4/#RiHider); Book p. 54 |
| type | token | "hidden" | Type of hidden surface algorithm performed. |

**PhotoRealistic RenderMan-SPECIFIC OPTIONS**

<table>
<thead>
<tr>
<th width="144">Parameter</th>
<th width="72">Type</th>
<th width="108">Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td colspan="3">Option "limits" "bucketsize" [4 4]</td>
<td>Manual p. 10</td>
</tr>
<tr>
<td>bucketsize</td>
<td>2 integers</td>
<td>16, 16</td>
<td>Dimensions of pixel blocks the screen gets divided into for resolving visible surface calculations.</td>
</tr>
<tr>
<td colspan="3">Option "limits" "gridsize" [128]</td>
<td>Manual p. 10</td>
</tr>
<tr>
<td>gridsize</td>
<td>integer</td>
<td>256</td>
<td>The maximum number of micropolygons shaded at once.</td>
</tr>
<tr>
<td colspan="3">Option "limits" "texturememory" [2048]</td>
<td>Manual p. 11</td>
</tr>
<tr>
<td>texturememory</td>
<td>integer</td>
<td>256</td>
<td>Maximum size (in Kbytes) of the texture data cache.</td>
</tr>
<tr>
<td colspan="3">Option "limits" "eyesplits" 10</td>
<td>Manual p. 11</td>
</tr>
<tr>
<td>eyesplits</td>
<td>integer</td>
<td>10</td>
<td>The failure detection threshold which determines the maximum number of eye-plane splits.</td>
</tr>
<tr>
<td colspan="3">Option "shadow" "bias0" 0.45 "bias1" 1.0</td>
<td>Manual p. 12</td>
</tr>
<tr>
<td>bias0</td>
<td>float</td>
<td>0.15</td>
<td>Bias guards against the problem of surface self-shadowing.</td>
</tr>
<tr>
<td colspan="3">Option "searchpath" [".:/usr/lcl/prman/lib/shaders"]</td>
<td>Manual p. 12</td>
</tr>
<tr>
<td>shader</td>
<td>string</td>
<td colspan="2">".:/usr/local/prman/prman/lib/shaders"</td>
</tr>
<tr>
<td></td>
<td></td>
<td colspan="2">A search path definition for shader files. (The syntax for the path depends on the operating system. UNIX is used here only by way of example.)</td>
</tr>
<tr>
<td colspan="3">Option "searchpath" ["texdir"]</td>
<td>Manual p. 12</td>
</tr>
<tr>
<td>texture</td>
<td>string</td>
<td>"."</td>
<td>A search path definition for texture files.</td>
</tr>
<tr>
<td colspan="3">Option "rib" "format" "binary"</td>
<td>Manual p. 12</td>
</tr>
<tr>
<td>format</td>
<td>token</td>
<td>"ascii"</td>
<td>RIB file output format (ascii or binary).</td>
</tr>
</tbody>
</table>

**Note:** There are two options that can be enabled through the parameter list of the Display command and one option that can be enabled through the parameter list of the Hider command:

<table>
<thead>
<tr>
<th width="144">Parameter</th>
<th width="72">Type</th>
<th width="108">Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td colspan="3">Display \xbc "merge" [1] "origin" [512 0]</td>
<td>Manual p. 12</td>
</tr>
<tr>
<td>merge</td>
<td>boolean</td>
<td>0</td>
<td>Allows framebuffers to be configured to merge the generated image over an existing image.</td>
</tr>
<tr>
<td>origin</td>
<td>2 integers</td>
<td>0, 0</td>
<td>Set origin of output window on a frame buffer device.</td>
</tr>
<tr>
<td colspan="3">Hider \xbc "jitter" [0]</td>
<td>Manual p. 11</td>
</tr>
<tr>
<td>jitter</td>
<td>boolean</td>
<td>1</td>
<td>The default hider, "hidden", has one parameter option which enables/disables stochastic sampling, jitter.</td>
</tr>
</tbody>
</table>

#### RenderMan ATTRIBUTES

**SHADING ATTRIBUTES**

<table>
<thead>
<tr>
<th width="144">Attribute</th>
<th width="72">Type</th>
<th width="108">Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td colspan="2">Color [.3 .9 .1]</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiColor">Spec</a>; Book p. 213</td>
</tr>
<tr>
<td>color</td>
<td>color</td>
<td>color (1, 1, 1)</td>
<td>The reflective color of the object.</td>
</tr>
<tr>
<td colspan="2">Opacity [.7 0 0]</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiOpacity">Spec</a>; Book p. 213</td>
</tr>
<tr>
<td>color</td>
<td>color</td>
<td>color (1, 1, 1)</td>
<td>The opacity of the object.</td>
</tr>
<tr>
<td colspan="3">TextureCoordinates [.1 .9 .9 .1 .1 .9 .9 .9]</td>
<td><a href="../../../rispec-31/section-4/#RiTextureCoordinates">Spec</a>; Book p. 251</td>
</tr>
<tr>
<td>s1,t1</td>
<td>2 floats</td>
<td>(0, 0)</td>
<td>Upper left parametric primitive texture coordinate.</td>
</tr>
<tr>
<td>s2,t2</td>
<td>2 floats</td>
<td>(1, 0)</td>
<td>Upper right parametric primitive texture coordinate.</td>
</tr>
<tr>
<td>s3,t3</td>
<td>2 floats</td>
<td>(0, 1)</td>
<td>Lower left parametric primitive texture coordinate.</td>
</tr>
<tr>
<td>s4,t4</td>
<td>2 floats</td>
<td>(1, 1)</td>
<td>Lower right parametric primitive texture coordinate.</td>
</tr>
<tr>
<td colspan="3">LightSource "spotlight" 2 "coneangle" 5</td>
<td><a href="../../../rispec-31/section-4/#RiLightSource">Spec</a>; Book p. 216</td>
</tr>
<tr>
<td>Light Sources</td>
<td>shader list</td>
<td>"null"</td>
<td>Add to the list of active light source shaders.</td>
</tr>
<tr>
<td colspan="3">Surface "wood" "roughness" 0.3 "grain" 8</td>
<td><a href="../../../rispec-31/section-4/#RiSurface">Spec</a>; Book p. 231</td>
</tr>
<tr>
<td>Surface</td>
<td>shader</td>
<td>"defaultsurface"</td>
<td>A shader controlling the surface shading model.</td>
</tr>
<tr>
<td colspan="2">Atmosphere "fog"</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiAtmosphere">Spec</a>; Book p. 235</td>
</tr>
<tr>
<td>Atmosphere</td>
<td>shader</td>
<td>"null"</td>
<td>A volume shader that specifies how the color of light changes as it travels from a visible surface to the eye.</td>
</tr>
<tr>
<td colspan="2">ShadingRate 0.25</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiShadingRate">Spec</a>; Book p. 214</td>
</tr>
<tr>
<td>size</td>
<td>float</td>
<td>0.25</td>
<td>Maximum distance between shading samples on a surface.</td>
</tr>
<tr>
<td colspan="3">ShadingInterpolation "smooth"</td>
<td><a href="../../../rispec-31/section-4/#RiShadingInterpolation">Spec</a>; Book p. 215</td>
</tr>
<tr>
<td>type</td>
<td>token</td>
<td>"constant"</td>
<td>How the results of shading are interpolated across a polygon.</td>
</tr>
<tr>
<td>Matte 1</td>
<td></td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiMatte">Spec</a>; Book p. 216</td>
</tr>
<tr>
<td>onoff</td>
<td>boolean</td>
<td>0</td>
<td>Make surfaces opaque to the rendering program, but transparent to the output.</td>
</tr>
</tbody>
</table>

**GEOMETRIC ATTRIBUTES**

<table>
<thead>
<tr>
<th width="144">Attribute</th>
<th width="72">Type</th>
<th width="108">Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td colspan="3">GeometricApproximation "flatness" 2.5</td>
<td><a href="../../../rispec-31/section-4/#RiGeometricApproximation">Spec</a>; Book p. 172</td>
</tr>
<tr>
<td>flatness</td>
<td>float</td>
<td>(turned off)</td>
<td>The largest deviation of an approximation of a surface from the true surface in raster coordinates.</td>
</tr>
<tr>
<td colspan="2">Orientation "rh"</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiOrientation">Spec</a>; Book p. 121</td>
</tr>
<tr>
<td>orientation</td>
<td>token</td>
<td>"outside"</td>
<td>Define primitives in left- or right-handed coordinate system.</td>
</tr>
<tr>
<td>Sides 1</td>
<td></td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiSides">Spec</a>1; Book p. 119</td>
</tr>
<tr>
<td>sides</td>
<td>integer</td>
<td>2</td>
<td>Whether surfaces are to be backface culled.</td>
</tr>
<tr>
<td>Displacement "bumpy"</td>
<td></td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiDisplacement">Spec</a>; Book p. 260</td>
</tr>
<tr>
<td>Displacement</td>
<td>shader</td>
<td>"null"</td>
<td>Displacement shader specifying small changes in surface geometry.</td>
</tr>
<tr>
<td colspan="3">Basis "bezier" 1 [-1 3 -3 1 3 -6 3 0 -3 3 0 0 1 0 0 0] 1</td>
<td><a href="../../../rispec-31/section-4/#RiBasis">Spec ;</a>Book p. 93</td>
</tr>
<tr>
<td>ubasis, vbasis</td>
<td>2 matrices</td>
<td>Bezier, Bezier</td>
<td>Basis matrices for bicubic patches.</td>
</tr>
<tr>
<td>ustep, vstep</td>
<td>2 integers</td>
<td>3,3</td>
<td></td>
</tr>
<tr>
<td>TrimCurve</td>
<td></td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiTrimCurve">Spec</a>Book p. 249</td>
</tr>
<tr>
<td>ncurves</td>
<td></td>
<td></td>
<td>A list of trim curves which bound NURBS.</td>
</tr>
<tr>
<td>order</td>
<td></td>
<td></td>
<td></td>
</tr>
<tr>
<td>knot</td>
<td></td>
<td></td>
<td></td>
</tr>
<tr>
<td>min</td>
<td></td>
<td></td>
<td></td>
</tr>
<tr>
<td>max</td>
<td></td>
<td></td>
<td></td>
</tr>
<tr>
<td>n</td>
<td></td>
<td></td>
<td></td>
</tr>
<tr>
<td>u</td>
<td></td>
<td></td>
<td></td>
</tr>
<tr>
<td>v</td>
<td></td>
<td></td>
<td></td>
</tr>
<tr>
<td>w</td>
<td></td>
<td></td>
<td></td>
</tr>
</tbody>
</table>

**PHOTOREALISTIC RENDERMAN-SPECIFIC ATTRIBUTES**

<table>
<thead>
<tr>
<th width="144">Parameter</th>
<th width="72">Type</th>
<th width="108">Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td colspan="3">Attribute "dice" "binary" [1]</td>
<td><a href="../../../rispec-31/section-4/#RiAttribute">Spec</a>; Book p. 183</td>
</tr>
<tr>
<td>binary</td>
<td>boolean</td>
<td>0</td>
<td>Whether lowest level patches get diced into a grid of micropolygons with power-of-two dimensions.</td>
</tr>
<tr>
<td colspan="4">Attribute "displacementbound" "sphere" [1.3] "coordinatesystem" ["shader"]</td>
</tr>
<tr>
<td></td>
<td></td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiAttribute">Spec</a>; Book p. 183</td>
</tr>
<tr>
<td>sphere</td>
<td>float</td>
<td>0.0</td>
<td>coordinatesystem string "object" Increases the sizes of calculated bounding boxes to account for effects of displacement mapping.</td>
</tr>
<tr>
<td colspan="3">Attribute "identifier" "name" "ball"</td>
<td><a href="../../../rispec-31/section-4/#RiAttribute">Spec</a> ; Book p. 183</td>
</tr>
<tr>
<td>name</td>
<td>string</td>
<td>NULL</td>
<td>Assign a name to an individual primitive.</td>
</tr>
</tbody>
</table>

**The following calls are not implemented by PhotoRealistic RenderMan.**

<table>
<thead>
<tr>
<th width="144">Parameter</th>
<th width="72">Type</th>
<th width="108">Default</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td colspan="3">ColorSamples 1 [.333 .333 .333] [1.0 1.0 1.0]</td>
<td><a href="../../../rispec-31/section-4/#RiColorSamples">Spec</a>; Book p. 43</td>
</tr>
<tr>
<td>n</td>
<td>integer</td>
<td>3</td>
<td>Number of color components in colors.</td>
</tr>
<tr>
<td>fromRGB</td>
<td>array</td>
<td>(identity)</td>
<td>Matrix conversion from RGB to color.</td>
</tr>
<tr>
<td>toRGB</td>
<td>array</td>
<td>(identity)</td>
<td>Matrix conversion to RGB from color.</td>
</tr>
<tr>
<td colspan="2">RelativeDetail 3.0</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiRelativeDetail">Spec</a>; Book p. 196</td>
</tr>
<tr>
<td>relativedetail</td>
<td>float</td>
<td>1.0</td>
<td>A multiplicative factor used to change level of detail.</td>
</tr>
<tr>
<td colspan="3">AreaLightSource "ambient" 2 "intensity" 1</td>
<td><a href="../../../rispec-31/section-4/#RiAreaLightSource">Spec</a>; Book p. 225</td>
</tr>
<tr>
<td>Area Light Sources</td>
<td>shader</td>
<td>"null"</td>
<td>The area light source that is being defined.</td>
</tr>
<tr>
<td colspan="2">Interior "water"</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiInterior">Spec</a>; Book p. 235</td>
</tr>
<tr>
<td>Interior Volume</td>
<td>shader</td>
<td>"null"</td>
<td>A volume shader that specifies how the color of light is changed as it traverses a volume in space.</td>
</tr>
<tr>
<td colspan="2">Exterior "fog"</td>
<td></td>
<td><a href="../../../rispec-31/section-4/#RiExterior">Spec</a>; Book p. 235</td>
</tr>
<tr>
<td>Exterior Volume</td>
<td>shader</td>
<td>"null"</td>
<td>A volume shader that specifies how the color of light is changed as it traverses a volume in space.</td>
</tr>
<tr>
<td colspan="3">Bound [0 0.5 0 0.5 0.9 1]</td>
<td><a href="../../../rispec-31/section-4/#RiBound">Spec</a>; Book p. 125</td>
</tr>
<tr>
<td>xmin</td>
<td>float</td>
<td>(infinite)</td>
<td>Coordinate for left side of bounding box.</td>
</tr>
<tr>
<td>xmax</td>
<td>float</td>
<td>(infinite)</td>
<td>Coordinate for right side of bounding box.</td>
</tr>
<tr>
<td>ymin</td>
<td>float</td>
<td>(infinite)</td>
<td>Coordinate for bottom of bounding box.</td>
</tr>
<tr>
<td>ymax</td>
<td>float</td>
<td>(infinite)</td>
<td>Coordinate for top of bounding box.</td>
</tr>
<tr>
<td>zmin</td>
<td>float</td>
<td>(infinite)</td>
<td>Coordinate for front of bounding box.</td>
</tr>
<tr>
<td>zmax</td>
<td>float</td>
<td>(infinite)</td>
<td>Coordinate for back of bounding box.</td>
</tr>
<tr>
<td colspan="3">DetailRange [0 0 10 20]</td>
<td><a href="../../../rispec-31/section-4/#RiDetailRange">Spec</a>; Book p. 197</td>
</tr>
<tr>
<td>minvisible</td>
<td>float</td>
<td>0</td>
<td>Current range of detail. If the current detail is in this range, geometric primitives are rendered.</td>
</tr>
<tr>
<td>lowertransition</td>
<td>float</td>
<td>0</td>
<td></td>
</tr>
<tr>
<td>uppertransition</td>
<td>float</td>
<td>infinity</td>
<td></td>
</tr>
<tr>
<td>maxvisible</td>
<td>float</td>
<td>infinity</td>
<td></td>
</tr>
</tbody>
</table>

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 1998 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.\
Pixar Animation Studios, 1001 West Cutting Blvd., Richmond, CA 94804\
\(510\) 236-4000 (voice) (510) 236-0388 (fax)

{{< pixar-permission >}}
