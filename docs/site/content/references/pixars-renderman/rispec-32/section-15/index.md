---
title: "Section 15 - Built-In Functions"
draft: true
sidebar: references
weight: 15
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

The following built-in functions are provided in the Shading Language.

### <span id="Mathematical.functions">15.1 Mathematical Functions</span>

The following library of math functions is provided. This library includes most of the routines normally found in the standard C math library as well as functions for interpolation and computing derivatives.

The following mathematical functions are provided:

float **PI** = 3.14159... ;\
float **<span id="radians">radians</span>** ( float degrees )\
float **<span id="degrees">degrees</span>** ( float radians )\
float **<span id="sin">sin</span>** ( float a )\
float **<span id="asin">asin</span>** ( float a )\
float **<span id="cos">cos</span>** ( float a )\
float **<span id="acos">acos</span>** ( float a )\
float **<span id="tan">tan</span>** ( float a )\
float **<span id="atan">atan</span>** ( float yoverx ), **atan**( float y, x )

The predefined float constant PI is the value of π. The function **radians** converts from degrees to radians; and conversely, the function **degrees** converts from radians to degrees. **sin**, **cos**, and **tan** are the standard trigonometric functions of radian arguments. **asin** returns the arc sine in the range −π/2 to π/2. **acos** returns the arc cosine in the range 0 to π. **atan** with one argument returns the arc tangent in the range −π/2 to π/2. **atan** with two arguments returns the arc tangent of y/x in the range −π to π.

float **<span id="pow">pow</span>**( float x, y )\
float **<span id="exp">exp</span>**( float x )\
float **<span id="sqrt">sqrt</span>**( float x )\
float **<span id="inversesqrt">inversesqrt</span>**( float x )\
float **<span id="log">log</span>**( float x ), **log**( float x, base )

