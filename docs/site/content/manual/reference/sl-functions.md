---
title: "SL Functions"
---

Built-in functions of the openRender shading language. A `triple` is any of `color`, `point`, `vector` or `normal`; `...` is an optional list of name-value parameters.

## Math

```
float abs(float x)               float sqrt(float x)
float ceil(float x)              float inversesqrt(float x)     /* 1/sqrt(x) */
float floor(float x)             float exp(float x)
float sin(float a)               float pow(float x, float y)
float cos(float a)               float log(float x)
float tan(float a)               float log(float x, float base)
float asin(float x)              float mod(float a, float b)
float acos(float x)              float radians(float degrees)
float atan(float x)              float degrees(float radians)
float round(float x)             float sign(float x)
float determinant(matrix m)
float atan(float y, float x)     /* full -PI..PI range */
clamp(a, min, max)               /* float or triple, inclusive */
max(a, b, ...)  min(a, b, ...)   /* floats, or component-wise triples */
mix(a, b, alpha)                 /* (1-alpha)*a + alpha*b; alpha float or per component */
step(float min, float value)
smoothstep(float min, float max, float value)
spline([string basis,] float value, f1, f2, f3, f4, ...)
spline([string basis,] float value, type values[])
```

Angles are in radians; `degrees()` converts radians to degrees and `radians()` the reverse. `round()` returns the nearest integer, and a value halfway between two integers goes away from zero: `round(2.5)` is 3 and `round(-2.5)` is -3. `sign()` returns -1, 0 or 1. The spline basis is `"catmull-rom"` (default), `"bezier"`, `"bspline"` or `"hermite"`.

## Geometry

```
float length(vector v)
float distance(point p1, point p2)
float ptlined(point p1, point p2, point q)   /* distance from q to the segment p1-p2 */
normalize(triple v)                          /* a zero-length input gives zero */
vector reflect(vector I, vector N)           /* I - 2*(N.I)*N */
vector refract(vector I, vector N, float eta)
fresnel(vector I, normal N, float eta, output float Kr, output float Kt
        [, output vector R, output vector T])
faceforward(vector N, vector I [, vector Nref])
calculatenormal(point P)
float area(point P [, string measure])       /* "shading" (default) or "dicing" */
float depth(point P)                         /* P's z between the clipping planes: 0 at near, 1 at far */
Du(x)  Dv(x)                                 /* float or triple */
Deriv(num, float den)                        /* Du(num)/Du(den) + Dv(num)/Dv(den) */
xcomp(t)  ycomp(t)  zcomp(t)
setxcomp(t, float v)  setycomp(t, float v)  setzcomp(t, float v)
comp(triple t, float i)           comp(matrix m, float row, float col)
setcomp(triple t, float i, float v)   setcomp(matrix m, float row, float col, float v)
```

Component indices start at 0.

## Transformations

```
point  transform([string from,] string to, point p)
point  transform([string from,] matrix m, point p)
vector vtransform(...)                       /* same four forms, for vectors */
normal ntransform(...)                       /* same four forms, for normals */
color  ctransform([string from,] string to, color c)
matrix translate(matrix m, point t)
matrix scale(matrix m, point s)
matrix rotate(matrix m, float angle, vector axis)
point  rotate(point p, float angle, point p1, point p2)
```

Colour spaces: `"rgb"` (the default `from`), `"hsl"`, `"hsv"`, `"xyz"`, `"yiq"`, `"xyy"`, `"cie"`.

## Noise and random

```
noise(x)  cellnoise(x)        /* x: float; float, float; point; point, float */
pnoise(float x, float period)
pnoise(float x, float y, float xperiod, float yperiod)
pnoise(point p, point period)
pnoise(point p, float t, point period, float tperiod)
random()  urandom()           /* uniform in [0,1) */
```

Each returns a float or a triple, depending on the type it is assigned to.

### random() and urandom()

`random()` and `urandom()` are the same function. Their values come from the scene's sampler (see [Sampling options](/manual/reference/options#sampling-options)), not from a running generator. Each call at each shading point draws from its own sub-stream, keyed by:

- the point: the object and the point's place on it, or the ray that reached it;
- the shader: its name and the light or surface instance it belongs to;
- the call site in the shader;
- how many times that call has already run at that point.

So:

