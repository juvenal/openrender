---
title: "Section 6 - Motion"
draft: true
sidebar: references
weight: 6
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

Some rendering programs are capable of performing temporal antialiasing and motion blur. Motion blur is specified through *moving transformations* and *moving geometric primitives*. Appearance parameters, such as color, opacity, and shader variables can also be changed during a frame. To specify objects that vary over time several copies of the same object are created, each with different parameters at different times within a frame. The times that actually contribute to the motion blur are set with the **RiShutter** command. Parameter values change linearly over the intervals between knots. There is no limit to the number of time values associated with a motion-blurred primitive, although two is usually sufficient.

Rigid body motions and other transformation-based movements are modeled using moving coordinate systems. Moving coordinate systems are created by giving a sequence of transformations at different times and can be concatenated and nested hierarchically. All output primitives are defined in the current object coordinate system and, if that coordinate system is moving, the primitives will also be moving. The extreme case is when the camera is moving, since then all objects in the scene appear to be moving. Moving lights also are handled by placing them in a moving coordinate system. Deforming geometric primitives can also be modeled by giving their parameters at different times.

Moving geometry is created by bracketing the definitions at different times between **RiMotionBegin** and **RiMotionEnd** calls.

------------------------------------------------------------------------

\
**<span id="RiMotionBegin">RiMotionBegin</span>** ( **RtInt** n, **RtFloat** t0, **RtFloat** t1,..., **RtFloat** tnminus1 )\
**<span id="RiMotionEnd">RiMotionEnd</span>** ()

**RiMotionBegin** starts the definition of a moving primitive. *n* is the number of time steps associated with this moving primitive. The times should be in increasing order. Only one type of RenderMan Interface command can be executed within this sequence and only numerical values may be interpolated.

**RiMotionEnd** terminates the definition of the moving primitive.

\
RIB BINDING\
    **MotionBegin** \[ t0 t1... tn-1 \]\
    **MotionEnd** -\
\
SEE ALSO\
    [**RiShutter**](../section-4/#RiShutter)

------------------------------------------------------------------------

For example, assume the following list of commands creates a static translated sphere:

\
    **RtFloat** Kd = 0.8;\
    **RiSurface**( "leather", "Kd", (**RtPointer**)&Kd, RI_NULL );\
    **RiTranslate**( 1., 2., 3. );\
    **RiSphere**( 1., -1., 1., 360., RI_NULL );\

To create a moving, deforming sphere with changing surface qualities, the following might be used:

\
    **RtFloat** Kd\[\] = { 0.8, 0.7 };\
    **RiMotionBegin**( 2, 0., 1. );\
        **RiSurface**( "leather", "Kd", (**RtPointer**)Kd, RI_NULL );\
        **RiSurface**( "leather", "Kd", (**RtPointer**)(Kd+1), RI_NULL );\
    **RiMotionEnd**();\
    **RiMotionBegin**( 2, 0., 1. );\
        **RiTranslate**( 1., 2., 3. );\
        **RiTranslate**( 2., 3., 4. );\
    **RiMotionEnd**();\
    **RiMotionBegin**( 2, 0., 1. );\
        **RiSphere**( 1., -1., 1., 360., RI_NULL );\
        **RiSphere**( 2., -2., 2., 360., RI_NULL );\
    **RiMotionEnd**();\

[Table 6.1, Moving Commands](#Table.6.1), shows which commands may be specified inside a **RiMotionBegin**-**RiMotionEnd** block. If the *Motion Blur* capability is not supported by a particular implementation, only the transformations, geometry and shading parameters from t0 are used to render each moving object.

<table>
<thead>
<tr>
<th>Transformations</th>
<th>Geometry</th>
<th>Shading</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-4/#RiTransform">RiTransform</a><br />
<a href="../section-4/#RiConcatTransform">RiConcatTransform</a><br />
<br />
<a href="../section-4/#RiPerspective">RiPerspective</a><br />
<a href="../section-4/#RiTranslate">RiTranslate</a><br />
<a href="../section-4/#RiRotate">RiRotate</a><br />
<a href="../section-4/#RiScale">RiScale</a><br />
<a href="../section-4/#RiSkew">RiSkew</a><br />
<br />
<a href="../section-4/#RiProjection">RiProjection</a><br />
<a href="../section-4/#RiDisplacement">RiDisplacement</a><br />
RiDeformation</td>
<td><a href="../section-4/#RiBound">RiBound</a><br />
<a href="../section-4/#RiDetail">RiDetail</a><br />
<br />
<a href="../section-5/#RiPolygon">RiPolygon</a><br />
<a href="../section-5/#RiGeneralPolygon">RiGeneralPolygon</a><br />
<a href="../section-5/#RiPointsPolygons">RiPointsPolygons</a><br />
<a href="../section-5/#RiPointsGeneralPolygons">RiPointsGeneralPolygons</a><br />
<a href="../section-5/#RiPatch">RiPatch</a><br />
<a href="../section-5/#RiPatchMesh">RiPatchMesh</a><br />
<a href="../section-5/#RiNuPatch">RiNuPatch</a><br />
<a href="../section-5/#RiSphere">RiSphere</a><br />
<a href="../section-5/#RiCone">RiCone</a><br />
<a href="../section-5/#RiCylinder">RiCylinder</a><br />
<a href="../section-5/#RiHyperboloid">RiHyperboloid</a><br />
<a href="../section-5/#RiParaboloid">RiParaboloid</a><br />
<a href="../section-5/#RiDisk">RiDisk</a><br />
<a href="../section-5/#RiTorus">RiTorus</a><br />
<a href="../section-5/#RiPoints">RiPoints</a><br />
<a href="../section-5/#RiCurves">RiCurves</a><br />
<a href="../section-5/#RiSubdivisionMesh">RiSubdivisionMesh</a><br />
<a href="../section-5/#RiBlobby">RiBlobby</a></td>
<td><a href="../section-4/#RiColor">RiColor</a><br />
<a href="../section-4/#RiOpacity">RiOpacity</a><br />
<br />
<a href="../section-4/#RiLightSource">RiLightSource</a><br />
<a href="../section-4/#RiAreaLightSource">RiAreaLightSource</a><br />
<br />
<a href="../section-4/#RiSurface">RiSurface</a><br />
<a href="../section-4/#RiInterior">RiInterior</a><br />
<a href="../section-4/#RiExterior">RiExterior</a><br />
<a href="../section-4/#RiAtmosphere">RiAtmosphere</a></td>
</tr>
</tbody>
</table>

**<span id="Table.6.1"><span id="Table.6.2">Table 6.1: Moving Commands</span></span>**

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

{{< pixar-permission >}}