These functions compute power and inverse power functions. **pow** returns *x<sup>y</sup>*, **exp** returns *e<sup>x</sup>*. **sqrt** returns the positive square root of *x*, and **inversesqrt**(x) returns 1/**sqrt**(x). **log** with one argument returns the natural logarithm of *x* (x = **log**(**exp**(x))). **log** with two arguments returns the logarithm in the specified base (x = **log**(**pow**(*base*, x), *base*)).

float **<span id="mod">mod</span>** ( float a, b )\
float **<span id="abs">abs</span>** ( float x )\
float **<span id="sign">sign</span>** ( float x )

**mod** returns a value greater than 0 and less than or equal to *b* such that **mod**(a,b) = *a - n\*b* for some integer n. **abs** returns the absolute value of its argument and **sign** returns -1 if its argument is negative, 1 if its argument is positive, and 0 if its argument is zero.

*type* **<span id="min">min</span>** (*type* a, b, ... )\
*type* **<span id="max">max</span>** ( *type* a, b, ... )\
*type* **<span id="clamp">clamp</span>** ( *type* a, min, max )

**min** takes a list of two or more arguments of identical type and returns the argument with minimum value; **max** returns the argument with maximum value. **clamp**(*a,min,max*) returns *min* if *a* is less than *min*, *max* if *a* is greater than *max*; otherwise it returns *a*. The *type* may be any of float, point, vector, normal, or color. The variants that operate on colors or point-like objects operate on a component-by-component basis (e.g., separately for *x*, *y*, and *z*).

float **<span id="mix">mix</span>** (float x, y; float alpha )\
point **mix** (point x, y; float alpha )\
vector **mix** (vector x, y; float alpha )\
normal **mix** (normal x, y; float alpha )\
color **mix** (color x, y; float alpha )

**mix** returns *x* · (1 − *α*) + *y* · *α*, that is, it performs a linear blend between values *x* and *y*. The types of *x* and *y* must be identical, but may be any of float, point, vector, normal, or color. The variants that operate on colors or point-like objects operate on a component-by-component basis (e.g., separately for *x*, *y*, and *z*).

float **<span id="floor">floor</span>** ( float x )\
float **<span id="ceil">ceil</span>** ( float x )\
float **<span id="round">round</span>** ( float x )

**floor** returns the largest integer (expressed as a float) not greater than *x*. **ceil** returns the smallest integer (expressed as a float) not smaller than *x*. **round** returns the integer closest to *x*.

float **<span id="step">step</span>** ( float min, value )\
float **<span id="smoothstep">smoothstep</span>** ( float min, max, value )

**step** returns 0 if *value* is less than *min*; otherwise it returns 1. **smoothstep** returns 0 if *value* is less than *min*, 1 if *value* is greater than or equal to *max*, and performs a smooth Hermite interpolation between 0 and 1 in the interval *min* to *max*.

float **<span id="filterstep">filterstep</span>** ( float edge, s1; ...parameterlist...)\
float **filterstep** ( float edge, s1, s2; ...parameterlist...)

This function provides an analytically antialiased step function. In its two argument form, it takes parameters identical to **step**, but returns a result which is filtered over the area of the surface element being shaded. If the optional *s2* parameter is provided, the step function is filtered in the range between the two values. This low-pass filtering is similar to that done for texture maps (for reference, see [Section 15.7, Texture Mapping Functions](#Texture.functions)). The *parameterlist* provides control over the filter function, and may include the following parameters: "width" (aka "swidth"), the amount to "overfilter" is s; "filter", the name of the filter kernel to apply. The filter may be any of the following: "box", "triangle", "catmull-rom", or "gaussian". The default filter is "catmull-rom".

float **<span id="spline">spline</span>** ( \[string basis;\] float value; float f1, f2, ..., fn, fn1 )\
float **spline** ( \[string basis;\] float value; float fvals\[\] )\
color **spline** ( \[string basis;\] float value; color c1, c2, ..., cn, cn1 )\
color **spline** ( \[string basis;\] float value; color cvals\[\] )\
point **spline** ( \[string basis;\] float value; point p1, p2, ..., pn, pn1 )\
point **spline** ( \[string basis;\] float value; point pvals\[\] )\
vector **spline** ( \[string basis;\] float value; vector v1, v2, ..., vn, vn1 )\
vector **spline** ( \[string basis;\] float value; vector vvals\[\] )

**spline** fits a spline to the control points given. At least four control points must always be given. If *value* equals 0, *f2* (or *c2*, *p2*, *v2*) is returned; if *value* equals 1, *fn* (or *cn*, *pn*, *vn*) is returned. The type of the result depends on the type of the arguments.

If the first argument to **spline** is a string, it is interpreted as the name of a cubic spline basis function. The basis may be any one of "catmull-rom", "bezier", "bspline", "hermite", or "linear". If the optional basis name is not supplied, "catmull-rom" is assumed, resulting in the control points being interpolated by a Catmull-Rom spline. In the case of Bezier and Hermite spline bases, the number of spline knots must be 4n+3 and 4n+2, respectively. In the case of linear spline basis, the first and last knot are unused, but are nonetheless required to maintain consistency with the cubic bases. For all spline types, an array of values may be used instead of a list of values to specify the control points of a spline.

float **<span id="Du">Du</span>** ( float p ), **<span id="Dv">Dv</span>** ( float p ), **<span id="Deriv">Deriv</span>** ( float num; float den )\
color **Du** ( color p ), **Dv** ( color p ), **Deriv** ( color num; float den )\
vector **Du** ( point p ), **Dv** ( point p ), **Deriv** ( point num; float den )\
vector **Du** ( vector p ), **Dv** ( vector p ), **Deriv** ( vector num; float den )

These functions compute the derivatives of their arguments. The type returned depends on the type of the first argument. **Du** and **Dv** compute the derivatives in the *u* and *v* directions, respectively. **Deriv** computes the derivative of the first argument with respect to the second argument.

The actual change in a variable is equal to its derivative with respect to a surface parameter times the change in the surface parameter. Thus, assuming forward differencing,

```
function(u+du)-function(u) = Du( function(u) ) * du;
function(v+dv)-function(v) = Dv( function(v) ) * dv;
```

float **<span id="random">random</span>**()\
color **random** ()\
point **random** ()

**random** returns a float, color, or point whose components are a random number between 0 and 1.

float **<span id="noise">noise</span>** ( float v ), **noise** ( float u, v ), **noise** ( point pt ) **noise** ( point pt, float t )\
color **noise** ( float v ), **noise** ( float u, v ), **noise** ( point pt ), **noise** ( point pt, float t )\
point **noise** ( float v ), **noise** ( float u, v ), **noise** ( point pt ), **noise** ( point pt, float t )\
vector **noise** ( float v ), **noise** ( float u, v ), **noise** ( point pt ), **noise** ( point pt, float t )

**noise** returns a value which is a pseuodrandom function of its arguments; its value is always between 0 and 1. The domain of this noise function can be 1-D (one float), 2-D (two floats), 3-D (one point), or 4-D (one point and one float). These functions can return any type. The type desired is indicated by *casting* the function to the type desired. The following statement causes **noise** to return a color.

```
c = 2 * color noise(P);
```

float **<span id="pnoise">pnoise</span>** ( float v, uniform float period ),\
      **pnoise** ( float u, v, uniform float uperiod, uniform float vperiod ),\
      **pnoise** ( point pt, uniform point pperiod ),\
      **pnoise** ( point pt, float t, uniform point pperiod, uniform float tperiod )\
color **pnoise** ( float v, uniform float period ),\
      **pnoise** ( float u, v, uniform float uperiod, uniform float vperiod ),\
      **pnoise** ( point pt, uniform point pperiod ),\
      **pnoise** ( point pt, float t, uniform point pperiod, uniform float tperiod )\
point **pnoise** ( float v, uniform float period ),\
      **pnoise** ( float u, v, uniform float uperiod, uniform float vperiod ),\
      **pnoise** ( point pt, uniform point pperiod ),\
      **pnoise** ( point pt, float t, uniform point pperiod, uniform float tperiod )\
vector **pnoise** ( float v, uniform float period ),\
      **pnoise** ( float u, v, uniform float uperiod, uniform float vperiod ),\
      **pnoise** ( point pt, uniform point pperiod ),\
      **pnoise** ( point pt, float t, uniform point pperiod, uniform float tperiod )

**pnoise** returns a value similar to **noise** with the same arguments, however, the value returned by **pnoise** is periodic with period *period* (or *pperiod*, *tperiod*, etc.). That is, **pnoise**(v, p) == **pnoise**(v+p, p). The period parameters must be uniform and have an integer value (if it is a float expression), or lie on the integer lattice (if it is a point expression).

float **<span id="cellnoise">cellnoise</span>** ( float v ), **cellnoise** ( float u, v ),\
      **cellnoise** ( point pt ) **cellnoise** ( point pt, float t )\
color **cellnoise** ( float v ), **cellnoise** ( float u, v ),\
      **cellnoise** ( point pt ), **cellnoise** ( point pt, float t )\
point **cellnoise** ( float v ), **cellnoise** ( float u, v ),\
      **cellnoise** ( point pt ), **cellnoise** ( point pt, float t )\
vector **cellnoise** ( float v ), **cellnoise** ( float u, v ),\
      **cellnoise** ( point pt ), **cellnoise** ( point pt, float t )

**cellnoise** returns a value which is a pseuodrandom function of its arguments. Its domain can be 1-D (one float), 2-D (two floats), 3-D (one point), or 4-D (one point and one float). Its return value is uniformly distributed between 0 and 1, has constant value between integer lattice points, and is discontinuous at integer locations. This is useful if you are dividing space into regions ("cells") and want a different (repeatable) random number for each region. It is considerably cheaper than calling **noise**, and thus is preferable if you have been using **noise** simply to generate repeatable random sequences. The type desired is indicated by casting the function to the type desired.

### <span id="Geometric.functions">15.2 Geometric Functions</span>

Geometric functions provide a kernel of useful geometric operations. Most of these functions are most easily described by just giving their implementation.

float **<span id="xcomp">xcomp</span>**( *ptype* P )\
float **<span id="ycomp">ycomp</span>**( *ptype* P )\
float **<span id="zcomp">zcomp</span>**( *ptype* P )\
void **<span id="setxcomp">setxcomp</span>**( output *ptype* P; float x )\
void **<span id="setycomp">setycomp</span>**( output *ptype* P; float y )\
void **<span id="setzcomp">setzcomp</span>**( output *ptype* P; float z )

These functions get and set individual components of points, vectors, or normals.

float\
**<span id="length">length</span>**( vector V )\
{\
    return **sqrt**(V.V);\
}

Return the length of a vector.

vector\
**<span id="normalize">normalize</span>**( vector V )\
{\
    return V/**length**(V);\
}

Return a unit vector in the direction of `V`.

float\
**<span id="distance">distance</span>**( point P1, P2 )\
{\
    return **length**(P1-P2);\
}

Return the distance between two points.

float **<span id="ptlined">ptlined</span>** ( point Q, P1, P2 )

Returns the minimum perpendicular distance between the point *Q* and the line segment that passes from the point *P0* to the point *P1* (not the infinite line which passes through *P0* and *P1*).

float **<span id="rotate">rotate</span>** ( point Q; float angle; point P1, P2 )

Rotate a point *Q* by *angle* radians about the axis which passes through the points *P0* and *P1*.

float\
**<span id="area">area</span>**( point P )\
{\
    return **length**( **Du**(P)\*du ^ **Dv**(P)\*dv);\
}

Return the differential surface area.

vector\
**<span id="faceforward">faceforward</span>**( vector N, I \[, Nref\])\
{\
    return **sign**(-I.Ng) \* N;\
}

Flip `N` so that it faces in the direction opposite to `I`, from the point of view of the current surface element. The surface element's point of view is the geometric normal `Ng`, unless `Nref` is supplied, in which case it is used instead.

vector\
**<span id="reflect">reflect</span>**( vector I, N )\
{\
    return I - 2\*(I.N)\*N;\
}

Return the reflection vector given an incident direction `I` and a normal vector `N`.

vector\
**<span id="refract">refract</span>**( vector I, N; float eta )\
{\
    float IdotN = I.N;\
    float k = 1 - eta\*eta\*(1 - IdotN\*IdotN);\
    return k \< 0 ? (0,0,0) : eta\*I - (eta\*IdotN + **sqrt**(k))\*N;\
}

Return the transmitted vector given an incident direction `I`, the normal vector `N` and the relative index of refraction *eta*. *eta* is the ratio of the index of refraction in the volume containing the incident vector to that of the volume being entered. This vector is computed using Snell's law. If the returned vector has zero length, then there is no transmitted light because of total internal reflection.

**<span id="fresnel">fresnel</span>**( vector I, N; float eta; output float Kr, Kt; \[output vector R, T\] )

Return the reflection coefficient `Kr` and refraction (or transmission) coefficient `Kt` given an incident direction `I`, the surface normal `N`, and the relative index of refraction *eta*. *eta* is the ratio of the index of refraction in the volume containing the incident vector to that of the volume being entered. These coefficients are computed using the Fresnel formula. Optionally, this procedure also returns the reflected (`R`) and transmitted (`T`) vectors. The transmitted vector is computed using Snell's law.

point **<span id="transform">transform</span>**( string tospace; point p )\
point **transform**( string fromspace, tospace; point p )\
point **transform**( matrix m; point p )\
point **transform**( string fromspace; matrix m; point p )\
vector **<span id="vtransform">vtransform</span>**( string tospace; vector v )\
vector **vtransform**( string fromspace, tospace; vector v )\
vector **vtransform**( matrix m; vector v )\
vector **vtransform**( string fromspace; matrix m; vector v )\
normal **<span id="ntransform">ntransform</span>**( string tospace; normal n )\
normal **ntransform**( string fromspace, tospace; normal n )\
normal **ntransform**( matrix m; normal n )\
normal **ntransform**( string fromspace; matrix m; normal n )

The **transform** function transforms the point *p* from the coordinate system *fromspace* to the coordinate system *tospace*. If *fromspace* is absent, it is assumed to be the "current" coordinate system. A transformation matrix may be given instead of a *tospace* name. The **vtransform** and **ntransform** functions perform the equivalent coordinate system transformations on vectors and normals, respectively.

float **<span id="depth">depth</span>**( point P )

Return the depth of the point `P` in camera coordinates. The depth is normalized to lie between 0 (at the near clipping plane) and 1 (at the far clipping plane).

point\
**<span id="calculatenormal">calculatenormal</span>**( point P )\
{\
    return **Du**(P) ^ **Dv**(P);\
}

Return surface normal given a point on the surface. This function is normally called after a displacement. For example:

```
P += displacement * N;
N = calculatenormal( P );
```

### <span id="Color.functions">15.3 Color Functions</span>

Several functions exist which operate on colors.

float **<span id="comp">comp</span>** ( color c; float index )\
void **<span id="setcomp">setcomp</span>** ( output color c; float index, value )

These functions get and set individual color components. The index values are 0-based (e.g., the green channel of an RGB triple is component 1).

color **mix**( color color0, color1; float value )\
{\
    return (1-value)\*color0 + value\*color1;\
}

Return an interpolated color value.

color **<span id="ctransform">ctransform</span>** ( string tospace; color C )\
color **ctransform** ( string fromspace, tospace; color C )

Transform the color *C* from the color representation *fromspace* to the color representation *tospace*. If *fromspace* is absent, it is assumed to be "rgb".

### <span id="Matrix.functions">15.4 Matrix Functions</span>

float **comp** ( matrix m; float row, column )\
void **setcomp** ( output matrix m; float row, column, value )

These functions get and set individual components of a matrix. Strict runtime bounds checking will be performed on *row* and *column* to ensure that they fall into the range 0...3.

float **<span id="determinant">determinant</span>** ( matrix m )

Returns the determinant of matrix *m*.

matrix **<span id="translate">translate</span>** ( matrix m; vector t )\
matrix **rotate** ( matrix m; float angle; vector axis )\
matrix **<span id="scale">scale</span>** ( matrix m; point s )

Postconcatenates simple transformations onto the matrix *m*. These functions are similar to the RI functions [**RiTranslate**](../section-4/#RiTranslate), [**RiRotate**](../section-4/#RiRotate) and [**RiScale**](../section-4/#RiScale), except that the rotation angle in **rotate**() is in radians, not in degrees as with **RiRotate**.

### <span id="String.functions">15.5 String Functions</span>

string **<span id="concat">concat</span>** ( string a, b, ... )

Concatenates two or more strings into a single string.

void **<span id="printf">printf</span>** ( string pattern, val1, val2,..., valn )

Print the values of the specified variables on the standard output stream of the renderer (much like the printf function in C. *pattern* uses "%f", "%p", "%c", "%m", and "%s" to indicate float, point, color, matrix, and string, respectively. A vector or normal may also be printed using "%p".

string **<span id="format">format</span>** ( string pattern, val1, val2,..., valn )

Does a formatted string creation under the control of *pattern*. This function is similar to the C function sprintf(). As with the Shading Language **printf** function, "%f", "%p", "%c", "%m", and "%s" to indicate float, point, color, matrix, and string, respectively.

float **<span id="match">match</span>** ( string pattern, subject )

Does a string pattern match on *subject*. Returns 1.0 if the pattern exists anywhere within *subject*, and 0.0 if the pattern does not exist within *subject*. *pattern* can be any regular expression, as described in the POSIX manual page on regex()(3X), with the following exception: the $n notation does not work, as there are no return values from this function. Note that the *pattern* does not need to start in the first character of the *subject* string, unless the pattern begins with the ^ (beginning of string) character.

### <span id="Shading.functions">15.6 Shading and Lighting Functions</span>

In this section, built-in shading and lighting functions are defined.

color\
**<span id="ambient">ambient</span>**()

**ambient** returns the total amount of ambient light incident upon the surface. An ambient light source is one in which there is no directional component, that is, a light which does not have an **illuminate** or a **solar** statement.

color\
**<span id="diffuse">diffuse</span>**( normal N )\
{\
    color C = 0;\
    illuminance( P, N, PI/2 )\
        C += Cl \* **normalize**(L).N;\
    return C;\
}

**diffuse** returns the diffuse component of the lighting model. `N` is a unit-length surface normal.

color\
**<span id="specular">specular</span>**( normal N; vector V; float roughness )\
{\
    color C = 0;\
    illuminance( P, N, PI/2 )\
        C += Cl \* **specularbrdf** (**normalize**(L), N, V, roughness);\
    return C;\
}

**specular** returns the specular component of the lighting model, using an implementation-dependent **specularbrdf**. `N` is the unit-length normal to the surface. `V` is a unit-length vector from a point on the surface towards the viewer.

color **<span id="specularbrdf">specularbrdf</span>** ( vector L; normal N; vector V; float roughness )

Returns the specular attenuation of light coming from the direction `L`, reflecting toward direction `V`, with surface normal `N` and roughness *rough*. All of `L`, `V`, and `N` are assumed to be of unit length. This is the same reflection model calculation found inside the **illuminance** loop of the **specular** function. This allows users to write an **illuminance** loop that reproduces the functionality of the **specular**() function, even if the renderer has an implementation-specific formula for built-in specular reflection. Here is an example implementation of **specularbrdf**:

```
color specularbrdf( vector L, N, V; float roughness )
{
    vector H = normalize(L+V);
    return pow (max (0, N.H), 1/roughness);
}
```

color\
**<span id="phong">phong</span>**( normal N; vector V; float size )\
{\
    color C = 0;\
    vector R = **reflect**( -**normalize**(V), **normalize**(N) );\
    illuminance( P, N, PI/2 ) {\
        vector Ln = **normalize**(L);\
        C += Cl \* **pow**(**max**(0.0,R.Ln), size);\
    }\
    return C;\
}

**phong** implements the Phong specular lighting model.

color **<span id="trace">trace</span>**( point P, point R )

**trace** returns the incident light reaching a point `P` from a given direction `R`. If a particular implementation does not support the *Ray Tracing* capability, and cannot compute the incident light arriving from an arbitrary direction, **trace** will return 0 (black).

### <span id="Texture.functions">15.7 Texture Mapping Functions</span>

Texture maps are images that are mapped onto the surface of a geometric primitive. The RenderMan Interface supports three primitive types of texture access: basic texture maps (via **texture**), environment maps (via **environment**), and shadow or z-buffer maps (via **shadow**). Texture maps are accessed using two-dimensional coordinates and return floats or colors. Environment maps are accessed using a direction and return floats or colors. Shadow maps are accessed using points and return floats.

For two-dimensional access (**texture**), the texture coordinates default to the texture coordinates attached to the surface, *(s,t)*. These default texture coordinates are equal to the surface parameters, the *current texture coordinates*, or the texture coordinates passed with the geometric primitive. Texture coordinates can also be computed in the Shading Language. This generality allows for many different types of coordinate mappings. Images stored in various map projections can be accessed by computing the map projection given a point on a sphere. This allows basic texture maps to be used as environment maps. Images can also be mapped onto surfaces using a two step process. First the surface of the geometric primitive is mapped to the surface of a parametric primitive, such as a plane or cylinder, and then the parameters of this primitive are used as the texture coordinates. This is sometimes called a *decal* projection.

For three-dimensional access (**environment** and **shadow**), the texture coordinates must always be explicitly specified.

There is no restriction on how texture map values are used in the Shading Language. For example, displacement mapping can be performed by moving a point on the surface in the direction of the normal by the amount returned by a basic texture map. Transparency mapping differs from color mapping only in which variable, either `Os` or `Cs`, the texture is assigned to. There is also, in principle, no limit on the number of texture accesses per shader or the number of texture maps per shader or per frame.

Texture maps are created in advance from image data via three types of **MakeTexture** procedures that are defined as part of the RenderMan Interface. These are described in Part I in the section on [Texture Map Utilities](../section-7/). **RiMakeTexture** creates a texture map for access via **texture**. **RiMakeCubeFaceEnvironment** and **RiMakeLatLongEnvironment** create an environment map for access via **environment**. **RiMakeShadow** creates a shadow map for access via **shadow**. A texture file may contain several *channels* of information and have any horizontal or vertical resolution. This information is normally inherited from the image from which the texture is made. The s coordinate is assigned to the horizontal direction with increasing values moving right. The t coordinate is assigned to the vertical direction with increasing values moving down. These coordinates are normalized to lie in the range 0 to 1 so that changing the resolution of the texture map has no effect on the shaders that access the texture map. When a texture map is created, the wrap mode is also specified. The wrap mode controls what values are returned if the texture coordinates fall outside the unit square. Allowed wrap modes are: *`periodic`*, *`black`* and *`clamp`*. *`periodic`* causes the texture data to tile the plane, *`black`* causes accesses outside the unit square to return the value 0, and *`clamp`* causes the texture coordinates to be clamped to the closest point on the unit square and the texture value associated with that point to be returned.

The texture access functions normally pass the texture map through a low-pass filter to prevent aliasing. If one set of texture coordinates is given to the access function, the texture will be filtered over the area of the surface element being shaded (see the [Shading Rate section in Part I](../section-4/#Shading.rate)). Four sets of texture coordinates can also be given to the access procedure, in which case the texture is filtered over the quadrilateral determined by those four points. The quality of texture antialiasing is controlled in the same way as spatial antialiasing. Parameters control how true the answer is, the effective number of samples used before filtering, and the type and width of the filter used. For this to be done properly (since texture maps are normally prefiltered), these filtering parameters are best given to the appropriate **RiMake...** procedure. For flexibility, however, they can also be changed at access time. [Table 15.1, Texture Access Parameters](#Table.15.1) gives the standard parameters to all the texture access functions; particular implementations may have additional parameters. If a parameter is encountered by an implementation that does not support its functionality, it should be ignored.

<table>
<thead>
<tr>
<th>Name</th>
<th>Type</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td>"blur"</td>
<td>varying float</td>
<td>Specifies an additional area to be added to the texture area filtered in both the s and t directions, expressed in units of texture coordinates. A value of 1.0 would request that the entire texture file be blurred into the result. A value of 0.001 would request that one extra texture pixel be added in the case of a one-thousand by one-thousand texture file.</td>
</tr>
<tr>
<td>"sblur"</td>
<td>varying float</td>
<td>Specifies "blur" individually in the s direction.</td>
</tr>
<tr>
<td>"tblur"</td>
<td>varying float</td>
<td>Specifies "blur" individually in the t direction.</td>
</tr>
<tr>
<td>"width"</td>
<td>uniform float</td>
<td>This value multiplies the width of the area being filtered over in both the s and t directions. A value of 0 effectively turns off texture antialiasing. The default value is 1.0.</td>
</tr>
<tr>
<td>"swidth"</td>
<td>uniform float</td>
<td>Specifies "width" individually in the s direction.</td>
</tr>
<tr>
<td>"twidth"</td>
<td>uniform float</td>
<td>Specifies "width" individually in the t direction.</td>
</tr>
<tr>
<td>"filter"</td>
<td>uniform string</td>
<td>Specifies the name of the filter to use for filtering over an area of the texture. The default is "box". Individual implementations may allow additional filters.</td>
</tr>
<tr>
<td>"fill"</td>
<td>uniform float</td>
<td>Specifies the value to be provided for channels requested that are not present in the texture file. This is most often useful for a shader that knows how to use a texture containing an alpha channel. If no alpha channel is present in the texture file, the texture system quietly provides a default value of 0.0 to requests for the alpha value resulting in a completely tranparent texture. Such a shader could provide its own "fill" value of 1.0 so that textures without an alpha channel would be opaque by default.</td>
</tr>
</tbody>
</table>

**<span id="Table.15.1">Table 15.1: Texture and Environment Map Access Parameters</span>**

#### <span id="texture">15.7.1 Basic texture maps</span>

Basic texture maps return either floats or colors.

float **texture** ( string name\[*channel*\]; \[*texture coordinates*,\] \[*parameterlist*\] )\
color **texture** ( string name\[*channel*\]; \[*texture coordinates*,\] \[*parameterlist*\] )

where *texture coordinates* is one of the following:

```
float s, t;
float s1,t1, s2,t2, s3,t3, s4,t4;
```

Return the filtered texture value. The cast before the function determines the type returned, either a float or a color. The *name* is the name of the texture map created using **RiMakeTexture**. The *channel* selector is optional; if it is not present, the brackets are also omitted and channel 0 is assumed. *channel* selects the starting channel in the texture. The number of channels returned depends on whether the texture is interpreted as a float or a color. *texture coordinates* are also optional. If present they consist either of a single 2-D coordinate or four 2-D coordinates. If no texture coordinates are given, the current values of (s,t) are used. *parameterlist* is a list of name-value pairs that allow greater control over texture access.

Some examples of the use of this function are:

```
c = texture( "logo" [0] );
c = color texture ( "logo" );
c = color texture ( "logo", 2*s, 4*t );
```

In the first two cases, the texture coordinates are the current values of the predefined variables *(s,t)*.

#### <span id="environment">15.7.2 Environment maps</span>

float **environment** ( string *name*\[*channel*\]; *texture coordinates*, \[*parameterlist*\] )\
color **environment** ( string *name*\[*channel*\]; *texture coordinates*, \[*parameterlist*\] )

where *texture coordinates* is one of the following:

```
point R;
point R1, R2, R3, R4;
```

Return the filtered texture value from an environment map. The cast before the function determines the type returned, either a float or a color. The *name* is the name of the texture map created using **RiMake...Environment**. The *channel* selector is optional; if it is not present, the brackets are also omitted and channel 0 is assumed. *channel* selects the starting channel in the texture. The number of channels returned depends on whether the texture is interpreted as a float or a color. This function expects either a single texture coordinate or four texture coordinates. These are points that are used to define a direction in space. The length of this vector is unimportant. *parameterlist* is a list of name-value pairs which allow greater control over texture access.

#### <span id="shadow">15.7.3 Shadow depth maps</span>

Shadow depth maps are z-buffer images as seen from a particular view point. Normally a shadow map is associated with a light source and represents a depth buffer rendered from the point of view of the light source. The texture coordinate of a shadow map is a point. The value returned is the fraction of points on the shaded surface that are farther from the light than the surface recorded in the depth map. A value of 1 indicates that the surface is completely in shadow and a value of 0 indicates that the surface is completely illuminated by the light source.

float **shadow**( string *name*\[*channel*\]; *texture coordinates*\[, *parameterlist*\] )

where *texture coordinates* is one of the following:

```
point P;
point P1, P2, P3, P4;
```

Return the shadow value from a shadow depth map. The *name* is the name of the texture map created using **RiMakeShadow**. The *channel* selector is optional; if it is not present, the brackets are also omitted and channel 0 is assumed. *channel* selects the starting channel in the texture. Only one channel of a shadow map is ever accessed. *texture coordinates* are points in the coordinate system in which the depth map was created. *parameterlist* is a list of name-value pairs that allow greater control over texture access.

#### <span id="Texture.info">15.7.4 Getting Information About Texture Maps</span>

float **<span id="textureinfo">textureinfo</span>** ( string texturename, dataname; output *type* variable )

Returns data that about a particular texture map, specified by the file name *texturename*. The *dataname* specifies the piece of information that will be returned in *variable*. The *dataname* is known to the renderer and its type and storage class match that of *variable*, the named data will be written into *variable* and **textureinfo**() will return a value of 1.0. If the data is unknown or the types do not match, *variable* will be unchanged and **textureinfo**() will return 0.0. Note that **textureinfo** data is always uniform. If *variable* is varying, the appropriate uniform-to-varying conversion will take place.

The standard data names supported by **textureinfo** are listed in [Table 15.3](#Table.15.3). A particular implementation may support additional **textureinfo** queries.

### <span id="Message.passing">15.8 Message Passing and Information Functions</span>

float **<span id="atmosphere">atmosphere</span>**( string paramname; output *type* variable )\
float **<span id="displacement">displacement</span>**( string paramname; output *type* variable )\
float **<span id="lightsource">lightsource</span>**( string paramname; output *type* variable )\
float **<span id="surface">surface</span>**( string paramname; output *type* variable )

<table>
<thead>
<tr>
<th>Name</th>
<th>Type</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td>"blur"</td>
<td>varying float</td>
<td>Specifies an additional area to be added to the texture area filtered in both the s and t directions, expressed in units of texture coordinates. A value of 1.0 would request that the entire texture file be blurred into the result. A value of 0.001 would request that one extra texture pixel be added in the case of a one-thousand by one-thousand texture file.</td>
</tr>
<tr>
<td>"sblur"</td>
<td>varying float</td>
<td>Specifies "blur" individually in the s direction.</td>
</tr>
<tr>
<td>"tblur"</td>
<td>varying float</td>
<td>Specifies "blur" individually in the t direction.</td>
</tr>
<tr>
<td>"width"</td>
<td>uniform float</td>
<td>This value multiplies the width of the area being filtered over in both the s and t directions. A value of 0 effectively turns off texture antialiasing. The default value is 1.0.</td>
</tr>
<tr>
<td>"swidth"</td>
<td>uniform float</td>
<td>Specifies "width" individually in the s direction.</td>
</tr>
<tr>
<td>"twidth"</td>
<td>uniform float</td>
<td>Specifies "width" individually in the t direction.</td>
</tr>
<tr>
<td>"samples"</td>
<td>uniform float</td>
<td>The effective sampling rate when filtering.</td>
</tr>
<tr>
<td>"bias"</td>
<td>varying float</td>
<td>Specifies an additional bias to add to shadow depth lookups in order to prevent incorrect self-shadowing of objects.</td>
</tr>
<tr>
<td>"filter"</td>
<td>uniform string</td>
<td>Specifies the name of the filter to use for performing the percentage-closer filtering over an area of the shadow map. The default is "box". Individual implementations may allow additional filters.</td>
</tr>
</tbody>
</table>

**<span id="Table.15.2">Table 15.2: Shadow Map Access Parameters</span>**

<table>
<thead>
<tr>
<th>Name</th>
<th>Type</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td>"resolution"</td>
<td>uniform float [2]</td>
<td>The highest resolution of the texture map.</td>
</tr>
<tr>
<td>"type"</td>
<td>uniform string</td>
<td>Returns the type of the texture map file: "texture", "shadow", or "environment".</td>
</tr>
<tr>
<td>"channels"</td>
<td>uniform float</td>
<td>The number of channels in the map.</td>
</tr>
<tr>
<td>"viewingmatrix"</td>
<td>uniform matrix</td>
<td>Returns a matrix that transforms points from "current" space to the "camera" space from which the texture was created. (\*).</td>
</tr>
<tr>
<td>"projectionmatrix"</td>
<td>uniform matrix</td>
<td>Returns a matrix that transforms points from "current" space to a 2D coordinate system where x and y range from -1 to 1. (\*)</td>
</tr>
</tbody>
</table>

(\*) "viewingmatrix" and "projectionmatrix" are only available for shadow maps or other textures that were created by rendering an image, and assume a common world-space of all cameras.

**<span id="Table.15.3">Table 15.3: Data names known to the textureinfo function.</span>**

These functions access the value of the parameter named *paramname* of one of the shaders attached to the geometric primitive that is currently being shaded. If the appropriate shader exists, and a parameter named *paramname* exists in that shader, and the parameter is the same type as *variable*, then the value of that parameter is stored in *variable* and the function returns 1; otherwise, *variable* is unchanged and the function returns 0.

Note that if the data corresponding to *name* is uniform, but the variable *variable* is varying, the appropriate uniform-to-varying conversion will take place, however, the reverse case is considered failure.

The **lightsource** function is only available inside **illuminance** blocks and refers to the light being examined by the current iteration.

float **<span id="incident">incident</span>**( string paramname; output *type* variable )\
float **<span id="opposite">opposite</span>**( string paramname; output *type* variable )

These functions access the value of the volume shader parameter *paramname* that is stored in the volume shaders attached to geometric primitive surface. **incident** accesses values from the volume shader that describes the volume which contains the incident ray `I`. **opposite** accesses values from the volume shader that describes the volume on the other side of the surface. If the named variable exists and is of the correct type, the value is stored in *value* and the function returns 1; otherwise, *value* is unchanged and the function returns 0.

Note that if the data corresponding to *name* is uniform, but the variable *variable* is varying, the appropriate uniform-to-varying conversion will take place, however, the reverse case is considered failure.

float **<span id="attribute">attribute</span>** ( string name; output *type* variable )

Returns data that is part of the primitive's attribute state, either from individual RenderMan Interface calls that set attributes or from the [**RiAttribute**](../section-4/#RiAttribute) call. The *name* specifies the piece of RenderMan Interface attribute state that will be returned in *variable*. If the data name is known to the renderer and its type and storage class match that of *variable*, the named data will be written into *variable* and **attribute**() will return a value of 1.0. If the data is unknown or the types do not match, *variable* will be unchanged and **attribute**() will return 0.0.

Note that if the data corresponding to *name* is uniform, but the variable *variable* is varying, the appropriate uniform-to-varying conversion will take place, however, the reverse case is considered failure.

The standard data names supported by **attribute** are listed in [Table 15.4](#Table.15.4). A particular implementation may support additional **attribute** queries.

float **<span id="option">option</span>** ( string name; output *type* variable )

Returns data that is part of the renderer's global option state, either from individual RenderMan Interface calls that set options or from the [**RiOption**](../section-4/#RiOption) call. The *name* specifies the piece of RenderMan Interface option state that will be returned in *variable*. If the data name is known to the renderer and its type and storage class match that of *variable*, the named data will be written into *variable* and **option**() will return a value of 1.0. If the data is unknown or the types do not match, *variable* will be unchanged and **option**() will return 0.0. Note that **option** data is always uniform. If *variable* is varying, the appropriate uniform-to-varying conversion will take place.

<table>
<thead>
<tr>
<th>Name</th>
<th>Type</th>
</tr>
</thead>
<tbody>
<tr>
<td>"ShadingRate"</td>
<td>uniform float</td>
</tr>
<tr>
<td>"Sides"</td>
<td>uniform float</td>
</tr>
<tr>
<td>"Matte"</td>
<td>uniform float</td>
</tr>
<tr>
<td>"GeometricApproximation:motionfactor"</td>
<td>uniform float</td>
</tr>
<tr>
<td>"displacementbound:sphere" (\*)</td>
<td>uniform float</td>
</tr>
<tr>
<td>"displacementbound:coordinatesystem" (\*)</td>
<td>uniform string</td>
</tr>
<tr>
<td>"identifier:name"</td>
<td>uniform string</td>
</tr>
</tbody>
</table>

(\*) Note that "displacementbound:sphere" does not return the value exactly as specified in the RIB file, but rather returns its length in the coordinate system returned by "displacementbound:coordinatesystem" (which currently always returns "camera").

**<span id="Table.15.4">Table 15.4: Data names known to the attribute function.</span>**

The standard data names supported by **option** are listed in [Table 15.5](#Table.15.5). A particular implementation may support additional **option** queries.

<table>
<thead>
<tr>
<th>Name</th>
<th>Type</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td>"Format"</td>
<td>uniform float [3]</td>
<td>x resolution, y resolution, pixel aspect ratio.</td>
</tr>
<tr>
<td>"DeviceResolution"</td>
<td>uniform float [3]</td>
<td>The resolution in x and y and the pixel aspect ratio. These are usually the three numbers passed to RiFormat, but may be different when RiFrameAspectRatio or RiScreenWindow are non-square.</td>
</tr>
<tr>
<td>"FrameAspectRatio"</td>
<td>uniform float</td>
<td>Frame aspect ratio.</td>
</tr>
<tr>
<td>"CropWindow"</td>
<td>uniform float [4]</td>
<td>Boundaries of the crop window.</td>
</tr>
<tr>
<td>"DepthOfField"</td>
<td>uniform float [3]</td>
<td>Fstop, focallength, focaldistance.</td>
</tr>
<tr>
<td>"Shutter"</td>
<td>uniform float [2]</td>
<td>Shutter open and close time.</td>
</tr>
<tr>
<td>"Clipping"</td>
<td>uniform float [2]</td>
<td>Near and far clip depths.</td>
</tr>
</tbody>
</table>

**<span id="Table.15.5">Table 15.5: Data names known to the option function.</span>**

float **<span id="rendererinfo">rendererinfo</span>** ( string name; output *type* variable )

Returns data that about the renderer itself. The *name* specifies the piece of information that will be returned in *variable*. The the data name is known to the renderer and its type and storage class match that of *variable*, the named data will be written into *variable* and **rendererinfo**() will return a value of 1.0. If the data is unknown or the types do not match, *variable* will be unchanged and **rendererinfo**() will return 0.0. Note that renderer data is always uniform. If *variable* is varying, the appropriate uniform-to-varying conversion will take place.

The standard data names supported by **rendererinfo** are listed in [Table 15.6](#Table.15.6). A particular implementation may support additional **rendererinfo** queries.

<table>
<thead>
<tr>
<th>Name</th>
<th>Type</th>
<th>Description</th>
</tr>
</thead>
<tbody>
<tr>
<td>"renderer"</td>
<td>uniform string</td>
<td>The brand name of the renderer.</td>
</tr>
<tr>
<td>"version"</td>
<td>uniform float [4]</td>
<td>Major, minor, release, and patch numbers.</td>
</tr>
<tr>
<td>"versionstring"</td>
<td>uniform string</td>
<td>The release numbers expressed as a string.</td>
</tr>
</tbody>
</table>

**<span id="Table.15.6">Table 15.6: Data names known to the rendererinfo function.</span>**

string **<span id="shadername">shadername</span>** ( )\
string **shadername** ( string shadertype )

If no parameter is passed, returns the name of the shader that is currently running. If the *shadertype* is supplied, this function returns the name of the shader of the specified type that is bound to the geometric primitive which is being shaded. Acceptable values of *shadertype* are "surface", "displacement", "atmosphere", "lightsource", "interior", "exterior". If the surface being shaded does not have a shader bound to it which matches the type, this function will return the empty string ("").

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

{{< pixar-permission >}}
