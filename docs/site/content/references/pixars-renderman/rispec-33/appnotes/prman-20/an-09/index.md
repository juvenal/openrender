---
title: "Options & Attributes"
draft: true
sidebar: references
weight: 33
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

*Pixar Animation Studios, “Options & Attributes”. RenderMan 20 documentation (PRMan 20.12 set), as archived on the Bournemouth University mirror, <https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/appnote.9.html>, retrieved 21 December 2026.*

---

## PhotoRealistic RenderMan Options And Attributes

*May, 1990*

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

<TABLE><TR><TH COLSTART="1" NOWRAP="NOWRAP">Option</TH><TH
COLSTART="2">Type</TH>
<TH COLSTART="3">Default</TH><TH COLSTART="4">Description</TH></TR><TR><TD
COLSTART="1">Display "RenderPicture" </TD><TD
COLSTART="2">"framebuffer" 	</TD><TD
COLSTART="3">"rgb"</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiDisplay">Spec </A> ; Book p. 155</TD></TR><TR><TD
COLSTART="1">name		</TD><TD COLSTART="2">string</TD><TD
COLSTART="3">"ri.pic"	</TD><TD COLSTART="4">Determines whether to
display to framebuffer or file.</TD></TR><TR><TD COLSTART="1">type
</TD><TD COLSTART="2">token	</TD><TD COLSTART="3">	"tiff" *</TD><TD
COLSTART="4">Name of display device or file</TD></TR><TR><TD
COLSTART="1">mode	</TD><TD COLSTART="2">token		</TD><TD
COLSTART="3">"rgba"</TD><TD COLSTART="4">Image output type</TD></TR><TR>
<TD COLSTART="1" COLSPAN="3">Format 640 320 1
</TD><TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiFormat">Spec</A> ;
Book p. 156</TD></TR><TR><TD COLSTART="1">xres			</TD><TD
COLSTART="2">int</TD><TD COLSTART="3">512 *</TD><TD COLSTART="4">output image
x resolution</TD></TR><TR><TD COLSTART="1">yres		</TD><TD
COLSTART="2">int</TD><TD COLSTART="3">384 *</TD><TD COLSTART="4">output image
y resolution</TD></TR><TR><TD COLSTART="1">pixelaspectratio			</TD><TD
COLSTART="2">float</TD><TD COLSTART="3">1.0 *</TD><TD COLSTART="4">ratio of
width to height of a single pixel</TD></TR><TR><TD COLSTART="1" COLSPAN="3">CropWindow
[.3 .5 .6 .9]	</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiCropWindow">Spec</A> ; Book p. 162</TD></TR><TR><TD
COLSTART="1">xmin			</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">0</TD><TD COLSTART="4">Left edge of partial image</TD></TR><TR><TD
COLSTART="1">xmax			</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">1</TD><TD COLSTART="4">Right edge of partial image</TD></TR><TR><TD
COLSTART="1">ymin	</TD><TD COLSTART="2">float	</TD><TD
COLSTART="3">0</TD><TD COLSTART="4">Top edge of partial image</TD></TR><TR><TD
COLSTART="1">ymax			</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">1</TD><TD COLSTART="4">Bottom edge of partial image</TD></TR><TR><TD
COLSTART="1" COLSPAN="3">FrameAspectRatio 2.0</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiFrameAspectRatio">Spec</A> ; Book p. 15</TD></TR><TR
><TD COLSTART="1">frameaspectratio
</TD><TD COLSTART="2">float</TD><TD COLSTART="3">4/3 *</TD><TD COLSTART="4">Width/height
ratio of the output image</TD></TR><TR><TD COLSTART="1" COLSPAN="3">Imager "background"
</TD><TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiImager">Spec</A>;
Book p. 181</TD></TR><TR><TD COLSTART="1">name</TD><TD
COLSTART="2">shader</TD><TD COLSTART="3">"null"</TD><TD COLSTART="4">A
procedure defining an image or pixel operator. (partially implemented--<A>See 4.1.1 in User Manual</A></TD></TR><TR><TD
COLSTART="1" COLSPAN="3">ScreenWindow [-2.0 2.0 -1 1]	</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiScreenWindow">Spec</A> ; Book p. 150</TD></TR><TR><TD
COLSTART="1">left			</TD><TD COLSTART="2">float</TD>
<TD COLSTART="3">-4/3 *</TD><TD COLSTART="4">Left screen coordinate of the
area to be rendered</TD></TR><TR><TD COLSTART="1">right		</TD><TD
COLSTART="2">float</TD>
<TD COLSTART="3">4/3 *	</TD><TD COLSTART="4">Right screen coordinate of the
area to be rendered</TD></TR><TR><TD COLSTART="1">bottom		</TD><TD
COLSTART="2">float</TD><TD COLSTART="3">-1 *	</TD><TD COLSTART="4">Bottom
screen coordinate of the area to be rendered</TD></TR><TR><TD
COLSTART="1">top
</TD><TD COLSTART="2">float</TD><TD COLSTART="3">1 *	</TD><TD COLSTART="4">Top
screen coordinate of the area to be rendered</TD></TR>
</TABLE>

**CAMERA TRANSFORMATIONS**

<TABLE><TR><TH COLSTART="1">Option</TH><TH
COLSTART="2">Type</TH>
<TH COLSTART="3">Default</TH><TH COLSTART="4">Description</TH></TR><TR
><TD COLSTART="1" COLSPAN="3">Projection "orthographic"</TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiProjection">Spec</A> ; Book p.
149</TD></TR><TR><TD COLSTART="1">name</TD><TD COLSTART="2">token</TD>
<TD COLSTART="3">"orthographic"</TD><TD COLSTART="4">The camera to
screen projection.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">Clipping .1 10000</TD>
<TD COLSTART="4">	<A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiClipping">Spec</A>; Book
p. 145</TD></TR><TR><TD COLSTART="1">near</TD><TD COLSTART="2">float</TD>
<TD COLSTART="3">(epsilon)</TD><TD COLSTART="4">Position of the near clipping
plane.</TD></TR><TR><TD COLSTART="1">far</TD><TD COLSTART="2">float</TD>
<TD COLSTART="3">(infinity)</TD><TD COLSTART="4">Position of the far clipping
plane.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">DepthOfField 22 45 1200</TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiDepthOfField">Spec</A>; Book
p. 185</TD></TR><TR><TD COLSTART="1">fstop</TD><TD COLSTART="2">float</TD>
<TD COLSTART="3">(infinity)</TD><TD COLSTART="4">Determines the aperture size
of the "digital" camera.</TD></TR><TR><TD COLSTART="1">focallength</TD>
<TD COLSTART="2">float</TD><TD COLSTART="3">-</TD><TD COLSTART="4">Distance
between the focal point and the image plane.</TD></TR><TR><TD
COLSTART="1">focaldistance</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">-</TD><TD COLSTART="4">Distance at which objects appear in focus.</TD></TR>
<TR><TD COLSTART="1" COLSPAN="2">Shutter [0.1 0.9]</TD><TD COLSTART="3"></TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiShutter">Spec</A>; Book p. 190</TD></TR>
<TR><TD COLSTART="1">min</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">0</TD><TD COLSTART="4">The time when the virtual shutter opens.</TD></TR>
<TR><TD COLSTART="1">max</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">0</TD><TD COLSTART="4">The time when the virtual shutter closes.</TD></TR>
</TABLE>

**ANTIALIASING OPTIONS**

<TABLE><TR><TH COLSTART="1">Option</TH><TH
COLSTART="2">Type</TH>
<TH COLSTART="3">Default</TH><TH COLSTART="4">Description</TH></TR><TR
><TD COLSTART="1" COLSPAN="2">PixelVariance 0.01</TD><TD COLSTART="3"></TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiPixelVariance">Spec</A>; Book
p. 179</TD></TR><TR><TD COLSTART="1">variation</TD><TD
COLSTART="2">float</TD><TD COLSTART="3">(turned off)</TD><TD COLSTART="4">Variance
of computed from true pixel value.</TD></TR><TR><TD COLSTART="1" COLSPAN="2">PixelSamples
4 2</TD><TD COLSTART="3"></TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiPixelSamples">Spec</A>; Book p. 176</TD></TR><TR><TD
COLSTART="1">xsamples</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">2</TD><TD COLSTART="4">Supersampling rate in the horizontal
direction.</TD></TR><TR><TD COLSTART="1">ysamples</TD><TD
COLSTART="2">float</TD><TD COLSTART="3">2</TD><TD COLSTART="4">Supersampling
rate in the vertical direction.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">PixelFilter
"triangle" 3 3</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiPixelFilter">Spec</A>; Book p. 176</TD></TR><TR>
<TD COLSTART="1">filterfunc</TD><TD COLSTART="2">function</TD><TD
COLSTART="3">gaussian</TD><TD COLSTART="4">Type of filter.</TD></TR><TR><TD
COLSTART="1">xwidth</TD><TD COLSTART="2">floats</TD><TD
COLSTART="3">2</TD><TD COLSTART="4">The horizontal width of the filter.</TD></TR><TR
><TD COLSTART="1">ywidth</TD><TD COLSTART="2">floats</TD><TD
COLSTART="3">2</TD><TD COLSTART="4">The vertical width of the filter.</TD></TR>
</TABLE>

**QUANTIZATION**

<TABLE><TR><TH COLSTART="1">Option</TH><TH
COLSTART="2">Type</TH>
<TH COLSTART="3">Default</TH><TH COLSTART="4">Description</TH></TR><TR
><TD COLSTART="1">Exposure 2.3 1.0</TD><TD COLSTART="2"></TD><TD COLSTART="3"></TD>
<TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiExposure">Spec</A>; Book
p. 180</TD></TR><TR><TD COLSTART="1">gain</TD><TD COLSTART="2">float</TD>
<TD COLSTART="3">1.0</TD><TD COLSTART="4">Gain of the exposure process.</TD></TR><TR
><TD COLSTART="1">gamma</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">1.0</TD><TD COLSTART="4">Gamma of the exposure process.</TD></TR><TR>
<TD COLSTART="1" COLSPAN="3">Quantize "rgba" 255 0 255 0.5</TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiQuantize">Spec</A>; Book p.
183</TD></TR><TR><TD COLSTART="1">one</TD><TD COLSTART="2">integer</TD>
<TD COLSTART="3">255</TD><TD COLSTART="4">Integer pixel value of white.</TD></TR><TR
><TD COLSTART="1">minimum</TD><TD COLSTART="2">integer</TD><TD
COLSTART="3">0</TD><TD COLSTART="4">Minimum legal pixel value.</TD></TR><TR><TD
COLSTART="1">maximum</TD><TD COLSTART="2">integer</TD><TD
COLSTART="3">255</TD><TD COLSTART="4">Maximum legal pixel value.</TD></TR><TR><TD
COLSTART="1">ditheramplitude</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">0.5</TD><TD COLSTART="4">Random dithering amplitude.</TD></TR><TR><TD
COLSTART="1" COLSPAN="3">Quantize "z" 32767 0 32767 0</TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiQuantize">Spec</A>; Book p.
183</TD></TR><TR><TD COLSTART="1">one</TD><TD COLSTART="2">integer</TD>
<TD COLSTART="3">0</TD><TD COLSTART="4">Integer depth value of far-plane
distance.</TD></TR>
<TR><TD COLSTART="1">minimum</TD><TD COLSTART="2">integer</TD><TD
COLSTART="3">-</TD><TD COLSTART="4">Minimum legal depth value.</TD></TR><TR><TD
COLSTART="1">maximum</TD><TD COLSTART="2">integer</TD><TD
COLSTART="3">-</TD><TD COLSTART="4">Maximum legal depth value.</TD></TR><TR><TD
COLSTART="1">ditheramplitude</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">-</TD><TD COLSTART="4">Random dithering amplitude.</TD></TR>
</TABLE>

**MISCELLANEOUS OPTIONS**

| Option | Type | Default | Description |
|---|---|---|---|
| Hider "hidden" |  |  | [Spec](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiHider); Book p. 54 |
| type | token | "hidden" | Type of hidden surface algorithm performed. |

**PhotoRealistic RenderMan-SPECIFIC OPTIONS**

<TABLE><TR><TH COLSTART="1">Parameter</TH><TH
COLSTART="2">Type
</TH><TH COLSTART="3">Default</TH><TH COLSTART="4">Description</TH></TR>
<TR><TD COLSTART="1" COLSPAN="3">Option "limits" "bucketsize"
[4 4]</TD>
<TD COLSTART="4">Manual p. 10</TD></TR><TR><TD COLSTART="1">bucketsize</TD>
<TD COLSTART="2">2 integers</TD><TD COLSTART="3">16, 16</TD><TD COLSTART="4">Dimensions
of pixel blocks the screen gets divided	into for resolving visible surface
calculations.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">Option "limits"
"gridsize" [128]</TD><TD COLSTART="4">Manual p. 10</TD></TR><TR><TD
COLSTART="1">gridsize</TD><TD COLSTART="2">integer</TD><TD
COLSTART="3">256</TD><TD COLSTART="4">The maximum number of micropolygons
shaded at once.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">Option "limits"
"texturememory" [2048]     </TD><TD COLSTART="4">Manual p. 11</TD></TR><TR
><TD COLSTART="1">texturememory</TD><TD COLSTART="2">integer</TD><TD
COLSTART="3">256</TD><TD COLSTART="4">Maximum size (in Kbytes) of the texture
data cache.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">Option "limits"
"eyesplits" 10</TD><TD COLSTART="4">Manual p. 11</TD></TR><TR><TD
COLSTART="1">eyesplits</TD><TD COLSTART="2">integer</TD><TD
COLSTART="3">10</TD><TD COLSTART="4">The failure detection threshold which
determines the	maximum number of eye-plane splits.</TD></TR><TR><TD
COLSTART="1" COLSPAN="3">Option "shadow" "bias0" 0.45 "bias1"
1.0</TD><TD COLSTART="4">Manual p. 12</TD></TR><TR><TD
COLSTART="1">bias0</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">0.15</TD><TD COLSTART="4">Bias guards against the problem of
surface self-shadowing.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">Option "searchpath"
[".:/usr/lcl/prman/lib/shaders"]</TD><TD COLSTART="4">Manual p. 12</TD></TR>
<TR><TD COLSTART="1">shader</TD><TD COLSTART="2">string</TD><TD
COLSTART="3" COLSPAN="2">".:/usr/local/prman/prman/lib/shaders"</TD></TR><TR
><TD COLSTART="1"></TD><TD COLSTART="2"></TD><TD COLSTART="3" COLSPAN="2">A
search path definition for shader files. (The syntax for the path depends on the
operating system. UNIX is used here only by way of example.)</TD></TR><TR><TD
COLSTART="1" COLSPAN="3">Option "searchpath" ["texdir"]</TD><TD
COLSTART="4">Manual p. 12</TD></TR><TR><TD COLSTART="1">texture</TD>
<TD COLSTART="2">string</TD><TD COLSTART="3">"."</TD><TD
COLSTART="4">A search path definition for texture files.</TD></TR><TR><TD
COLSTART="1" COLSPAN="3">Option "rib" "format" "binary"
</TD><TD COLSTART="4">Manual p. 12</TD></TR><TR><TD
COLSTART="1">format</TD><TD COLSTART="2">token</TD><TD
COLSTART="3">"ascii"</TD><TD COLSTART="4">RIB file output format
(ascii or binary).</TD></TR>
</TABLE>

**Note:** There are two options that can be enabled through the parameter list of the Display command and one option that can be enabled through the parameter list of the Hider command:

<TABLE><TR><TH COLSTART="1">Parameter</TH><TH
COLSTART="2">Type</TH>
<TH COLSTART="3">Default</TH><TH COLSTART="4">Description</TH></TR><TR
><TD COLSTART="1" COLSPAN="3">Display \xbc  "merge" [1] "origin"
[512 0]</TD><TD COLSTART="4">Manual p. 12</TD></TR><TR><TD
COLSTART="1">merge</TD><TD COLSTART="2">boolean</TD><TD
COLSTART="3">0</TD><TD COLSTART="4">Allows framebuffers to be configured to
merge the generated image over an existing image.</TD></TR><TR><TD
COLSTART="1">origin</TD><TD COLSTART="2">2 integers</TD><TD
COLSTART="3">0, 0</TD><TD COLSTART="4">Set origin of output window on a frame
buffer device.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">Hider \xbc  "jitter"
[0]</TD><TD COLSTART="4">Manual p. 11</TD></TR><TR><TD
COLSTART="1">jitter</TD><TD COLSTART="2">boolean</TD><TD
COLSTART="3">1</TD><TD COLSTART="4">The default hider, "hidden", has
one parameter option	which enables/disables stochastic sampling, jitter.</TD></TR>
</TABLE>

#### RenderMan ATTRIBUTES

**SHADING ATTRIBUTES**

<TABLE><TR><TH COLSTART="1">Attribute			</TH><TH
COLSTART="2">Type</TH><TH COLSTART="3">Default</TH><TH
COLSTART="4">Description</TH></TR><TR><TD COLSTART="1" COLSPAN="2">Color [.3
.9 .1]	</TD><TD COLSTART="3"></TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiColor">Spec</A>; Book p. 213</TD></TR>
<TR><TD COLSTART="1">color		</TD><TD COLSTART="2">color</TD><TD
COLSTART="3">color (1, 1, 1)	</TD><TD COLSTART="4">The reflective color of the
object.</TD></TR><TR><TD COLSTART="1" COLSPAN="2">Opacity [.7 0 0]	</TD><TD
COLSTART="3"></TD><TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiOpacity">Spec</A>;
Book p. 213</TD></TR><TR><TD COLSTART="1">color	</TD><TD
COLSTART="2">color</TD><TD COLSTART="3">color (1, 1, 1)	</TD><TD COLSTART="4">The
opacity of the object.</TD></TR>
<TR><TD COLSTART="1" COLSPAN="3">TextureCoordinates [.1 .9 .9 .1 .1 .9 .9 .9]
</TD><TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiTextureCoordinates">Spec</A>;
Book p. 251</TD></TR><TR><TD COLSTART="1">s1,t1			</TD><TD
COLSTART="2">2 floats</TD><TD COLSTART="3">(0, 0)</TD><TD COLSTART="4">Upper
left parametric primitive texture coordinate.</TD></TR><TR><TD
COLSTART="1">s2,t2			</TD><TD COLSTART="2">2 floats</TD><TD
COLSTART="3">(1, 0)</TD><TD COLSTART="4">Upper right parametric primitive
texture coordinate.</TD></TR><TR><TD COLSTART="1">s3,t3			</TD><TD
COLSTART="2">2 floats</TD><TD COLSTART="3">(0, 1)</TD><TD COLSTART="4">Lower
left parametric primitive texture coordinate.</TD></TR><TR><TD
COLSTART="1">s4,t4		</TD><TD COLSTART="2">2 floats</TD><TD
COLSTART="3">(1, 1)	</TD><TD COLSTART="4">Lower right parametric primitive
texture coordinate.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">LightSource "spotlight"
2 "coneangle" 5</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiLightSource">Spec</A>; Book p. 216</TD></TR><TR><TD
COLSTART="1">Light Sources			</TD><TD COLSTART="2">shader list</TD>
<TD COLSTART="3">"null"</TD><TD COLSTART="4">Add to the list of
active light source shaders.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">Surface
"wood" "roughness" 0.3 "grain" 8</TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiSurface">Spec</A>; Book p. 231</TD></TR>
<TR><TD COLSTART="1">Surface			</TD><TD COLSTART="2">shader</TD><TD
COLSTART="3">"defaultsurface"</TD><TD COLSTART="4">A shader
controlling the surface shading model.</TD></TR><TR><TD
COLSTART="1" COLSPAN="2">Atmosphere "fog"</TD><TD COLSTART="3"></TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiAtmosphere">Spec</A>; Book p.
235</TD></TR><TR><TD COLSTART="1">Atmosphere			</TD><TD
COLSTART="2">shader</TD><TD COLSTART="3">"null"</TD><TD COLSTART="4">A
volume shader that specifies how the color of light changes as it travels from a
visible surface to the eye.</TD></TR><TR><TD COLSTART="1" COLSPAN="2">ShadingRate
0.25</TD><TD COLSTART="3"></TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiShadingRate">Spec</A>; Book p. 214</TD></TR><TR><TD
COLSTART="1">size			</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">0.25</TD><TD COLSTART="4">Maximum distance between shading
samples on a	surface.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">ShadingInterpolation
"smooth"</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiShadingInterpolation">Spec</A>; Book p. 215</TD></TR>
<TR><TD COLSTART="1">type			</TD><TD COLSTART="2">token</TD><TD
COLSTART="3">"constant"</TD><TD COLSTART="4">How the results of
shading are interpolated across a polygon.</TD></TR><TR><TD COLSTART="1">Matte
1</TD><TD COLSTART="2"></TD><TD COLSTART="3"></TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiMatte">Spec</A>; Book p. 216</TD></TR><TR><TD
COLSTART="1">onoff			</TD><TD COLSTART="2">boolean</TD><TD
COLSTART="3">0</TD><TD COLSTART="4">Make surfaces opaque to the rendering
program, but transparent to the output.</TD></TR>
</TABLE>

**GEOMETRIC ATTRIBUTES**

<TABLE><TR><TH COLSTART="1">Attribute</TH><TH
COLSTART="2">Type</TH><TH COLSTART="3">Default</TH><TH
COLSTART="4">Description</TH></TR><TR><TD COLSTART="1" COLSPAN="3">GeometricApproximation
"flatness" 2.5</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiGeometricApproximation">Spec</A>; Book p. 172</TD></TR>
<TR><TD COLSTART="1">flatness	</TD><TD COLSTART="2">float
</TD><TD COLSTART="3">(turned off)	</TD><TD COLSTART="4">The largest deviation
of an approximation of a surface from the true surface in raster coordinates.</TD></TR>
<TR><TD COLSTART="1" COLSPAN="2">Orientation "rh"</TD>
<TD COLSTART="3"></TD>
<TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiOrientation">Spec</A>;
Book p. 121</TD></TR><TR><TD COLSTART="1">orientation			</TD><TD
COLSTART="2">token</TD><TD COLSTART="3">"outside"</TD><TD
COLSTART="4">Define primitives in left- or right-handed coordinate		system.</TD></TR>
<TR><TD COLSTART="1">Sides 1</TD><TD COLSTART="2"></TD><TD COLSTART="3"></TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiSides">Spec</A>1; Book p. 119</TD></TR>
<TR><TD COLSTART="1">sides			</TD><TD COLSTART="2">integer</TD><TD
COLSTART="3">2</TD><TD COLSTART="4">Whether surfaces are to be backface
culled. </TD></TR><TR><TD COLSTART="1">Displacement "bumpy"</TD><TD
COLSTART="2"></TD><TD COLSTART="3"></TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiDisplacement">Spec</A>; Book p. 260</TD></TR><TR><TD
COLSTART="1">Displacement		</TD><TD COLSTART="2">shader</TD><TD
COLSTART="3">"null"</TD><TD COLSTART="4">Displacement shader
specifying small changes in surface geometry.</TD></TR><TR><TD
COLSTART="1" COLSPAN="3">Basis "bezier" 1 [-1 3 -3 1 3 -6 3 0 -3 3 0
0 1 0 0 0] 1	</TD><TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiBasis">Spec
;</A>Book p. 93</TD></TR><TR><TD COLSTART="1">ubasis, vbasis</TD><TD
COLSTART="2">2 matrices</TD><TD COLSTART="3">Bezier, Bezier</TD><TD
COLSTART="4">Basis matrices for bicubic patches.</TD></TR><TR><TD COLSTART="1">ustep, vstep</TD><TD COLSTART="2">2 integers</TD><TD
COLSTART="3">3,3</TD><TH COLSTART="4"></TH></TR><TR><TD COLSTART="1">TrimCurve</TD>
<TH COLSTART="2"></TH><TH COLSTART="3"></TH><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiTrimCurve">Spec</A>Book p. 249</TD></TR><TR><TD COLSTART="1">ncurves</TD><TH COLSTART="2"></TH><TH COLSTART="3"></TH>
<TD COLSTART="4">A list of trim curves which bound NURBS.</TD></TR><TR><TD COLSTART="1">order</TD><TH COLSTART="2"></TH><TH COLSTART="3"></TH>
<TH COLSTART="4"></TH></TR><TR><TD COLSTART="1">knot</TD><TH
COLSTART="2"></TH><TH COLSTART="3"></TH><TH COLSTART="4"></TH></TR><TR><TD COLSTART="1">min</TD><TH COLSTART="2"></TH><TH COLSTART="3"></TH><TH
COLSTART="4"></TH></TR><TR><TD COLSTART="1">max</TD><TH
COLSTART="2"></TH><TH COLSTART="3"></TH><TH COLSTART="4"></TH></TR><TR><TD COLSTART="1">n</TD><TH COLSTART="2"></TH><TH COLSTART="3"></TH><TH
COLSTART="4"></TH></TR><TR><TD COLSTART="1">u</TD><TH
COLSTART="2"></TH><TH COLSTART="3"></TH><TH COLSTART="4"></TH></TR><TR><TD COLSTART="1">v</TD><TH COLSTART="2"></TH><TH COLSTART="3"></TH><TH
COLSTART="4"></TH></TR><TR><TD COLSTART="1">w</TD><TH
COLSTART="2"></TH><TH COLSTART="3"></TH><TH COLSTART="4"></TH></TR>
</TABLE>

**PHOTOREALISTIC RENDERMAN-SPECIFIC ATTRIBUTES**

<TABLE><TR><TH COLSTART="1">Parameter</TH><TH
COLSTART="2">Type</TH><TH COLSTART="3">Default</TH><TH
COLSTART="4">Description</TH></TR><TR><TD COLSTART="1" COLSPAN="3">Attribute "dice"
"binary" [1]</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiAttribute">Spec</A>; Book p. 183</TD></TR><TR><TD
COLSTART="1">binary
</TD><TD COLSTART="2">boolean</TD><TD COLSTART="3">0</TD><TD COLSTART="4">Whether
lowest level patches get diced into a grid of micropolygons with power-of-two
dimensions.</TD></TR><TR><TD COLSTART="1" COLSPAN="4">Attribute "displacementbound"
"sphere" [1.3] "coordinatesystem" ["shader"]</TD></TR><TR
><TD COLSTART="1"></TD><TD COLSTART="2"></TD><TD COLSTART="3"></TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiAttribute">Spec</A>; Book p.
183</TD></TR><TR><TD COLSTART="1">sphere</TD>
<TD COLSTART="2">float</TD><TD COLSTART="3">0.0</TD><TD COLSTART="4">coordinatesystem
string "object"	Increases the sizes of calculated bounding boxes to
account for effects of displacement mapping.</TD></TR><TR><TD
COLSTART="1" COLSPAN="3">Attribute "identifier" "name" "ball"</TD>
<TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiAttribute">Spec</A> ; Book
p. 183</TD></TR>
<TR><TD COLSTART="1">name</TD><TD COLSTART="2">string</TD><TD
COLSTART="3">NULL</TD><TD COLSTART="4">Assign a name to an individual
primitive.</TD></TR>
</TABLE>

**The following calls are not implemented by PhotoRealistic RenderMan.**

<TABLE><TR><TH COLSTART="1">Parameter</TH><TH
COLSTART="2">Type</TH><TH COLSTART="3">Default</TH><TH
COLSTART="4">Description</TH></TR>
<TR><TD COLSTART="1" COLSPAN="3">ColorSamples 1 [.333 .333 .333] [1.0 1.0 1.0]</TD>
<TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiColorSamples">Spec</A>;
Book p. 43</TD></TR>
<TR><TD COLSTART="1">n	</TD><TD COLSTART="2">integer</TD><TD
COLSTART="3">3	</TD><TD COLSTART="4">Number of color components in colors.</TD></TR>
<TR><TD COLSTART="1">fromRGB		</TD><TD COLSTART="2">array</TD><TD
COLSTART="3">(identity)	</TD><TD COLSTART="4">Matrix conversion from RGB to
color.</TD></TR><TR><TD COLSTART="1">toRGB			</TD><TD
COLSTART="2">array</TD><TD COLSTART="3">(identity)</TD><TD COLSTART="4">Matrix
conversion to RGB from color.</TD></TR><TR><TD COLSTART="1" COLSPAN="2">RelativeDetail
3.0	</TD><TD COLSTART="3"></TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiRelativeDetail">Spec</A>; Book p. 196</TD></TR><TR>
<TD COLSTART="1">relativedetail	</TD><TD COLSTART="2">float
</TD><TD COLSTART="3">1.0</TD><TD COLSTART="4">A multiplicative factor used to
change level of detail.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">
AreaLightSource "ambient" 2 "intensity" 1	</TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiAreaLightSource">Spec</A>;
Book p. 225</TD></TR><TR><TD COLSTART="1">Area Light Sources
</TD><TD COLSTART="2">shader</TD><TD COLSTART="3">"null"</TD><TD
COLSTART="4">The area light source that is being defined.</TD></TR><TR><TD
COLSTART="1" COLSPAN="2">Interior "water"
</TD><TD COLSTART="3"></TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiInterior">Spec</A>; Book p. 235</TD></TR><TR><TD
COLSTART="1">Interior Volume			</TD><TD COLSTART="2">shader</TD><TD
COLSTART="3">"null"</TD><TD COLSTART="4">A volume shader that
specifies how the color of light			is changed as it traverses a volume in space.</TD></TR>
<TR><TD COLSTART="1" COLSPAN="2">Exterior "fog"</TD><TD COLSTART="3"></TD>
<TD COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiExterior">Spec</A>; Book
p. 235</TD></TR><TR><TD COLSTART="1">Exterior Volume			</TD><TD
COLSTART="2">shader</TD><TD COLSTART="3">"null"</TD><TD COLSTART="4">A
volume shader that specifies how the color of light			is changed as it traverses
a volume in space.</TD></TR>
<TR><TD COLSTART="1" COLSPAN="3">Bound [0 0.5 0 0.5 0.9 1]	</TD><TD
COLSTART="4"><A href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiBound">Spec</A>; Book p. 125</TD></TR>
<TR><TD COLSTART="1">xmin			</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">(infinite)</TD><TD COLSTART="4">Coordinate for left side of
bounding box.</TD></TR><TR><TD COLSTART="1">xmax			</TD><TD
COLSTART="2">float</TD><TD COLSTART="3">(infinite)</TD><TD COLSTART="4">Coordinate
for right side of bounding box.</TD></TR><TR><TD COLSTART="1">ymin
</TD><TD COLSTART="2">float</TD><TD COLSTART="3">(infinite)</TD><TD
COLSTART="4">Coordinate for bottom of bounding box.</TD></TR><TR><TD
COLSTART="1">ymax		</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">(infinite)</TD><TD COLSTART="4">Coordinate for top of bounding
box.</TD></TR><TR><TD COLSTART="1">zmin	</TD><TD COLSTART="2">float</TD>
<TD COLSTART="3">(infinite)</TD><TD COLSTART="4">Coordinate for front of
bounding box.</TD></TR><TR><TD COLSTART="1">zmax		</TD><TD
COLSTART="2">float</TD><TD COLSTART="3">(infinite)</TD><TD COLSTART="4">Coordinate
for back of bounding box.</TD></TR><TR><TD COLSTART="1" COLSPAN="3">DetailRange
[0 0 10 20]	</TD><TD COLSTART="4"><A
href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/graphicsState.html#RiDetailRange">Spec</A>; Book p. 197</TD></TR><TR><TD
COLSTART="1">minvisible			</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">0</TD><TD COLSTART="4">Current range of detail.  If the current
detail is in this 	range, geometric primitives are rendered.</TD></TR><TR><TD
COLSTART="1">lowertransition		</TD><TD COLSTART="2">float</TD><TD
COLSTART="3">0</TD><TD COLSTART="4"></TD></TR><TR><TD
COLSTART="1">uppertransition	</TD><TD COLSTART="2">float	</TD><TD
COLSTART="3">infinity</TD><TD COLSTART="4"></TD></TR><TR><TD
COLSTART="1">maxvisible	</TD><TD COLSTART="2">float	</TD><TD
COLSTART="3">infinity</TD><TD COLSTART="4"></TD></TR>
</TABLE>