- A point gets the same values whichever thread, bucket or process shades it, and under the interpreter (`.rslo`) and the JIT (`.slo`) alike.
- Two calls, or two turns of one loop, get different values, and adding a call does not change what the others draw.
- The derivatives `Du()` and `Dv()` of a drawn value are 0.

Each draw is the first sample of its own sub-stream, so the turns of a loop of `random()` calls are not stratified against each other. When the loop is an integral the sampler should stratify, use the `"samples"` option of `trace()` or `transmission()`, or the sample count of `occlusion()` or `gather()`.

`random()` is always varying: assigning it to a `uniform` variable is a compile error.

## Lighting

```
color ambient()
color diffuse(normal N)
color diffuse(point P, normal N, float angle)
color phong(normal N, vector I, float size)
color specular(normal N, vector I, float roughness)
color specularbrdf(vector L, normal N, vector I, float roughness)
clearlighting()                 /* run the lights again at the next lighting call */

illuminate(point position) { ... }
illuminate(point position, vector axis, float angle) { ... }
solar() { ... }
solar(vector axis, float angle) { ... }
illuminance([string category,] point position) { ... }
illuminance([string category,] point position, vector axis, float angle) { ... }
```

The three-argument `diffuse()` runs the lights at `P` and adds only those whose direction lies within `angle` of `N`; the one-argument form uses the surface's `P` and a half-angle of π/2.

In `illuminance`, a category `"name"` selects the lights whose `__category` contains name, `"-name"` excludes them, and `""` or no category means all lights.

## Texturing

```
texture(string name [, float s, float t | 8 corner coordinates], ...)   /* float, color, point, vector or normal */
environment(string name, vector R, ...)
shadow(string name, point P, ...)
float textureinfo(string name, string property, output type result)
float filterstep(float edge, float s, ...)
float filterstep(float edge, float s1, float s2, ...)
```

Optional parameters of `texture()`: `"filter"`, `"blur"`, `"width"`, `"swidth"`, `"twidth"`, `"fill"`, `"samples"`. `environment()` and `shadow()` take the same, plus `"bias"`, `"samplecone"` and `"label"` when the name is `"raytrace"`. `filterstep()` takes `"width"` and `"filter"` (`"gaussian"`, `"box"`, `"triangle"`, `"sinc"`, `"catmull-rom"`, `"blackman-harris"`, `"mitchell"`).

## Global illumination and baking

```
color photonmap(string map, point P [, normal N], ...)
color indirectdiffuse(point P, normal N, float samples, ...)
float occlusion(point P, normal N, float samples, ...)
float bake3d(string file, string channels, point P, normal N, ...)
float texture3d(string file, point P, normal N, ...)
```

See [Global illumination](/manual/reference/global-illumination) and [Baking 3D Textures](/manual/reference/baking-3d-textures).

## Ray tracing

```
gather([string category,] point P, vector dir, float angle, float samples, ...) { ... } [else { ... }]
color trace(point P, vector dir, ...)
float trace(point P, vector dir)        /* the distance to the nearest hit */
color transmission(point P1, point P2, ...)
float visibility(point P1, point P2)
float raydepth()
string raylabel()
float rayinfo(string key, output value)
```

See [Raytracing in SL](/manual/reference/raytracing-in-sl).

## Message passing and information

```
float attribute(string name, output type result)
float option(string name, output type result)
float rendererinfo(string name, output type result)
float surface(string name, output type result)
float displacement(string name, output type result)
float lightsource(string name, output type result)
float incident(string name, output type result)
float opposite(string name, output type result)
string shadername()
string shadername(string shadertype)
```

## Strings

```
string concat(string a, string b, ...)
float  match(string a, string b)
string format(string fmt, ...)
printf(string fmt, ...)
```

`match()` returns 1 when the two strings are equal and 0 otherwise. It does no pattern matching.

`format()` and `printf()` read these specifiers, with no width or precision:

| Specifier | Argument | Printed as |
|---|---|---|
| `%f` | float | a decimal number |
| `%d` | float | its integer part |
| `%c`, `%p`, `%n` | color, point, vector or normal | `(x,y,z)` |
| `%m` | matrix | sixteen numbers, in four bracketed groups of four |
| `%s` | string | the string |
| `%%` | none | `%` |

Any other character after `%` is printed as it is, and uses no argument: `%v` prints `v`.
