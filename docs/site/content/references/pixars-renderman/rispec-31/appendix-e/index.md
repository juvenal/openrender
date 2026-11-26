---
title: "Appendix E - RenderMan Interface Quick Reference"
draft: true
sidebar: references
weight: 21
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

|  |  |
|----|----|
| **InterfaceRoutines** | **Shading Language Routines** |
| [Graphics State](#Graphics.state) | [Math Functions](#Math.functions) |
| [Geometric Primitives](#Geometric.primitives) | [Geometric Functions](#Geometric.functions) |
| [Motion](#Motion) | [Color Functions](#Color.functions) |
| [Texture Map Utilities](#Texture.map.utilities) | [Shading and Lighting Functions](#Shading.functions) |
| [External Resources](#External.resources) | [Texture Mapping Functions](#Texture.mapping.functions) |
|  | [Volume Variable Access Functions](#Volume.functions) |
|  | [Print Functions](#Print.functions) |

**<span id="Graphics.state">Graphics State</span>**

<table width="468">
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-4/#RiAreaLightSource">RiAreaLightSource</a>( name, parameterlist )</td>
<td>creates an area light and makes it the current area light source. Each subsequent geometric primitive is added to the list of surfaces that define the area light.</td>
</tr>
<tr>
<td><a href="../section-4/#RiAtmosphere">RiAtmosphere</a>( name, parameterlist )</td>
<td>sets the current atmosphere shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiAttribute">RiAttribute</a>( name, parameterlist );</td>
<td>sets the parameters of the attribute name, using the values specified in the token-value list parameterlist.</td>
</tr>
<tr>
<td><a href="../section-4/#RiAttributeBegin">RiAttributeBegin</a>()<br />
<a href="../section-4/#RiAttributeEnd">RiAttributeEnd</a>()</td>
<td>pushes and pops the current set of attributes.</td>
</tr>
<tr>
<td><a href="../section-4/#RiBegin">RiBegin</a>( name )<br />
<a href="../section-4/#RiEnd">RiEnd</a>()</td>
<td>initializes and terminates a rendering session.</td>
</tr>
<tr>
<td><a href="../section-4/#RiBound">RiBound</a>( bound )</td>
<td>sets the current bound to bound.</td>
</tr>
<tr>
<td><a href="../section-4/#RiClipping">RiClipping</a>( near, far )</td>
<td>sets the position of the near and far clipping planes along the direction of view.</td>
</tr>
<tr>
<td><a href="../section-4/#RiColor">RiColor</a>( color )</td>
<td>sets the current color to color.</td>
</tr>
<tr>
<td><a href="../section-4/#RiColorSamples">RiColorSamples</a>( n, nRGB, RGBn )</td>
<td>controls the number of color components or samples to be used in specifying colors.</td>
</tr>
<tr>
<td><a href="../section-4/#RiConcatTransform">RiConcatTransform</a>( transform )</td>
<td>concatenates the transformation transform onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiCoordinateSystem">RiCoordinateSystem</a>( space )</td>
<td>marks the coordinate system defined by the current transformation with the name space and saves it.</td>
</tr>
<tr>
<td><a href="../section-4/#RiCropWindow">RiCropWindow</a>( xmin, xmax, ymin, ymax )</td>
<td>renders only a subrectangle of the image.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDeformation">RiDeformation</a>( name, parameterlist )</td>
<td>concatenates the named deformation shader onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDepthOfField">RiDepthOfField</a>( fstop,focallength,focaldistance )</td>
<td>focaldistance sets the distance along the direction of view at which objects will be in focus.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDetail">RiDetail</a>( bound )</td>
<td>sets the current detail to the area of the bounding box bound in the raster coordinate system</td>
</tr>
<tr>
<td><a href="../section-4/#RiDetailRange">RiDetailRange</a>( minvisible, lowertransition, uppertransition, maxvisible )</td>
<td>sets the current detail range.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDisplacement">RiDisplacement</a>( name, parameterlist )</td>
<td>sets the current displacement shader to the named shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiDisplay">RiDisplay</a>( name, type, mode, parameterlist)</td>
<td>chooses a display by name and sets the type of output being generated.</td>
</tr>
<tr>
<td><a href="../section-4/#RiExposure">RiExposure</a>( gain, gamma )</td>
<td>controls the sensitivity and non-linearity of the exposure process.</td>
</tr>
<tr>
<td><a href="../section-4/#RiExterior">RiExterior</a>( name, parameterlist )</td>
<td>sets the current exterior volume shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiFormat">RiFormat</a>( xresolution, yresolution, pixelaspectratio )</td>
<td>sets the horizontal (xresolution) and vertical (yresolution) resolution (in pixels) of the image to be rendered.</td>
</tr>
<tr>
<td><a href="../section-4/#RiFrameAspectRatio">RiFrameAspectRatio</a>( frameaspectratio )</td>
<td>frameaspectratio is the ratio of the width to the height of the desired image.</td>
</tr>
<tr>
<td><a href="../section-4/#RiFrameBegin">RiFrameBegin</a>( frame )<br />
<a href="../section-4/#RiFrameEnd">RiFrameEnd</a>()</td>
<td>marks the beginning and end of a single frame of an animated sequence.</td>
</tr>
<tr>
<td><a href="../section-4/#RiGeometricApproximation">RiGeometricApproximation</a>( type, value )</td>
<td>The predefined geometric approximation is "flatness".</td>
</tr>
<tr>
<td><a href="../section-4/#RiHider">RiHider</a>( type, parameterlist )</td>
<td>The standard types are "hidden", "paint", and "null".</td>
</tr>
<tr>
<td><a href="../section-4/#RiIdentity">RiIdentity</a>()</td>
<td>sets the current transformation to the identity.</td>
</tr>
<tr>
<td><a href="../section-4/#RiIlluminate">RiIlluminate</a>( light, onoff )</td>
<td>If onoff is RI_TRUE and the light source referred to by the RtLightHandle is not currently in the current light source list, add it to the list.</td>
</tr>
<tr>
<td><a href="../section-4/#RiImager">RiImager</a>( name, parameterlist )</td>
<td>selects an imager function programmed in the Shading Language.</td>
</tr>
<tr>
<td><a href="../section-4/#RiInterior">RiInterior</a>( name, parameterlist )</td>
<td>sets the current interior volume shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiLightSource">RiLightSource</a>( name, parameterlist )</td>
<td>creates a non-area light, turns it on, and adds it to the current light source list.</td>
</tr>
<tr>
<td><a href="../section-4/#RiMatte">RiMatte</a>( onoff )</td>
<td>indicates whether subsequent primitives are matte objects.</td>
</tr>
<tr>
<td><a href="../section-4/#RiOpacity">RiOpacity</a>( color )</td>
<td>sets the current opacity to color.</td>
</tr>
<tr>
<td><a href="../section-4/#RiOption">RiOption</a>( name, parameterlist )</td>
<td>sets additional implementation-specific options.</td>
</tr>
<tr>
<td><a href="../section-4/#RiOrientation">RiOrientation</a>( orientation )</td>
<td>sets the current orientation to be either left-handed or right-handed.</td>
</tr>
<tr>
<td><a href="../section-4/#RiPerspective">RiPerspective</a>( fov )</td>
<td>concatenates a perspective transformation onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiPixelFilter">RiPixelFilter</a>( filterfunc, xwidth, ywidth )</td>
<td>performs antialiasing by filtering the geometry (or supersampling) and then sampling at pixel locations.</td>
</tr>
<tr>
<td><a href="../section-4/#RiPixelSamples">RiPixelSamples</a>( xsamples, ysamples )</td>
<td>sets the effective ..sampling rate in the horizontal and vertical directions</td>
</tr>
<tr>
<td><a href="../section-4/#RiPixelVariance">RiPixelVariance</a>( variation )</td>
<td>sets the amount computed image values are allowed to deviate from the true image values.</td>
</tr>
<tr>
<td><a href="../section-4/#RiProjection">RiProjection</a>( name, parameterlist )</td>
<td>sets the type of projection and marks the current coordinate system before projection as the camera coordinate system</td>
</tr>
<tr>
<td><a href="../section-4/#RiQuantize">RiQuantize</a>( type, one, min, max, ditheramplitude )</td>
<td>sets the quantization parameters for colors or depth.</td>
</tr>
<tr>
<td><a href="../section-4/#RiRelativeDetail">RiRelativeDetail</a>( relativedetail )</td>
<td>The relative level of detail scales the results of all level of detail calculations.</td>
</tr>
<tr>
<td><a href="../section-4/#RiReverseOrientation">RiReverseOrientation</a>()</td>
<td>causes the current orientation to be toggled.</td>
</tr>
<tr>
<td><a href="../section-4/#RiRotate">RiRotate</a>( angle, dx, dy, dz</td>
<td>concatenates a rotation of angle degrees about the given axis onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiScale">RiScale</a>( sx, sy, sz )</td>
<td>concatenates a scaling onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiScreenWindow">RiScreenWindow</a>( left, right, bottom, top )</td>
<td>defines a rectangle in the image plane that gets mapped to the raster coordinate system and that corresponds to the display area selected.</td>
</tr>
<tr>
<td><a href="../section-4/#RiShadingInterpolation">RiShadingInterpolation</a>( type )</td>
<td>controls how values are interpolated between shading samples (usually across a polygon).</td>
</tr>
<tr>
<td><a href="../section-4/#RiShadingRate">RiShadingRate</a>( size )</td>
<td>sets the current shading rate to size.</td>
</tr>
<tr>
<td><a href="../section-4/#RiShutter">RiShutter</a>( min, max )</td>
<td>sets the times at which the shutter opens and closes.</td>
</tr>
<tr>
<td><a href="../section-4/#RiSides">RiSides</a>( sides )</td>
<td>If sides is 2, subsequent surfaces are considered two-sided and both the inside and the outside of the surface will be visible.</td>
</tr>
<tr>
<td><a href="../section-4/#RiSkew">RiSkew</a>( angle, dx1, dy1, dz1, dx2, dy2, dz2 )</td>
<td>oncatenates a skew onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiSurface">RiSurface</a>( name, parameterlist )</td>
<td>sets the current surface shader. name is the name of a surface shader.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTextureCoordinates">RiTextureCoordinates</a>( s1,t1,s2,t2,s3, t3,s4,t4 )</td>
<td>sets the current set of texture coordinates to the values passed as arguments.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTransform">RiTransform</a>( transform )</td>
<td>sets the current transformation to the transformation transform.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTransformBegin">RiTransformBegin</a>()<br />
<a href="../section-4/#RiTransformEnd">RiTransformEnd</a>()</td>
<td>saves and restores the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTransformPoints">RiTransformPoints</a>( fromspace, tospace, n, points )</td>
<td>transforms the array of points from the coordinate system fromspace to the coordinate system tospace.</td>
</tr>
<tr>
<td><a href="../section-4/#RiTranslate">RiTranslate</a>( dx, dy, dz )</td>
<td>concatenates a translation onto the current transformation.</td>
</tr>
<tr>
<td><a href="../section-4/#RiWorldBegin">RiWorldBegin</a>()<br />
<a href="../section-4/#RiWorldEnd">RiWorldEnd</a>()</td>
<td>Starts and ends the description of the scene geometry for a specific image.</td>
</tr>
</tbody>
</table>

**<span id="Geometric.primitives">Geometric Primitives</span>**

<table width="468">
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-5/#RiBasis">RiBasis</a>( ubasis, ustep, vbasis, vstep )</td>
<td>sets the current u-basis to ubasis and the current v-basis to vbasis.</td>
</tr>
<tr>
<td><a href="../section-5/#RiCone">RiCone</a>( height, radius, thetamax, parameterlist )</td>
<td>requests a cone.</td>
</tr>
<tr>
<td><a href="../section-5/#RiCylinder">RiCylinder</a>( radius, zmin, zmax, thetamax, parameterlist )</td>
<td>requests a cylinder.</td>
</tr>
<tr>
<td><a href="../section-5/#RiDisk">RiDisk</a>( height, radius, thetamax, parameterlist )</td>
<td>requests a disk.</td>
</tr>
<tr>
<td><a href="../section-5/#RiGeneralPolygon">RiGeneralPolygon</a>( nloops, nverts, parameterlist )</td>
<td>defines a general planar concave polygon with holes.</td>
</tr>
<tr>
<td><a href="../section-5/#RiGeometry">RiGeometry</a>( type, parameterlist )</td>
<td>provides a standard way of defining an implementation-specific geometric primitive.</td>
</tr>
<tr>
<td><a href="../section-5/#RiHyperboloid">RiHyperboloid</a>( point1, point2, thetamax, parameterlist )</td>
<td>requests a hyperboloid.</td>
</tr>
<tr>
<td><a href="../section-5/#RiNuPatch">RiNuPatch</a>(nu, uorder, uknot, umin, umax, nv, vorder, vknot, vmin, vmax, parameterlist)</td>
<td>creates a single tensor product rational or polynomial non-uniform B-spline surface patch.</td>
</tr>
<tr>
<td><a href="../section-5/#RiObjectBegin">RiObjectBegin</a>()<br />
<a href="../section-5/#RiObjectEnd">RiObjectEnd</a>()</td>
<td>begins and ends the definition of an object.</td>
</tr>
<tr>
<td><a href="../section-5/#RiObjectInstance">RiObjectInstance</a>( handle );</td>
<td>creates an instance of a previously defined object.</td>
</tr>
<tr>
<td><a href="../section-5/#RiParaboloid">RiParaboloid</a>( rmax, zmin, zmax, thetamax, parameterlist )</td>
<td>requests a paraboloid.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPatch">RiPatch</a>( type, parameterlist )</td>
<td>define a single patch.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPatchMesh">RiPatchMesh</a>( type, nu, uwrap, nv, vwrap, parameterlist )</td>
<td>specifies in a compact way a quadrilateral mesh of patches.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPointsPolygons">RiPointsPolygons</a>( npolys, nverts, parameterlist )</td>
<td>defines npolys planar convex polygons that share vertices.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPointsGeneralPolygons">RiPointsGeneralPolygons</a>( npolys, nloops, nverts, verts, parameterlist )</td>
<td>defines npolys planar concave polygons, with holes, that share vertices.</td>
</tr>
<tr>
<td><a href="../section-5/#RiPolygon">RiPolygon</a>( nverts, parameterlist )</td>
<td>nverts is the number of vertices in a single closed planar convex polygon. parameterlist is a list of token-array pairs where each token is one of the standard geometric primitive variables or a variable which has been defined with RiDeclare.</td>
</tr>
<tr>
<td><a href="../section-5/#RiProcedural">RiProcedural</a>( data, bound, subdividefunc, freefunc )</td>
<td>defines a procedural primitive.</td>
</tr>
<tr>
<td><a href="../section-5/#RiSolidBegin">RiSolidBegin</a>( operation )<br />
<a href="../section-5/#RiSolidEnd">RiSolidEnd</a>()</td>
<td>starts and ends the definition of a CSG solid primitive.</td>
</tr>
<tr>
<td><a href="../section-5/#RiSphere">RiSphere</a>( radius, zmin, zmax, thetamax, parameterlist )</td>
<td>requests a sphere.</td>
</tr>
<tr>
<td><a href="../section-5/#RiTorus">RiTorus</a>( majorradius, minorradius, phimin, phimax, thetamax, parameterlist )</td>
<td>requests a torus.</td>
</tr>
<tr>
<td><a href="../section-5/#RiTrimCurve">RiTrimCurve</a>( order, knot, min, max, n, u, v, w )</td>
<td>sets the current trim curve.</td>
</tr>
</tbody>
</table>

**<span id="Motion">Motion</span>**

<table width="468">
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-6/#RiMotionBegin">RiMotionBegin</a>( n, t0, t1, ..., tnminus1 )<br />
<a href="../section-6/#RiMotionEnd">RiMotionEnd</a>()</td>
<td>starts and ends the definition of a moving primitive.</td>
</tr>
</tbody>
</table>

**<span id="Texture.map.utilities">Texture Map Utilities</span>**

| Function | Description |
|----|----|
| [RiMakeBump](../section-7/#RiMakeBump)( picturename, texturename, swrap, twrap, filterfunc, swidth, twidth, parameterlist ) | converts a height field image in a standard picture file whose name is picturename into a bump map file whose name is texturename. |
| [RiMakeCubeFaceEnvironment](../section-7/#RiMakeCubeFaceEnvironment)( px, nx, py, ny, pz, nz, texturename, fov, filterfunc, swidth, twidth, parameterlist ) | converts six images in a standard picture file representing six viewing directions into an environment map whose name is texturename. |
| [RiMakeLatLongEnvironment](../section-7/#RiMakeLatLongEnvironment)( picturename, texturename, filterfunc, swidth, twidth, parameterlist ) | converts an image in a standard picture file representing a latitude-longitude map whose name is picturename into an environment map whose name is texturename. |
| [RiMakeShadow](../section-7/#RiMakeShadow)( picturename, texturename, parameterlist ) | creates a depth image file named picturename into a shadow map whose name is texturename. |
| [RiMakeTexture](../section-7/#RiMakeTexture)( picturename, texturename, swrap, twrap ) | converts an image in a standard picture file whose name is picturename into a texture file whose name is texturefile |

**<span id="External.resources">External Resources</span>**

|  |  |
|----|----|
| Function | Description |
| [RiErrorHandler](../section-7/#RiErrorHandler)( handler ) | sets the user error handling procedure. |
| [RiArchiveRecord](../section-7/#RiArchiveRecord)( type, format, ... ) | writes a user data record into a RIB archive file. |

**<span id="Math.functions">Math Functions</span>**

| Function | Description |
|----|----|
| [abs](../section-15/#abs)(x) | returns the absolute value of its argument. |
| [acos](../section-15/#acos)(a) | returns the arc cosine in the range 0 to PI. |
| [asin](../section-15/#asin)(a) | returns the arc sine in the range ­PI/2 to PI/2. |
| [atan](../section-15/#asin)(yoverx), atan(y,x) | with one argument returns the arc tangent in the range ­PI/2 to PI/2 (1 argument) or ­PI to PI (2 arguments). |
| [ceil](../section-15/#ceil)(x) | returns the largest integer (expressed as a float) not greater than x. |
| [clamp](../section-15/#clamp)(a,min,max) | returns min if a \< min, max if a \> max; otherwise a. |
| [cos](../section-15/#cos)(a) | standard trigonometric function of radian arguments. |
| [degrees](../section-15/#degrees)(radians) | converts from radians to degrees. |
| [Du](../section-15/#Du)(p), [Dv](../section-15/#Dv)(p), [Deriv](../section-15/#Deriv)(num, den) | computes the derivatives of the arguments. The type returned depends on the type of the first argument. Du and Dv compute the derivatives in the u and v directions, respectively. Deriv computes the derivative of the first argument with respect to the second argument. |
| [exp](../section-15/#exp)(x) | returns pow(e,x). |
| [floor](../section-15/#floor)(x) | returns the smallest integer (expressed as a float) not smaller than x. |
| [log](../section-15/#log)(x), log(x,base) | returns the natural logarithm of x (x=log(exp(x))) (1 arg.) or the logarithm in the specified base (x=log(pow(base,x),base)) (2 args). |
| [max](../section-15/#max)(a,b) | returns the argument with maximum value. |
| [min](../section-15/#min)(a,b) | returns the argument with minumum value. |
| [mod](../section-15/#mod)(a,b) | returns 0 \<= mod \< b such that mod(a, b) = a - nb for an integer n. |
| [noise](../section-15/#noise)( v ), noise( u,v ), noise( pt) | returns a value which is a random function of its arguments.Its value is always between 0 and 1. The domain of this noise function can be 1-D (one float), 2-D (two floats), or 3-D (one point). |
| [pow](../section-15/#pow)(x, y) | returns xy. |
| [radians](../section-15/#radians)(degrees) | converts from degrees to radians. |
| [random](../section-15/#random)() | returns a float, color, or point whose components are a random number between 0 and 1. |
| [round](../section-15/#round)(x) | returns the integer closest to x. |
| [sign](../section-15/#sign)(x) | returns ­1 with a negative argument, 1 with a positive argument, and 0 if its argument is zero. |
| [sin](../section-15/#sin)(a) | standard trigonometric function of radian arguments. |
| [smoothstep](../section-15/#smoothstep)(min,max,value) | returns 0 if value \< min, 1 if value \> max, and performs a smooth Hermite interpolation between 0 and 1 in the interval min to max. |
| [spline](../section-15/#spline)( value, f1, f2, ..., fn, fn1 ) | fits a Catmull-Rom interpolatory spline to the control points given. At least four control points must always be given. |
| [sqrt](../section-15/#sqrt)(x) | returns pow(x,.5). |
| [step](../section-15/#step)(min,value) | returns 0 if value \< min; otherwise 1. |
| [tan](../section-15/#tan)(a) | standard trigonometric function of radian arguments. |

**<span id="Geometric.functions">Geometric Functions</span>**

| Function | Description |
|----|----|
| [area](../section-15/#area)( P ) | returns the differential surface area. |
| [calculatenormal](../section-15/#calculatenormal)( P ) | returns surface normal given a point on the surface. |
| [depth](../section-15/#depth)( P ) | returns the depth of the point P in camera coordinates. The depth is normalized to lie between 0 (at the near clipping plane) and 1 (at the far clipping plane). |
| [distance](../section-15/#distance)( P1,P2 ) | returns the distance between two points. |
| [faceforward](../section-15/#faceforward)( N, I ) | flips N so that it faces in the direction opposite to I. |
| [fresnel](../section-15/#fresnel)( I, N, eta, Kr, Kt, \[R, T\] ) | returns the reflection coefficient Kr and refraction (or transmission) coefficient Kt given an incident direction I, the surface normal N, and the relative index of refraction eta. Optionally, this procedure also returns the reflected (R) and transmitted (T) vectors. |
| [length](../section-15/#length)(V) | returns the length of a vector. |
| [normalize](../section-15/#normalize)( V ) | returns a unit vector in the direction of V. |
| [transform](../section-15/#transform)( fromspace, tospace, P ) | transforms the point P from the coordinate system fromspace to the coordinate system tospace. If fromspace is absent, it is assumed to be the "current" coordinate system. |
| [reflect](../section-15/#reflect)( I, N ) | returns the reflection vector given an incident direction I and a normal vector N. |
| [refract](../section-15/#refract)( I, N, eta ) | returns the transmitted vector given an incident direction I, the normal vector N and the relative index of refraction eta. |
| [setxcomp](../section-15/#setxcomp)(P, x) | sets x component. |
| [setycomp](../section-15/#setycomp)(P, y) | sets y component. |
| [setzcomp](../section-15/#setzcomp)(P, z) | sets z component. |
| [xcomp](../section-15/#xcomp)(P) | gets x component. |
| [ycomp](../section-15/#ycomp)(P) | gets y component. |
| [zcomp](../section-15/#zcomp)(P) | gets z component. |

**<span id="Color.functions">Color Functions</span>**

| Function | Description |
|----|----|
| [comp](../section-15/#comp)(c, index) | gets individual color component. |
| [mix](../section-15/#mix)( color0, color1, value ) | returns an interpolated color value. |
| [setcomp](../section-15/#setcomp)(c, index,value) | sets individual color component. |

**<span id="Shading.functions">Shading and Lighting Functions</span>**

| Function | Description |
|----|----|
| [ambient](../section-15/#ambient)() | returns the total amount of ambient light incident upon the surface. |
| [diffuse](../section-15/#diffuse)( N ) | returns the diffuse component of the lighting model. |
| [phong](../section-15/#phong)( N, V, size ) | implements the Phong specular lighting model. |
| [specular](../section-15/#specular)( N, V, roughness ) | returns the specular component of the lighting model. N is the normal to the surface. V is a vector from a point on the surface towards the viewer. |
| [trace](../section-15/#trace)( P, R ) | returns the incident light falling on a point P in a given direction R. |

**<span id="Texture.mapping.functions">Texture Mapping Functions</span>**

| Function | Description |
|----|----|
| [bump](../section-15/#bump)( name\[channel\], N, dPds, dPdt \[, texture coordinates\]\[, parameterlist\]) | accesses a bump map. |
| [environment](../section-15/#environment)( name\[channel\], texture coordinates \[, parameterlist\] ) | accesses an environment map. |
| [shadow](../section-15/#shadow)( name\[channel\], texture coordinates \[, parameterlist\] ) | accesses a shadow depth map. |
| [texture](../section-15/#texture)( name\[channel\] \[ ,texture coordinates\] \[, parameterlist\] ) | accesses a basic texture map. |

**<span id="Volume.functions">Volume Variable Access Functions</span>**

<table width="468">
<thead>
<tr>
<th>Function</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td><a href="../section-15/#incident">incident</a>( name,value )<br />
<a href="../section-15/#opposite">opposite</a>( name, value )</td>
<td>returns the value of the volume variable name that is stored in the volume shaders attached to geometric primitive surface.</td>
</tr>
</tbody>
</table>

**<span id="Print.functions">Print Functions</span>**

| Function | Description |
|----|----|
| [printf](../section-15/#printf)( format, val1, val2, ..., valn ) | Prints the values of the specified variables on the standard output stream of the renderer. format uses "%f", "%p", "%c", and "%s" to indicate float, point, color and string, respectively. |

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 1998 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.\
Pixar Animation Studios, 1001 West Cutting Blvd., Richmond, CA 94804\
\(510\) 236-4000 (voice) (510) 236-0388 (fax)

{{< pixar-permission >}}
