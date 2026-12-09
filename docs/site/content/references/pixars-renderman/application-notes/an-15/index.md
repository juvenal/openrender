---
title: "Application Note #15 — Making Shadows with RenderMan"
weight: 15
sidebar: references
---

A light shader decides how much of its light reaches a point. To cast shadows it needs to know whether something lies
between the light and the point. openRender gives a light two ways to find out: look the point up in a shadow map, a
depth image rendered from the light beforehand, or trace a ray from the point towards the light. Both are reached through
the same Shading Language call, `shadow()`, so one light shader can do either. This page covers both, with a scene that
renders the same light each way.

## What is standard

RISpec 3.2 defines the shadow map workflow: a depth image (`"z"` output), `MakeShadow` to turn it into a shadow map, and
`shadow()` with the `"blur"`, `"samples"`, `"bias"`, `"width"`, `"swidth"`, `"twidth"` and `"filter"` parameters to read
it. openRender implements all of these. The display types `"shadow"` and `"zfile"`, the `depthfilter` hider option and
ray-traced shadows through `shadow("raytrace", ...)` are not in RISpec; openRender spells them the way PhotoRealistic
RenderMan does.

## A light that can cast both kinds of shadow

`shadow(name, P)` returns how much of the light is blocked at `P`: 0 for fully lit, 1 for fully in shadow. The light below
multiplies its light by one minus that value. Its `shadowname` is a map name, `"raytrace"`, or empty for no shadow. The
file, `mapspot.sl`:

```
light mapspot(float intensity = 1;
              color lightcolor = 1;
              point from = point "shader" (0, 0, 0);
              point to = point "shader" (0, 0, 1);
              float coneangle = radians(30);
              float conedelta = radians(5);
              string shadowname = "";
              float samples = 16;
              float blur = 0;
              float bias = -1)
{
    uniform vector axis = normalize(to - from);
    float cosangle, atten, unlit;

    illuminate(from, axis, coneangle) {
        cosangle = (L . axis) / length(L);
        atten = smoothstep(cos(coneangle), cos(coneangle - conedelta), cosangle);
        unlit = 0;
        if (shadowname != "") {
            if (bias < 0)
                unlit = shadow(shadowname, Ps, "samples", samples, "blur", blur);
            else
                unlit = shadow(shadowname, Ps, "samples", samples, "blur", blur, "bias", bias);
        }
        Cl = atten * (1 - unlit) * intensity * lightcolor;
    }
}
```

Compile it with `oshader mapspot.sl`. The shipped `shadowspot`, `shadowdistant` and `shadowpoint` lights follow the same
pattern with fewer controls; `shadowpoint` takes six maps, one per axis direction, and traces its shadows when any of the
six names is empty.

## Shadow maps

### Step 1: render depth from the light

Render the scene from the light's position, looking where the light points, into a depth output. The display type
`"shadow"` (or `"zfile"`) with the `"z"` mode writes a TIFF of camera-space depths through openRender's file driver,
together with the matrices of the view it was rendered from:

```
FrameBegin 1
  Format 512 512 1
  PixelSamples 1 1
  PixelFilter "box" 1 1
  ShadingRate 4
  Display "spot-depth.tif" "shadow" "z"
  Projection "perspective" "fov" 90
  Clipping 2 20
  ConcatTransform [0.707107 -0.577350 -0.408248 0  0 0.577350 -0.816497 0  0.707107 0.577350 0.408248 0  0 0 7.348469 1]
  WorldBegin
    ReadArchive "world.rib"
  WorldEnd
FrameEnd
```

- The camera transform places the eye at the light's `from` point, (3, 6, −3), looking at its `to` point, the origin.
- The field of view must cover the light's whole cone (here 2 × 30° plus a margin). Points outside the map are treated as
  lit.
