---
title: "Appendix G - RenderMan Interface Quick Reference"
draft: true
sidebar: references
weight: 23
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

[Graphics State](#Graphics.state) \| [Geometric Primitives](#Geometric.primitives) \| [Motion](#Motion) \| [Texture Map Utilities](#Texture.map.utilities) \| [External Resources](#External.resources) \| [Math Functions](#Math.functions) \| [Geometric Functions](#Geometric.functions) \| [Color Functions](#Color.functions) \| [String Functions](#String.functions) \| [Shading and Lighting Functions](#Shading.functions) \| [Texture Mapping Functions](#Texture.mapping.functions) \| [Message Passing Functions](#Message.passing.functions) \| [Renderer State Functions](#Renderer.state.functions)

\

### <span id="Interface.routines">G.1 Interface Routines</span>

**<span id="Graphics.state">Graphics State</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-4/#RiAreaLightSource">RiAreaLightSource</a> (name, parameterlist)</td>
<td>creates an area light and makes it the current area light source. Each subsequent geometric primitive is added to the list of surfaces that define the area light.</td>
</tr>
<tr>
<td><a href="../section-4/#RiAtmosphere">RiAtmosphere</a> (name, parameterlist)</td>
<td>sets the current atmosphere shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiAttribute">RiAttribute</a> (name, parameterlist)</td>
<td>sets the parameters of the attribute name, using the values specified in the token-value list parameterlist.</td>
</tr>
<tr>
<td><a href="../section-4/#RiAttributeBegin">RiAttributeBegin</a> ()<br />
<a href="../section-4/#RiAttributeEnd">RiAttributeEnd</a> ()</td>
<td>pushes and pops the current set of attributes.</td>
</tr>
<tr>
<td><a href="../section-4/#RiBegin">RiBegin</a> ()<br />
<a href="../section-4/#RiEnd">RiEnd</a> ()</td>
<td>initializes and terminates a rendering session.</td>
</tr>
<tr>
<td><a href="../section-4/#RiBound">RiBound</a> (bound)</td>
<td>sets the current bound to bound.</td>
</tr>
<tr>
<td><a href="../section-4/#RiClipping">RiClipping</a> (near, far)</td>
<td>sets the position of the near and far clipping planes along the direction of view.</td>
</tr>
<tr>
<td><a href="../section-4/#RiClippingPlane">RiClippingPlane</a> (p0, p1, p2, n0, n1, n2)</td>
<td>Clip all geometry on the positive side of the plane described by a point and normal.</td>
</tr>
<tr>
<td><a href="../section-4/#RiColor">RiColor</a> (color)</td>
<td>sets the current color to color.</td>
</tr>
<tr>
<td><a href="../section-4/#RiColorSamples">RiColorSamples</a> (n, nRGB, RGBn)</td>
<td>controls the number of color components or samples to be used in specifying colors.</td>
</tr>
<tr>
<td><a href="../section-4/#RiConcatTransform">RiConcatTransform</a> (transform)</td>
<td>concatenates the transformation transform onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiCoordinateSystem">RiCoordinateSystem</a> (space)</td>
<td>marks the coordinate system defined by the current transformation with the name space and saves it.</td>
</tr>
<tr>
<td><a href="../section-4/#RiCoordSysTransform">RiCoordSysTransform</a> (space)</td>
<td>sets the current transformation to be the one previously named with <b>RiCoordinateSystem</b>.</td>
</tr>
<tr>
<td><a href="../section-4/#RiCropWindow">RiCropWindow</a> (xmin, xmax, ymin, ymax)</td>
<td>renders only a subrectangle of the image.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDepthOfField">RiDepthOfField</a> (fstop, focallength, focaldistance)</td>
<td>focaldistance sets the distance along the direction of view at which objects will be in focus.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDetail">RiDetail</a> (bound)</td>
<td>sets the current detail to the area of the bounding box bound in the raster coordinate system.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDetailRange">RiDetailRange</a> (minvisible, lowertransition, uppertransition, maxvisible)</td>
<td>sets the current detail range.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDisplacement">RiDisplacement</a> (name, parameterlist)</td>
<td>sets the current displacement shader to the named shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDisplay">RiDisplay</a> (name, type, mode, parameterlist)</td>
<td>chooses a display by name and sets the type of output being generated.</td>
</tr>
<tr>
<td><a href="../section-4/#RiExposure">RiExposure</a> (gain, gamma)</td>
<td>controls the sensitivity and non-linearity of the exposure process.</td>
</tr>
<tr>
<td><a href="../section-4/#RiExterior">RiExterior</a> (name, parameterlist)</td>
<td>sets the current exterior volume shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiFormat">RiFormat</a> (xresolution, yresolution, pixelaspectratio)</td>
<td>sets the horizontal (xresolution) and vertical (yresolution) resolution (in pixels) of the image to be rendered.</td>
</tr>
<tr>
<td><a href="../section-4/#RiFrameAspectRatio">RiFrameAspectRatio</a> (frameaspectratio)</td>
<td>frameaspectratio is the ratio of the width to the height of the desired image.</td>
</tr>
<tr>
<td><a href="../section-4/#RiFrameBegin">RiFrameBegin</a> (frame)<br />
<a href="../section-4/#RiFrameEnd">RiFrameEnd</a> ()</td>
<td>marks the beginning and end of a single frame of an animated sequence.</td>
</tr>
<tr>
<td><a href="../section-4/#RiGeometricApproximation">RiGeometricApproximation</a> (type, value)</td>
<td>The predefined geometric approximation is "flatness".</td>
</tr>
<tr>
<td><a href="../section-4/#RiHider">RiHider</a> (type, parameterlist)</td>
<td>The standard types are "hidden", "paint", and "null".</td>
</tr>
<tr>
<td><a href="../section-4/#RiIdentity">RiIdentity</a> ()</td>
<td>sets the current transformation to the identity.</td>
</tr>
<tr>
<td><a href="../section-4/#RiIlluminate">RiIlluminate</a> (light, onoff)</td>
<td>If onoff is RI_TRUE and the light source referred to by the RtLightHandle is not currently in the current light source list, add it to the list.</td>
</tr>
<tr>
<td><a href="../section-4/#RiImager">RiImager</a> (name, parameterlist)</td>
<td>selects an imager function programmed in the Shading Language.</td>
</tr>
<tr>
<td><a href="../section-4/#RiInterior">RiInterior</a> (name, parameterlist)</td>
<td>sets the current interior volume shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiLightSource">RiLightSource</a> (name, parameterlist)</td>
<td>creates a non-area light, turns it on, and adds it to the current light source list.</td>
</tr>
<tr>
<td><a href="../section-4/#RiMatte">RiMatte</a> (onoff)</td>
<td>indicates whether subsequent primitives are matte objects.</td>
</tr>
<tr>
<td><a href="../section-4/#RiOpacity">RiOpacity</a> (color)</td>
<td>sets the current opacity to color.</td>
</tr>
<tr>
<td><a href="../section-4/#RiOption">RiOption</a> (name, parameterlist)</td>
<td>sets additional implementation-specific options.</td>
</tr>
<tr>
<td><a href="../section-4/#RiOrientation">RiOrientation</a> (orientation)</td>
<td>sets the current orientation to be either left-handed or right-handed.</td>
</tr>
<tr>
<td><a href="../section-4/#RiPerspective">RiPerspective</a> (fov)</td>
<td>concatenates a perspective transformation onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiPixelFilter">RiPixelFilter</a> (filterfunc, xwidth, ywidth)</td>
<td>performs antialiasing by filtering the geometry (or supersampling) and then sampling at pixel locations.</td>
</tr>
<tr>
<td><a href="../section-4/#RiPixelSamples">RiPixelSamples</a> (xsamples, ysamples)</td>
<td>sets the effective sampling rate in the horizontal and vertical directions</td>
</tr>
<tr>
<td><a href="../section-4/#RiPixelVariance">RiPixelVariance</a> (variation)</td>
<td>sets the amount computed image values are allowed to deviate from the true image values.</td>
</tr>
<tr>
<td><a href="../section-4/#RiProjection">RiProjection</a> (name, parameterlist)</td>
<td>sets the type of projection and marks the current coordinate system before projection as the camera coordinate system.</td>
</tr>
<tr>
<td><a href="../section-4/#RiQuantize">RiQuantize</a> (type, one, min, max, ditheramplitude)</td>
<td>sets the quantization parameters for colors or depth.</td>
</tr>
<tr>
<td><a href="../section-4/#RiRelativeDetail">RiRelativeDetail</a> (relativedetail)</td>
<td>The relative level of detail scales the results of all level of detail calculations.</td>
</tr>
<tr>
<td><a href="../section-4/#RiReverseOrientation">RiReverseOrientation</a> ()</td>
<td>causes the current orientation to be toggled.</td>
</tr>
<tr>
<td><a href="../section-4/#RiRotate">RiRotate</a> (angle, dx, dy, dz)</td>
<td>concatenates a rotation of angle degrees about the given axis onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiScale">RiScale</a> (sx, sy, sz)</td>
<td>concatenates a scaling onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiScreenWindow">RiScreenWindow</a> (left, right, bottom, top)</td>
<td>defines a rectangle in the image plane that gets mapped to the raster coordinate system and that corresponds to the display area selected.</td>
</tr>
<tr>
<td><a href="../section-4/#RiShadingInterpolation">RiShadingInterpolation</a> ()</td>
<td>controls how values are interpolated between shading samples (usually across a polygon).</td>
</tr>
<tr>
<td><a href="../section-4/#RiShadingRate">RiShadingRate</a> (size)</td>
<td>sets the current shading rate to size.</td>
</tr>
<tr>
<td><a href="../section-4/#RiShutter">RiShutter</a> (min, max)</td>
<td>sets the times at which the shutter opens and closes.</td>
</tr>
<tr>
<td><a href="../section-4/#RiSides">RiSides</a> (sides)</td>
<td>If sides is 2, subsequent surfaces are considered two-sided and both the inside and the outside of the surface will be visible.</td>
</tr>
<tr>
<td><a href="../section-4/#RiSkew">RiSkew</a> (angle, dx1, dy1, dz1, dx2, dy2, dz2)</td>
<td>concatenates a skew onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiSurface">RiSurface</a> (name, parameterlist)</td>
<td>sets the current surface shader. name is the name of a surface shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTextureCoordinates">RiTextureCoordinates</a> (s1, t1, s2, t2, s3, t3, s4, t4)</td>
<td>sets the current set of texture coordinates to the values passed as arguments.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTransform">RiTransform</a> (transform)</td>
<td>sets the current transformation to the transformation <i>transform</i>.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTransformBegin">RiTransformBegin</a> ()<br />
<a href="../section-4/#RiTransformEnd">RiTransformEnd</a> ()</td>
<td>saves and restores the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTransformPoints">RiTransformPoints</a> (fromspace, tospace, n, points)</td>
<td>transforms the array of points from the coordinate system fromspace to the coordinate system tospace.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTranslate">RiTranslate</a> ()</td>
<td>concatenates a translation onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiWorldBegin">RiWorldBegin</a> ()<br />
<a href="../section-4/#RiWorldEnd">RiWorldEnd</a> ()</td>
<td>Starts and ends the description of the scene geometry for a specific image.</td>
</tr>
</tbody>
</table>

**<span id="Geometric.primitives">Geometric Primitives</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-5/#RiBasis">RiBasis</a> (ubasis, ustep, vbasis, vstep)</td>
<td>sets the current u-basis to <i>ubasis</i> and the current v-basis to <i>vbasis</i>.</td>
</tr>
<tr>
<td><a href="../section-5/#RiBlobby">RiBlobby</a> (nleaf, ncode, code, nfloats, floats, nstrings, strings, ...)</td>
<td>requests an implicit surface.</td>
</tr>
<tr>
<td><a href="../section-5/#RiCone">RiCone</a> (height, radius, thetamax, parameterlist)</td>
<td>requests a cone.</td>
</tr>
<tr>
<td><a href="../section-5/#RiCurves">RiCurves</a> (type, ncurves, nvertices, wrap, parameterlist)</td>
<td>requests a collection of lines, curves, or ribbons.</td>
</tr>
<tr>
<td><a href="../section-5/#RiCylinder">RiCylinder</a> (radius, zmin, zmax, thetamax, parameterlist)</td>
<td>requests a cylinder.</td>
</tr>
<tr>
<td><a href="../section-5/#RiDisk">RiDisk</a> (height, radius, thetamax, parameterlist)</td>
<td>requests a disk.</td>
</tr>
<tr>
<td><a href="../section-5/#RiGeneralPolygon">RiGeneralPolygon</a> (nloops, nverts, parameterlist)</td>
<td>defines a general planar concave polygon with holes.</td>
</tr>
<tr>
<td><a href="../section-5/#RiGeometry">RiGeometry</a> (type, parameterlist)</td>
<td>provides a standard way of defining an implementation-specific geometric primitive.</td>
</tr>
<tr>
<td><a href="../section-5/#RiHyperboloid">RiHyperboloid</a> (point1, point2, thetamax, parameterlist)</td>
<td>requests a hyperboloid.</td>
</tr>
<tr>
<td><a href="../section-5/#RiNuPatch">RiNuPatch</a> (nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, parameterlist)</td>
<td>creates a single tensor product rational or polynomial non-uniform B-spline surface patch.</td>
</tr>
<tr>
<td><a href="../section-5/#RiObjectBegin">RiObjectBegin</a> ()<br />
<a href="../section-5/#RiObjectEnd">RiObjectEnd</a> ()</td>
<td>begins and ends the definition of an object.</td>
</tr>
<tr>
<td><a href="../section-5/#RiObjectInstance">RiObjectInstance</a> (handle)</td>
<td>creates an instance of a previously defined object.</td>
</tr>
<tr>
<td><a href="../section-5/#RiParaboloid">RiParaboloid</a> (rmax, zmin, zmax, thetamax, parameterlist)</td>
<td>requests a paraboloid.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPatch">RiPatch</a> (type, parameterlist)</td>
<td>define a single bilinear or bicubic patch.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPatchMesh">RiPatchMesh</a> (type, nu, uwrap, nv, vwrap, parameterlist)</td>
<td>specifies in a compact way a quadrilateral mesh of patches.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPoints">RiPoints</a> (npoints, parameterlist)</td>
<td>requests a collection of point-like particles.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPointsPolygons">RiPointsPolygons</a> (npolys, nverts, parameterlist)</td>
<td>defines <i>npolys</i> planar convex polygons that share vertices.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPointsGeneralPolygons">RiPointsGeneralPolygons</a> (npolys, nloops, nverts, verts, parameterlist)</td>
<td>defines <i>npolys</i> planar concave polygons, with holes, that share vertices.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPolygon">RiPolygon</a> (parameterlist)</td>
<td><i>nverts</i> is the number of vertices in a single closed planar convex polygon. <i>parameterlist</i> is a list of token-array pairs where each token is one of the standard geometric primitive variables or a variable which has been defined with <b>RiDeclare</b>.</td>
</tr>
<tr>
<td><a href="../section-5/#RiProcedural">RiProcedural</a> (parameterlist)</td>
<td>defines a procedural primitive.</td>
</tr>
<tr>
<td><a href="../section-5/#RiSolidBegin">RiSolidBegin</a> (operation)<br />
<a href="../section-5/#RiSolidEnd">RiSolidEnd</a> ()</td>
<td>starts and ends the definition of a CSG solid primitive.</td>
</tr>
<tr>
<td><a href="../section-5/#RiSphere">RiSphere</a> (radius, zmin, zmax, thetamax, parameterlist)</td>
<td>requests a sphere.</td>
</tr>
<tr>
<td><a href="../section-5/#RiSubdivisionMesh">RiSubdivisionMesh</a> (scheme, nfaces, nvertices, vertices, ntags, tags, nargs, intargs, floatargs, parameterlist)</td>
<td>requests a subdivision surface mesh.</td>
</tr>
<tr>
<td><a href="../section-5/#RiTorus">RiTorus</a> (majorradius, minorradius, phimin, phimax, thetamax, parameterlist)</td>
<td>requests a torus.</td>
</tr>
<tr>
<td><a href="../section-5/#RiTrimCurve">RiTrimCurve</a> (order, knot, min, max, n, u, v, w)</td>
<td>sets the current trim curve.</td>
</tr>
</tbody>
</table>

**<span id="Motion">Motion</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-6/#RiMotionBegin">RiMotionBegin</a> (n, t0, t1, ..., tnminus1)<br />
<a href="../section-6/#RiMotionEnd">RiMotionEnd</a> ()</td>
<td>starts and ends the definition of a moving primitive.</td>
</tr>
</tbody>
</table>

**<span id="Texture.map.utilities">Texture Map Utilities</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-7/#RiMakeCubeFaceEnvironment">RiMakeCubeFaceEnvironment</a> (px, nx, py, ny, pz, nz, texturename, fov, filterfunc, swidth, twidth, parameterlist)</td>
<td>converts six images in a standard picture file representing six viewing directions into an environment map whose name is <i>texturename</i>.</td>
</tr>
<tr>
<td><a href="../section-7/#RiMakeLatLongEnvironment">RiMakeLatLongEnvironment</a> (picturename, texturename, filterfunc, swidth, twidth, parameterlist)</td>
<td>converts an image in a standard picture file representing a latitude-longitude map whose name is <i>picturename</i> into an environment map whose name is <i>texturename</i>.</td>
</tr>
<tr>
<td><a href="../section-7/#RiMakeShadow">RiMakeShadow</a> (picturename, texturename, parameterlist)</td>
<td>creates a depth image file named <i>picturename</i> into a shadow map whose name is <i>texturename</i>.</td>
</tr>
<tr>
<td><a href="../section-7/#RiMakeTexture">RiMakeTexture</a> (picturename, texturename, swrap, twrap, parameterlist)</td>
<td>converts an image in a standard picture file whose name is <i>picturename</i> into a texture file whose name is <i>texturefile</i>.</td>
</tr>
</tbody>
</table>

**<span id="External.resources">External Resources</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-7/#RiErrorHandler">RiErrorHandler</a> (handler)</td>
<td>sets the user error handling procedure.</td>
</tr>
<tr>
<td><a href="../section-7/#RiArchiveRecord">RiArchiveRecord</a> (type, format, ...)</td>
<td>writes a user data record into a RIB archive file.</td>
</tr>
<tr>
<td><a href="../section-7/#RiReadArchive">RiReadArchive</a> (name, callback, ...)</td>
<td>reads RIB from an archive file.</td>
</tr>
</tbody>
</table>

**<span id="Math.functions">Math Functions</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-15/#abs">abs</a>(x)</td>
<td>returns the absolute value of its argument.</td>
</tr>
<tr>
<td><a href="../section-15/#acos">acos</a>(a)</td>
<td>returns the arc cosine in the range 0 to <i>π</i>.</td>
</tr>
<tr>
<td><a href="../section-15/#asin">asin</a>(a)</td>
<td>returns the arc sine in the range −<i>π/</i>2 to <i>π/</i>2.</td>
</tr>
<tr>
<td><a href="../section-15/#atan">atan</a>(yoverx), <a href="../section-15/#atan">atan</a>(y,x)</td>
<td>with one argument returns the arc tangent in the range −<i>π/</i>2 to <i>π/</i>2 (1 argument) or −<i>π</i> to <i>π</i> (2 arguments).</td>
</tr>
<tr>
<td><a href="../section-15/#ceil">ceil</a>(x)</td>
<td>returns the largest integer (expressed as a float) not greater than <i>x</i> .</td>
</tr>
<tr>
<td><a href="../section-15/#cellnoise">cellnoise</a>(v), <a href="../section-15/#cellnoise">cellnoise</a>(u,v), <a href="../section-15/#cellnoise">cellnoise</a>(pt), <a href="../section-15/#cellnoise">cellnoise</a>(pt,t)</td>
<td>returns a value which is a pseudorandom function of its arguments and is constant within each cell defined by integer lattice points, but discontinuous at integer values. Its value is always between 0 and 1. The domain of this function can be 1-D (one float), 2-D (two floats), 3-D (one point), or 4-D (one point and one float).</td>
</tr>
<tr>
<td><a href="../section-15/#clamp">clamp</a>(a,min,max)</td>
<td>returns min if <i>a &lt; min</i>, max if <i>a &gt; max</i>; otherwise <i>a</i>.</td>
</tr>
<tr>
<td><a href="../section-15/#cos">cos</a>(a)</td>
<td>standard trigonometric function of radian arguments.</td>
</tr>
<tr>
<td><a href="../section-15/#degrees">degrees</a>(rad)</td>
<td>converts from radians to degrees.</td>
</tr>
<tr>
<td><a href="../section-15/#Du">Du</a>(p), <a href="../section-15/#Dv">Dv</a>(p), <a href="../section-15/#Deriv">Deriv</a>(num,den)</td>
<td>computes the derivatives of the arguments. The type returned depends on the type of the first argument. Du and Dv compute the derivatives in the u and v directions, respectively. Deriv computes the derivative of the first argument with respect to the second argument.</td>
</tr>
<tr>
<td><a href="../section-15/#exp">exp</a>(x)</td>
<td>returns pow(e,x).</td>
</tr>
<tr>
<td><a href="../section-15/#filterstep">filterstep</a>(edge,s1,...)</td>
<td>returns a filtered version of step.</td>
</tr>
<tr>
<td><a href="../section-15/#floor">floor</a>(x)</td>
<td>returns the smallest integer (expressed as a float) not smaller than x.</td>
</tr>
<tr>
<td><a href="../section-15/#log">log</a>(x), <a href="../section-15/#log">log</a>(x,base)</td>
<td>returns the natural logarithm of x (x=log(exp(x))) (1 arg.) or the logarithm in the specified base (x=log(pow(base,x),base)) (2 args).</td>
</tr>
<tr>
<td><a href="../section-15/#max">max</a>(a,b,...)</td>
<td>returns the argument with maximum value.</td>
</tr>
<tr>
<td><a href="../section-15/#min">min</a>(a,b,...)</td>
<td>returns the argument with minumum value.</td>
</tr>
<tr>
<td><a href="../section-15/#mix">mix</a>(color0, color1, value)</td>
<td>returns a linearly interpolated color value.</td>
</tr>
<tr>
<td><a href="../section-15/#mod">mod</a>(a,b)</td>
<td>returns 0 &lt;= mod &lt; b such that mod(a, b) = a - nb for an integer n.</td>
</tr>
<tr>
<td><a href="../section-15/#noise">noise</a>(v), <a href="../section-15/#noise">noise</a>(u,v), <a href="../section-15/#noise">noise</a>(pt), <a href="../section-15/#noise">noise</a>(pt,t)</td>
<td>returns a value which is a random function of its arguments. Its value is always between 0 and 1. The domain of this noise function can be 1-D (one float), 2-D (two floats), 3-D (one point), or 4-D (one point and one float).</td>
</tr>
<tr>
<td><a href="../section-15/#pnoise">pnoise</a>(v,vp), <a href="../section-15/#pnoise">pnoise</a>(u,v,up,vp), <a href="../section-15/#pnoise">pnoise</a>(pt,ptp), <a href="../section-15/#pnoise">pnoise</a>(pt,t,ptp,tp)</td>
<td>returns a value like noise, but with the given periods over its domain.</td>
</tr>
<tr>
<td><a href="../section-15/#pow">pow</a>(x,y)</td>
<td>returns <i>x</i><sup>y</sup>.</td>
</tr>
<tr>
<td><a href="../section-15/#radians">radians</a>(deg)</td>
<td>converts from degrees to radians.</td>
</tr>
<tr>
<td><a href="../section-15/#random">random</a>()</td>
<td>returns a float, color, or point whose components are a random number between 0 and 1.</td>
</tr>
<tr>
<td><a href="../section-15/#round">round</a>(x)</td>
<td>returns the integer closest to x.</td>
</tr>
<tr>
<td><a href="../section-15/#sign">sign</a>(x)</td>
<td>returns −1 with a negative argument, 1 with a positive argument, and 0 if its argument is zero.</td>
</tr>
<tr>
<td><a href="../section-15/#sin">sin</a>(a)</td>
<td>standard trigonometric function of radian arguments.</td>
</tr>
<tr>
<td><a href="../section-15/#smoothstep">smoothstep</a>(min, max, value)</td>
<td>returns 0 if value &lt; min, 1 if value &gt; max, and performs a smooth Hermite interpolation between 0 and 1 in the interval min to max.</td>
</tr>
<tr>
<td><a href="../section-15/#spline">spline</a>([basis,] value, f1, f2, ... fn</td>
<td>fits a spline to the control points given. At least four control points must always be given.</td>
</tr>
<tr>
<td><a href="../section-15/#spline">spline</a>([basis,] value, array)</td>
<td>fits a spline to the control points given in the array.</td>
</tr>
<tr>
<td><a href="../section-15/#sqrt">sqrt</a>(x)</td>
<td>returns pow(x,.5).</td>
</tr>
<tr>
<td><a href="../section-15/#step">step</a>(min,value)</td>
<td>returns 0 if value &lt; min; otherwise 1.</td>
</tr>
<tr>
<td><a href="../section-15/#tan">tan</a>(a)</td>
<td>standard trigonometric function of radian arguments.</td>
</tr>
</tbody>
</table>

**<span id="Geometric.functions">Geometric Functions</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-15/#area">area</a>(P)</td>
<td>returns the differential surface area.</td>
</tr>
<tr>
<td><a href="../section-15/#calculatenormal">calculatenormal</a>(P)</td>
<td>returns surface normal given a point on the surface.</td>
</tr>
<tr>
<td><a href="../section-15/#depth">depth</a>(P)</td>
<td>returns the depth of the point P in camera coordinates. The depth is normalized to lie between 0 (at the near clipping plane) and 1 (at the far clipping plane).</td>
</tr>
<tr>
<td><a href="../section-15/#distance">distance</a>(p1, p2)</td>
<td>returns the distance between two points.</td>
</tr>
<tr>
<td><a href="../section-15/#faceforward">faceforward</a>(N, I)</td>
<td>flips N so that it faces in the direction opposite to I.</td>
</tr>
<tr>
<td><a href="../section-15/#fresnel">fresnel</a>(I, N, eta, Kr, Kt [, R, T])</td>
<td>returns the reflection coefficient Kr and refraction (or transmission) coefficient Kt given an incident direction I, the surface normal N, and the relative index of refraction eta. Optionally, this procedure also returns the reflected (R) and transmitted (T) vectors.</td>
</tr>
<tr>
<td><a href="../section-15/#length">length</a>(V)</td>
<td>returns the length of a vector.</td>
</tr>
<tr>
<td><a href="../section-15/#normalize">normalize</a>(V)</td>
<td>returns a unit vector in the direction of V.</td>
</tr>
<tr>
<td><a href="../section-15/#ptlined">ptlined</a>(Q, P1, P2)</td>
<td>returns the distance from Q to the line segment joining P1 and P2.</td>
</tr>
<tr>
<td><a href="../section-15/#transform">transform</a>(fromspace, tospace, P)</td>
<td>transforms the point P from the coordinate system fromspace to the coordinate system tospace. If fromspace is absent, it is assumed to be the ”current” coordinate system.</td>
</tr>
<tr>
<td><a href="../section-15/#vtransform">vtransform</a>(fromspace, tospace, V)</td>
<td>transforms the vector V from the coordinate system fromspace to the coordinate system tospace. If fromspace is absent, it is assumed to be the ”current” coordinate system.</td>
</tr>
<tr>
<td><a href="../section-15/#ntransform">ntransform</a>(fromspace, tospace, N)</td>
<td>transforms the normal N from the coordinate system fromspace to the coordinate system tospace. If fromspace is absent, it is assumed to be the ”current” coordinate system.</td>
</tr>
<tr>
<td><a href="../section-15/#reflect">reflect</a>(I, N)</td>
<td>returns the reflection vector given an incident direction I and a normal vector N.</td>
</tr>
<tr>
<td><a href="../section-15/#refract">refract</a>(I, N, eta)</td>
<td>returns the transmitted vector given an incident direction I, the normal vector N and the relative index of refraction eta.</td>
</tr>
<tr>
<td><a href="../section-15/#setxcomp">setxcomp</a>(P, x), <a href="../section-15/#setycomp">setycomp</a>(P, y), <a href="../section-15/#setzcomp">setzcomp</a>(P, z)</td>
<td>sets the <i>x</i>, <i>y</i>, or <i>z</i> component.</td>
</tr>
<tr>
<td><a href="../section-15/#xcomp">xcomp</a>(P), <a href="../section-15/#ycomp">ycomp</a>(P), <a href="../section-15/#zcomp">zcomp</a>(P)</td>
<td>gets the <i>x</i>, <i>y</i>, or <i>z</i> component.</td>
</tr>
</tbody>
</table>

**<span id="Color.functions">Color Functions</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-15/#comp">comp</a>(c, index)</td>
<td>gets individual color component.</td>
</tr>
<tr>
<td><a href="../section-15/#setcomp">setcomp</a>(c, index, value)</td>
<td>sets individual color component.</td>
</tr>
</tbody>
</table>

**<span id="String.functions">String Functions</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-15/#printf">printf</a>(format, val1, val2, ..., valn)</td>
<td>Prints the values of the specified variables on the standard output stream of the renderer. <i>format</i> uses "%f", "%p", "%c", and "%s" to indicate float, point, color and string, respectively.</td>
</tr>
<tr>
<td><a href="../section-15/#format">format</a>(pattern, val1, val2, ..., valn)</td>
<td>Returns a formatted string (using the same rules as printf).</td>
</tr>
<tr>
<td><a href="../section-15/#concat">concat</a>(str1, ..., strn)</td>
<td>Returns a concatenated string.</td>
</tr>
<tr>
<td><a href="../section-15/#match">match</a>(pattern, subject)</td>
<td>String pattern matching.</td>
</tr>
</tbody>
</table>

**<span id="Shading.functions">Shading and Lighting Functions</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-15/#ambient">ambient</a>()</td>
<td>returns the total amount of ambient light incident upon the surface.</td>
</tr>
<tr>
<td><a href="../section-15/#diffuse">diffuse</a>(N)</td>
<td>returns the diffuse component of the lighting model.</td>
</tr>
<tr>
<td><a href="../section-15/#phong">phong</a>(N, V, size)</td>
<td>implements the Phong specular lighting model.</td>
</tr>
<tr>
<td><a href="../section-15/#specular">specular</a>(N, V, roughness)</td>
<td>returns the specular component of the lighting model. <i>N</i> is the normal to the surface. <i>V</i> is a vector from a point on the surface towards the viewer.</td>
</tr>
<tr>
<td><a href="../section-15/#specularbrdf">specularbrdf</a>(L, N, V, roughness)</td>
<td>returns the specular reflection contribution of a particular light direction.</td>
</tr>
<tr>
<td><a href="../section-15/#trace">trace</a>(P, R)</td>
<td>returns the incident light falling on a point <i>P</i> in a given direction <i>R</i>.</td>
</tr>
</tbody>
</table>

**<span id="Texture.mapping.functions">Texture Mapping Functions</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-15/#environment">environment</a>(name[channel], texture coordinates [, parameterlist] )</td>
<td>accesses an environment map.</td>
</tr>
<tr>
<td><a href="../section-15/#shadow">shadow</a>(name[channel], texture coordinates [,parameterlist])</td>
<td>accesses a shadow depth map.</td>
</tr>
<tr>
<td><a href="../section-15/#texture">texture</a>(name[channel] [,texture coordinates] [, parameterlist])</td>
<td>accesses a basic texture map.</td>
</tr>
<tr>
<td><a href="../section-15/#textureinfo">textureinfo</a>(texturename, paramname, variable)</td>
<td>gets information about a texture map.</td>
</tr>
</tbody>
</table>

**<span id="Message.passing.functions">Message Passing Functions</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-15/#atmosphere">atmosphere</a>(name, variable)</td>
<td>looks up the value of a variable that is stored in the atmosphere shader attached to the geometric primitive surface.</td>
</tr>
<tr>
<td><a href="../section-15/#displacement">displacement</a>(name, variable)</td>
<td>looks up the value of a variable that is stored in the displacement shader attached to the geometric primitive surface.</td>
</tr>
<tr>
<td><a href="../section-15/#incident">incident</a>(name, variable)</td>
<td>looks up the value of a variable that is stored in the volume shaders attached to geometric primitive surface, on the same side as the incident ray.</td>
</tr>
<tr>
<td><a href="../section-15/#lightsource">lightsource</a>(name, variable)</td>
<td>looks up the value of a variable that is stored in a light shader attached to the geometric primitive surface.</td>
</tr>
<tr>
<td><a href="../section-15/#opposite">opposite</a>(name, variable)</td>
<td>looks up the value of a variable that is stored in the volume shaders attached to geometric primitive surface, on the opposite side as the incident ray.</td>
</tr>
<tr>
<td><a href="../section-15/#surface">surface</a>(name, variable)</td>
<td>looks up the value of a variable that is stored in the surface shader attached to the geometric primitive surface.</td>
</tr>
</tbody>
</table>

**<span id="Renderer.state.functions">Renderer State Functions</span>**

<table>
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-15/#attribute">attribute</a>(name, variable)</td>
<td>looks up the value of a renderer attribute.</td>
</tr>
<tr>
<td><a href="../section-15/#option">option</a>(name, variable)</td>
<td>looks up the value of a renderer option.</td>
</tr>
<tr>
<td><a href="../section-15/#rendererinfo">rendererinfo</a>(name, variable)</td>
<td>looks up information about the renderer implementation itself.</td>
</tr>
</tbody>
</table>

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

{{< pixar-permission >}}
