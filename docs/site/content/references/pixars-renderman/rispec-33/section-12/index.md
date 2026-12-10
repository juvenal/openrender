---
title: "Section 12 - Shader Execution Environment"
draft: true
sidebar: references
weight: 12
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

> [Surface Shaders](#Surface.shaders)[Light Source Shaders](#Light.source.shaders)[Volume Shaders](#Volume.shaders)[Displacement
> Shaders](#Displacement.shaders)[Imager Shaders](#Imager.shaders)

---

When a shader is attached to a geometric primitive it inherits a set of
*varying* variables that completely defines the environment in the
neighborhood of the surface element being shaded. These state variables are
predefined and should not be declared in a Shading Language program. It is the
responsibility of the rendering program to properly initialize these variables
before a shader is executed.

All the predefined variables which are available to each type of shader
are shown in:

- [Table 12.1 Predefined Surface Shader Variables](#Table.12.1)
- [Table 12.2 Predefined Light Source Variables](#Table.12.2)
- [Table 12.3 Predefined Volume Shader Variables](#Table.12.3)
- [Table 12.4 Predefined Displacement Shader Variables](#Table.12.4)
- [Table 12.5 Predefined Imager Shader Variables](#Table12.5)

In these tables the top section describes state variables that can be read
by the shader. The bottom section describes the state variables that are the
expected results of the shader. By convention, capitalized variables refer to
points and colors, while lower-case variables are floats. If the first character
of a variable's name is a C or O, the variable refers to a color or opacity,
respectively. Colors and opacities are normally attached to light rays; this is
indicated by appending a lowercase subscript. A lowercase *d* prefixing
a variable name indicates a derivative.

All predefined variables are considered to be read-only, with the
exception of the result variables, which are read-write in the appropriate
shader type, and Cs, Os, N, s and t, which are read-write in any shader in which
they are readable. Vectors are not normalized by default.

### <a id="Surface.shaders"></a>Surface Shaders

The geometry is characterized by the surface position P which is a
function of the surface parameters *(u,v)*. The rate of change of
surface parameters are available as *(du,dv)*. The parametric
derivatives of position are also available as *dPdu* and *dPdv*.
The actual change in position between points on the surface is given by
P(u+du)=P+dPdu\*du and P(v+dv)=P+dPdv\*dv. The calculated geometric normal
perpendicular to the tangent plane at P is Ng. The shading normal N is initially
set equal to Ng unless normals are explicitly provided with the geometric
primitive. The shading normal can be changed freely; the geometric normal is
automatically recalculated by the renderer when P changes, and cannot be changed
by shaders. The texture coordinates are available as
*(s,t)*. [Figure 12.1](#Figure.12.1) shows a small surface
element and its associated state.

The optical environment in the neighborhood of a surface is described by
the incident ray `I` and light rays `L`. The incoming
rays come either directly from light sources or indirectly from other surfaces.
The direction of each of these rays is given by `L`; this direction
points from the surface towards the source of the light. A surface shader
computes the outgoing light in the direction `-I` from all the
incoming light. The color and opacity of the outgoing ray is `Ci`
and `Oi`. (Rays have an opacity so that compositing can be done
after shading. In a ray tracing environment, opacity is normally not computed.)
If either `Ci` or `Oi` are not set, they default to
black and opaque, respectively.

---

**<a id="Figure.12.1"></a>Figure 12.1 Surface shader state**

[![](Figure.12.1.gif)](Figure.12.1.big.gif)

(click on image to view a larger version)

---

**<a id="Table.12.1"></a>Table 12.1 Predefined Surface Shader
Variables**

<table>
<tr>
<th>Name			</th><th>Type</th>
<th>Storage Class</th><th>Description</th>
</tr>
<tr>
<td>Cs		 			</td><td>color</td><td>varying/uniform</td>
<td>Surface color</td>
</tr>
<tr><td>Os</td><td>color</td><td>varying/uniform</td><td>Surface
opacity
</td>
</tr>
<tr>
<td>P			</td><td>point</td><td>varying</td><td>Surface position</td>
</tr>
<tr>
<td>dPdu		</td><td>vector</td><td>varying</td><td>Derivative of surface position along u
</td>
</tr>
<tr>
<td>dPdv			</td><td>vector</td><td>varying</td><td>Derivative of surface position along
v
</td>
</tr>
<tr>
<td>N			</td><td>normal</td><td>varying</td><td>Surface shading normal
</td>
</tr>
<tr>
<td>Ng			</td><td>normal</td><td>varying/uniform</td><td>Surface geometric normal
</td>
</tr>
<tr>
<td>u,v		</td><td>float</td><td>varying</td><td>Surface parameters
</td>
</tr>
<tr>
<td>du,dv		</td><td>float</td><td>varying/uniform</td><td>Change in surface parameters
</td>
</tr>
<tr>
<td>s,t			</td><td>float</td><td>varying</td><td>Surface texture coordinates
</td>
</tr>
<tr>
<td>L			</td><td>vector</td><td>varying/uniform</td><td>Incoming light ray
direction*
</td>
</tr>
<tr>
<td>Cl			</td><td>color</td><td>varying/uniform</td><td>Incoming light ray color*
</td>
</tr>
<tr>
<td>Ol			</td><td>color</td><td>varying/uniform</td><td>Incoming light ray opacity*
</td>
</tr>
<tr>
<td>E		</td><td>point</td><td>uniform</td><td>Position of the eye
</td>
</tr>
<tr>
<td>I
</td><td>vector</td><td>varying</td><td>Incident
ray direction</td>
</tr>
<tr>
<td>ncomps			</td><td>float</td>
<td>uniform</td><td>Number of color components</td>
</tr>
<tr><td>time			</td><td>float</td><td>uniform</td>
<td>Current shutter time
</td>
</tr>
<tr>
<td>dtime</td><td>float</td><td>uniform</td><td>The
      amount of time covered by this shading sample</td>
</tr>
<tr>
<td>dPdtime</td><td>vector</td><td>varying</td><td>How
      the surface position P is changing per unit time, as described by motion
      blur in the scene.</td>
</tr>
<tr>
<td colspan="4"> </td><td colspan="4"></td><td colspan="4"></td><td colspan="4">
</td>
</tr>
<tr>
<td>Ci			</td><td>color</td><td>varying</td><td>Incident ray color
</td>
</tr>
<tr>
<td>Oi			</td><td>color</td><td>varying</td><td>Incident ray opacity
</td>
</tr>
</table>

\* Available only inside illuminance statements.

---

### <a id="Light.source.shaders"></a>Light Source Shaders

A light source shader is slightly different (see [Figure
12.2, Light source shader state](#Figure.12.2)). It computes the amount of light cast along
the direction `L` which arrives at some point in space `Ps`.
The color of the light is `Cl` while the opacity is `Ol`.
The geometric parameters described above (`P, du, N`, etc.) are
available in light source shaders; however, they are the parameters of the light
emitting surface (e.g., the surface of an area light source)--*not* the
parameters of any primitive being illuminated. If the light source is a point
light, `P` is the origin of the light source shader space and the
other geometric parameters are zero. If either `Cl` or `Ol`
are not set, they default to black and opaque, respectively.

---

**<a id="Figure.12.2"></a>Figure 12.2 Light Source Shader State**

[![](Figure.12.2.gif)](Figure.12.2.big.gif)

(click on image to view a larger version)

---

**<a id="Table.12.2"></a>Table 12.2 Predefined Light Source Variables**

<table>
<tr>
<th>Name			</th><th>Type</th>
<th>Storage Class</th><th>Description</th>
</tr>
<tr>
<td>P			</td><td>point</td><td>varying</td><td>Surface position</td>
</tr>
<tr>
<td>dPdu		</td><td>vector</td><td>varying</td><td>Derivative
of surface position along u
</td>
</tr>
<tr>
<td>dPdv			</td><td>vector</td><td>varying</td><td>Derivative of surface position along
v
</td>
</tr>
<tr>
<td>N			</td><td>normal</td><td>varying</td><td>Surface shading normal
</td>
</tr>
<tr>
<td>Ng			</td><td>normal</td><td>varying/uniform</td><td>Surface geometric normal
</td>
</tr>
<tr>
<td>u,v		</td><td>float</td><td>varying</td><td>Surface parameters
</td>
</tr>
<tr>
<td>du,dv		</td><td>float</td><td>varying/uniform</td><td>Change in surface parameters
</td>
</tr>
<tr>
<td>s,t			</td><td>float</td><td>varying</td><td>Surface texture coordinates
</td>
</tr>
<tr>
<td>L			</td><td>vector</td><td>varying/uniform</td><td>Incoming light ray
direction*
</td>
</tr>
<tr>
<td>Ps</td><td>point</td><td>varying</td><td>Position being illuminated</td>
</tr>
<tr>
<td>E		</td><td>point</td><td>uniform</td><td>Position of the eye
</td>
</tr>
<tr>
<td>ncomps			</td><td>float</td><td>uniform</td><td>Number of color components</td>
</tr>
<tr>
<td>time			</td><td>float</td><td>uniform</td>
<td>Current shutter time
</td>
</tr>
<tr>
<td>dtime			</td><td>float</td><td>uniform</td>
<td>The amount of time covered by this shading sample.
</td>
</tr>
<tr>
<th><br/><br/></th><th><br/><br/></th><th><br/><br/></th><td><br/><br/></td>
</tr>
<tr>
<td>Cl				</td><td>color</td><td>varying/uniform</td>
<td>Outgoing light ray color</td>
</tr>
<tr>
<td>Ol				</td><td>color</td><td>varying/uniform</td>
<td>Outgoing light ray opacity
</td>
</tr>
</table>

\* Only available inside solar or illuminate statements.

---

### <a id="Volume.shaders"></a>Volume Shaders

A volume shader is not associated with a surface, but rather attenuates a
ray color as it travels through space. As such, it does not have access to any
geometric surface parameters, but only to the light ray `I` and its
associated values. The shader computes the new ray color at the ray origin
`P-I`. The length of `I` is the distance traveled
through the volume from the origin of the ray to the point `P`.

**<a id="Table.12.3"></a>Table 12.3 Predefined Volume Shader
Variables**

<table>
<tr>
<th>Name			</th><th>Type</th>
<th>Storage Class</th><th>Description</th>
</tr>
<tr>
<td>P			</td><td>point</td><td>varying</td><td>Light ray origin</td>
</tr>
<tr>
<td>E		</td><td>point</td><td>uniform</td><td>Position
of the eye
</td>
</tr>
<tr>
<td>I		</td><td>vector</td><td>varying</td><td>Incident
      ray direction</td>
</tr>
<tr>
<td>Ci</td><td>color</td><td>varying</td><td>Ray color</td>
</tr>
<tr>
<td>Oi			</td><td>color</td><td>varying</td><td>Ray
opacity</td>
</tr>
<tr>
<td>ncomps		</td><td>float</td><td>uniform</td><td>Number of color components</td>
</tr>
<tr><td>time			</td><td>float</td><td>uniform</td>
<td>Current shutter time</td>
</tr>
<tr>
<td>dtime			</td><td>float</td><td>uniform</td>
<td>The amount of time covered by this
  shading sample.
</td>
</tr>
<tr>
<th><br/><br/></th>
<th><br/><br/></th><th><br/><br/></th><th><br/><br/></th>
</tr>
<tr>
<td>Ci		</td><td>color</td><td>varying</td><td>Attenuated
ray color at origin</td>
</tr>
<tr>
<td>Oi	</td><td>color</td>
<td>varying</td><td>Attenuated ray opacity at origin</td>
</tr>
</table>

---

### <a id="Displacement.shaders"></a>Displacement Shaders

The displacement shader environment is very similar to a surface shader,
except that it only has access to the geometric surface parameters. It computes
a new `P` and/or a new `N`. In rendering
implementations that do not support the
*Displacement* capability, modifications to `P` will not
actually move the surface (change the hidden surface elimination calculation);
however, modifications to `N` will still occur correctly.

**<a id="Table.12.4"></a>Table 12.4 Predefined Displacement Shader
Variables**

<table>
<tr>
<th>Name			</th><th>Type</th>
<th>Storage Class</th><th>Description</th>
</tr>
<tr>
<td>P			</td><td>point</td><td>varying</td><td>Surface position</td>
</tr>
<tr>
<td>dPdu		</td><td>vector</td><td>varying</td><td>Derivative
of surface position along u
</td>
</tr>
<tr>
<td>dPdv			</td><td>vector</td><td>varying</td><td>Derivative of surface position along
v
</td>
</tr>
<tr>
<td>N			</td><td>normal</td><td>varying</td><td>Surface shading normal
</td>
</tr>
<tr>
<td>Ng			</td><td>normal</td><td>varying/uniform</td><td>Surface geometric normal
</td>
</tr>
<tr>
<td>I		</td><td>vector</td><td>varying</td><td>Incident
      ray direction</td>
</tr>
<tr>
<td>E			</td><td>point</td><td>uniform</td><td>Position of the eye</td>
</tr>
<tr>
<td>u,v		</td><td>float</td><td>varying</td><td>Surface parameters
</td>
</tr>
<tr>
<td>du,dv		</td><td>float</td><td>varying/uniform</td><td>Change in surface parameters
</td>
</tr>
<tr>
<td>s,t			</td><td>float</td><td>varying</td><td>Surface texture coordinates
</td>
</tr>
<tr>
<td>ncomps			</td><td>float</td><td>uniform</td><td>Number of color components</td>
</tr>
<tr>
<td>time			</td><td>float</td><td>uniform</td>
<td>Current shutter time
</td>
</tr>
<tr>
<td>dtime			</td><td>float</td><td>uniform</td>
<td>The amount of time covered by this
  shading sample.
</td>
</tr>
<tr>
<th><br/><br/></th><th><br/><br/></th><th><br/><br/></th><th><br/><br/></th>
</tr>
<tr>
<td>P		</td><td>point</td><td>varying</td><td>Displaced surface position</td>
</tr>
<tr>
<td>N</td><td>point</td><td>varying</td><td>Displaced
surface shading normal</td>
</tr>
</table>

---

### <a id="Imager.shaders"></a>Imager Shaders

An imager shader manipulates a final pixel color after all of the
geometric and shading processing has concluded. In the context of an imager
shader, `P` is the position of the of the pixel center in *raster
space*, with the `z` component being 0.

**<a id="Table12.5"></a>Table 12.5 Predefined Imager Shader Variables**

<table>
<tr>
<th>Name
</th><th>Type</th><th>Storage Class</th><th>Description</th>
</tr>
<tr>
<td>P			</td><td>point</td><td>varying</td><td>Surface
position
</td>
</tr>
<tr>
<td>Ci			</td><td>color</td><td>varying</td><td>Pixel color
</td>
</tr>
<tr>
<td>Oi			</td><td>color</td><td>varying</td><td>Pixel opacity
</td>
</tr>
<tr>
<td>alpha
</td><td>float</td><td>uniform</td><td>Fractional
pixel coverage</td>
</tr>
<tr>
<td>ncomps			</td><td>float</td>
<td>uniform</td><td>Number of color components
</td>
</tr>
<tr>
<td>time			</td><td>float</td><td>uniform</td><td>Current shutter time
</td>
</tr>
<tr>
<td>dtime			</td><td>float</td><td>uniform</td>
<td>The amount of time covered by this
  shading sample.
</td>
</tr>
<tr>
<td><br/><br/></td><td><br/><br/></td><td><br/><br/></td><td><br/><br/></td>
</tr>
<tr>
<td>Ci
</td><td>color</td><td>varying</td><td>Output
pixel color</td>
</tr>
<tr>
<td>Oi
</td><td>color</td><td>varying</td><td>Output
pixel opacity
</td>
</tr>
</table>

---

*No part of this publication may be reproduced, stored in a retrieval
system, or transmitted, in any form or by any means, electronic, mechanical, photocopying, recording, or otherwise, without the prior
written permission of Pixar. The information in this publication is furnished for informational use only, is subject to change without
notice and should not be construed as a commitment by Pixar. Pixar assumes no responsibility or liability for any errors or inaccuracies
that may appear in this publication.*

{{< pixar-permission >}}
