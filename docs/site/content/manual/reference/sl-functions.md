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

The three-argument `diffuse(P, N, angle)` is an openRender extension of RISpec 3.2, which defines only `diffuse(N)`. It runs the lights at `P`, and with c = `N . normalize(L)` a light adds `(1 - __nondiffuse) * c * Cl` only when c is above `cos(angle)` and above 0: a light outside the cone or behind the surface adds nothing, whatever the angle. Pass a normalized `N` for `angle` to be the cone's half-angle. The one-argument form uses the surface's `P` and a half-angle of π/2.

In `illuminance`, a category `"name"` selects the lights whose `__category` contains name, `"-name"` excludes them, and `""` or no category means all lights.

`illuminance` also runs in `Interior`, `Exterior` and `Atmosphere` shaders, an openRender extension of RISpec 3.2 (see [Application Note #20](/references/pixars-renderman/application-notes/an-20/)).

### solar

`solar()` and `solar(axis, angle)` open a light's block that casts light from infinitely far away. RISpec 3.2 does not define the length of `L`
inside the block; openRender defines it so that a traced `shadow()` from the block always reaches past the bounds of the scene:

- `solar(axis, 0)`: `L` points along `axis`, at least as long as the diagonal of the scene's bound (a longer `axis` keeps its length).
- `solar(axis, angle)` with `angle` above 0, and `solar()` (the whole sphere around the axis `(0, 0, 1)`): the receivers inside the cone of
  half-angle `angle` around `axis` are lit, from the direction in the cone nearest the receiver's `illuminance` axis; `L` has the length of the
  bound's diagonal.

Rely on `Ps - L` lying past the bound, not on the exact length of `L`. On the receiver's side `normalize(-L)` is the direction toward the light, as everywhere.

## Texturing

```
texture(string name [, float s, float t | 8 corner coordinates], ...)   /* float, color, point, vector or normal */
environment(string name, vector R, ...)
shadow(string name, point P, ...)                       /* float or color */
shadow(string name, point P1, P2, P3, P4, ...)
float textureinfo(string name, string property, output type result)
float filterstep(float edge, float s, ...)
float filterstep(float edge, float s1, float s2, ...)
```

Optional parameters of `texture()`: `"filter"`, `"blur"`, `"width"`, `"swidth"`, `"twidth"`, `"fill"`, `"samples"`. `environment()` takes the same, plus `"bias"`, `"samplecone"` and `"label"` when the name is `"raytrace"`; `shadow()`'s are listed below. `filterstep()` takes `"width"` and `"filter"` (`"gaussian"`, `"box"`, `"triangle"`, `"sinc"`, `"catmull-rom"`, `"blackman-harris"`, `"mitchell"`).

### shadow()

`shadow()` answers how much of a light is blocked before it reaches `P`: 0 where the point is lit, 1 where it is fully in shadow. The first
argument chooses one of two forms, and every shader type may call either; `.rslo` and `.slo` behave the same, on every camera hider.

**The map form.** Any name other than `"raytrace"` (and the deprecated `"shadow"`) is a shadow map, made by `MakeShadow` or `otexmake -shadow`
from a depth image. The float form is the fraction of the filtered region that lies farther from the light than the map's depth; the colour form
returns the map's channels (a [transparency shadow map](/manual/reference/transparency-shadow-maps) gives its opacity). With four points the region is the
quadrilateral `P1` to `P4`, filtered as RISpec 3.2 Table 15.2 defines. `MakeShadow` reads the depth image by its content, so the tiled TIFF of a
`"shadow"` or `"zfile"` display is read without a message and a depth file under a name such as `spot.z` is accepted. One file name may be used by
`texture()` and by `shadow()` or `environment()` in the same frame, in either order: each call gets an object of its own kind.

**The traced form.** With the name `"raytrace"` the call traces a ray from `P` to the light's position and answers `1 - transmission` for each
channel (the float form is the mean of the channels), so a semi-transparent object blocks part of the light. Where the ray ends depends on
where the call is made:

| Where `shadow()` is called | End of the ray |
|---|---|
| A light, inside `illuminate` | `Ps - L`, the light's position |
| A light, inside `solar` | `Ps - L`, beyond the bounds of the scene (see `solar` above) |
| A surface or volume shader, inside `illuminance` | `Ps + L` for each light of the loop: the light's position; beyond the bounds of the scene for a distant light; for a [bound area light](/manual/reference/area-lights) the emitter point sampled for that pass |
| Anywhere else (a surface outside or after `illuminance`, a light outside its block) | none: the call answers 0, builds no ray and warns once |

The origin is always the argument `P`, also when it is not the shaded point; with four points, their centroid, and their extent is the
origin's footprint. Only objects with `Attribute "visibility" "int transmission" [1]` block the ray, by their
`Attribute "shade" "string transmissionhitmode"`. A call made at `Option "trace" "maxdepth"` traces nothing and answers 0. `oshader` warns, once
per call site, for a literal `"raytrace"` or `"shadow"` in a shader that is not a light and outside every `illuminance`; the warning does not
stop the compile. See [Raytraced shadows / reflections](/manual/reference/raytraced-shadows-and-reflections).

**Parameters.** Both forms accept every parameter below and ignore the ones they do not use; any other name is reported as an unknown parameter.

| Parameter | Map form | Traced form |
|---|---|---|
| `"blur"` | blur added in s and t | cone half-angle (the larger of `"blur"` and `"samplecone"`) |
| `"sblur"`, `"tblur"` | blur of one direction, replacing `"blur"` there | ignored |
| `"width"` | footprint multiplier | origin footprint multiplier (as `"samplebase"`) |
| `"swidth"`, `"twidth"` | footprint multiplier, one direction | origin footprint multiplier, one direction |
| `"samples"` | filter samples | rays per point |
| `"bias"` | depth bias of the comparison | ignored: `Attribute "trace" "float bias"` applies |
| `"filter"` | filter name (`"box"` by default) | ignored |
| `"fill"` | value where nothing is found | no effect |
| `"samplecone"`, `"samplebase"`, `"maxdist"`, `"label"` | no effect | cone half-angle, origin jitter scale (1 by default), ray length limit, ray label |
| `"minsamples"`, `"subset"`, `"hitmode"`, `"hitsides"` | no effect | ignored (no adaptive sampling, no trace groups; the `transmissionhitmode` attribute decides the hit mode) |

`"sampleBase"` is the old spelling of `"samplebase"` and the map name `"shadow"` the old name of the traced form: both still work and warn once per shader.
As the shadow-map lookup's `"width"` is used for both directions when it is not 0, `"swidth"` and `"twidth"` take effect only with `"width"` 0.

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