- Only depth matters, so the pass can shade coarsely (`ShadingRate 4`) with one sample per pixel.
- Resolution sets the sharpest shadow edge the map can give. A map that covers a wide cone needs more pixels for the
  same sharpness on the ground.

### Step 2: make the shadow map

Convert the depth image into a shadow map, in the RIB between the two frames:

```
MakeShadow "spot-depth.tif" "spot.shd"
```

or from the command line, with the texture tool:

```
otexmake -shadow spot-depth.tif spot.shd
```

`shadow()` reads only a file made this way; the raw depth image is not a shadow map. `MakeShadow` and `otexmake` read the
tiled TIFF the `"shadow"` display writes, and they recognise a TIFF by its content when its name has no image suffix they
know, so a depth image named `spot.z` works as well as `spot-depth.tif`.

### Step 3: use it

Pass the map's name to the light:

```
LightSource "mapspot" 2 "point from" [3 6 -3] "point to" [0 0 0] "float intensity" [1]
    "string shadowname" ["spot.shd"] "float samples" [16] "float bias" [0.05]
```

![A sphere and a post on a floor, lit by a spot light; their shadows come from a shadow map and have hard edges.](shadow-map.png)

### The lookup parameters

| Parameter | Effect on a shadow map lookup |
|---|---|
| `"samples"` | Number of depth tests averaged per lookup. The default is 1, which gives a hard, stair-stepped edge; 16 or more smooths it. |
| `"blur"` | Widens the area tested, as a fraction of the map's width. With enough samples it softens the edge evenly. |
| `"bias"` | Distance subtracted from the point's depth before the test, so a surface does not shadow itself. The default is the object's `Attribute "trace" "float bias"` ([Attributes, Ray tracing](/manual/reference/attributes#ray-tracing)). A traced call ignores it (below). |
| `"filter"` | The filter that weights the samples (default `"box"`). |
| `"width"` | Scales the area tested around the point's own footprint. |

In the current code `"swidth"` and `"twidth"` take effect only when `"width"` is 0: `"width"` defaults to 1 and, when it is
not 0, it is used for both directions.
{.warn}

![The same scene with blur 0.02 and 64 samples: the shadow edges are soft.](shadow-map-blur.png)

A blurred map gives the same softness everywhere along the edge. A real area light gives a shadow that is sharp where the
object touches the ground and softer farther away; see [Area lights](/manual/reference/area-lights) for lights with real
geometry.

### Bias, self-shadowing and the depth filter

A shadow map stores one depth per pixel, and a surface seen at a grazing angle covers a range of depths within one pixel.
Without enough bias the surface shadows itself in a pattern of stripes or dots; with too much, shadows detach from the
objects that cast them. Two settings help:

- `"bias"` in the `shadow()` call or the light's parameter, as above, or `Attribute "trace" "float bias"` on the receiving
  objects.
- The depth filter of the depth pass, which chooses the depth each pixel records: `"min"` (the default), `"max"`,
  `"average"` or `"midpoint"`. `"midpoint"` stores the depth halfway between the first and second surfaces, which keeps
  the surface closest to the light out of its own shadow without a bias. Set it with
  `Option "hider" "string depthfilter" ["midpoint"]`, or as PhotoRealistic RenderMan writes it, on the hider statement:
  `Hider "hidden" "depthfilter" ["midpoint"]`. The reyes hider supports all four; the raytrace hider supports `"min"` and
  `"midpoint"`. See [Options, Hider](/manual/reference/options#hider).

### Semi-transparent casters

A depth map records the first opaque surface only, so a coloured or half-transparent object casts a fully black shadow.
openRender's transparency shadow maps (`Display "name.tsm" "tsm" "z"`) store opacity as a function of depth instead; see
[Transparency shadow maps](/manual/reference/transparency-shadow-maps).

## Ray-traced shadows

Pass `"raytrace"` as the map name and `shadow()` traces a ray from the point to the light instead of reading a map:

```
LightSource "mapspot" 2 "point from" [3 6 -3] "point to" [0 0 0] "float intensity" [1]
    "string shadowname" ["raytrace"] "float samples" [1]
```

There is no depth pass and no bias to tune, and shadows are exact at any distance, but every shaded point pays for a ray.
A traced call ignores a `"bias"` given to it: the ray's start is offset by the receiving object's `Attribute "trace" "float bias"` instead.
A traced shadow ray only hits objects that are visible to transmission rays, which they are not by default:

```
Attribute "visibility" "int transmission" [1]
```

The scene's shared geometry file sets this on every object. With `"samples"` above 1 and a `"blur"` (for a traced
shadow, the half-angle of a cone in radians), the rays spread over the cone and the shadow softens. The tutorials
[Ray-traced shadows](/manual/tutorials/raytraced-shadows) and [Soft ray-traced shadows](/manual/tutorials/soft-raytraced-shadows)
cover the details, including coloured shadows through semi-transparent objects.

The traced form also works from a surface shader, inside its `illuminance` loop: `shadow("raytrace", P)` there traces from
`P` to the position of the light the loop is visiting, so a surface can test its own shadows, light by light. Outside every
light (a surface shader outside `illuminance`, or a light shader outside its `illuminate` or `solar` block) a traced call
has no light to aim at: it returns 0, not shadowed, with a warning, and `oshader` warns at compile time when it can see
such a call. The old name `"shadow"` for the traced form still works, with a warning; write `"raytrace"`. See
[Ray-traced shadows and reflections](/manual/reference/raytraced-shadows-and-reflections) for the whole parameter list.

![The same scene with ray-traced shadows.](shadow-raytrace.png)

## Choosing

| | Shadow map | Ray-traced |
|---|---|---|
| Extra pass | one depth render per light (six for a point light) | none |
| Edge quality | limited by map resolution; bias to tune | exact |
| Soft edges | `"blur"` and `"samples"`, even softness | `"blur"` and `"samples"` (a cone), or an area light |
| Transparent casters | black, unless the map is a transparency shadow map | follow `transmissionhitmode` |
| Reuse | a map serves every frame in which the light and casters stay still | traced again every frame |

## The whole scene

`world.rib`, the geometry every frame reads:

```
AttributeBegin
  Attribute "visibility" "int transmission" [1]
  Surface "matte"
  Polygon "P" [-5 0 -5  -5 0 5  5 0 5  5 0 -5]
  AttributeBegin
    Translate 0 1 0
    Color [0.9 0.5 0.3]
    Sphere 1 -1 1 360
  AttributeEnd
  AttributeBegin
    Translate -1.8 0 1.2
    Rotate -90 1 0 0
    Color [0.4 0.6 0.9]
    Cylinder 0.3 -1.8 1.8 360
  AttributeEnd
AttributeEnd
```

`shadows.rib` holds four frames: the depth pass shown in step 1, then `MakeShadow`, then three views from the camera that
differ only in the light's shadow parameters. Each view frame is:

```
FrameBegin 2
  Format 320 240 1
  PixelSamples 4 4
  Display "shadow-map.tif" "file" "rgb"
  Projection "perspective" "fov" 40
  ConcatTransform [1 0 0 0  0 0.916157 -0.400819 0  0 0.400819 0.916157 0  0 -0.458079 8.932534 1]
  WorldBegin
    LightSource "ambientlight" 1 "float intensity" [0.15]
    LightSource "mapspot" 2 "point from" [3 6 -3] "point to" [0 0 0] "float intensity" [1] "string shadowname" ["spot.shd"] "float samples" [16] "float bias" [0.05]
    ReadArchive "world.rib"
  WorldEnd
FrameEnd
```

The file starts with `Option "searchpath" "string shader" [".:&"]` and `Option "searchpath" "string archive" [".:&"]` so
that `mapspot` and `world.rib` are found next to it.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-15" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-15" "RISpec 3.3 draft" >}}
