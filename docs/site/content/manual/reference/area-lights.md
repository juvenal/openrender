---
title: "Area lights"
---

An area light is a light source bound to real geometry. `AreaLightSource` makes every primitive declared after it, in the same attribute block, the light's emitter. The light shader runs once per sample point on that geometry, so receivers get soft shadows with an umbra and a penumbra.

Area lights work on the reyes, zbuffer and raytrace hiders, with `.rslo` and `.slo` shaders. A render is identical at any thread count.

## Binding a light to geometry

```
AttributeBegin
    Attribute "arealight" "int samples" [16]
    AreaLightSource "arealight" 1 "float intensity" [3]
    Surface "constant"
    Polygon "P" [-1.5 3 -1.5  1.5 3 -1.5  1.5 3 1.5  -1.5 3 1.5]
AttributeEnd
Illuminate 1 1
```

- The light is on inside its own block, like a `LightSource`. After `AttributeEnd` it is off again: turn it on for the rest of the scene with `Illuminate`.
- Nested blocks inherit the binding. `AttributeEnd` and `AreaLightSource "null"` end it. A statement that fails (a missing shader, or one that is not a light) also ends it.
- The emitter is ordinary geometry. The camera sees it with its own `Surface`. It receives no light from its own light, and it never shadows its own light.
- `AreaLightSource` before `WorldBegin` makes a light that is not bound to anything, with a warning.
- A light with no emitting geometry in its block warns once and lights nothing.

## The arealight shader

The shipped `arealight` shader has two parameters:

| Parameter | Type | Default |
|---|---|---|
| `intensity` | float | 1 |
| `lightcolor` | color | 1 |

```
light
arealight (float intensity = 1;
           color lightcolor = 1) {

    N = normalize(N);

    illuminate (P, N, PI/2) {
        Cl = intensity * lightcolor * (N.normalize(L))/(L.L);
    }
}
```

For each sample, the renderer sets `P`, `N`, `Ng`, `dPdu`, `dPdv`, `u`, `v`, `s` and `t` to the sampled point's values, runs the shader, and scales `Cl` by the sample's visibility times the emitter's total area, divided by the sample count. The renderer adds no emitter cosine and no 1/r² falloff: the shader computes both. Any light shader can be bound this way.

Two consequences:

- The light emits only into the side its normal points to. `Orientation` and `ReverseOrientation` flip that side.
- `intensity` is per unit area. A larger emitter gives proportionally more light.

## Shadows

Only objects with the transmission visibility flag shadow an area light:

```
Attribute "visibility" "int transmission" [1]
```

An object without it lets the light through.

## Sample count and mode

The same two controls exist at three levels: the scene (`Option`), the light (the `Attribute` in force at its `AreaLightSource`), and the receiving object (its own `Attribute`).

```
Option "arealight" "int samples" [16]
Option "arealight" "string mode" ["full"]
Attribute "arealight" "int samples" [64]
Attribute "arealight" "string mode" ["fast"]
```

| Control | Values | Default |
|---|---|---|
| `samples` | an integer, at least 1 | 16 |
| `mode` | `full`, `fast`, `off` | `full` |

- Each control is taken from the most specific level that sets it: object, then light, then scene.
- `off` at any level wins: the light contributes nothing to that receiver.
- `fast` uses a quarter of the samples, rounded up, and at least 1.
- An out-of-range value or an unknown mode is an error. The previous setting is kept.
- A light-level setting must come before `AreaLightSource` in its block.

## Which primitives can emit

Polygons and polygon meshes, subdivision surfaces, blobbies, the quadrics, bilinear and bicubic patches, patch meshes, and NURBS (trims are honoured) can emit. Points, curves, implicit surfaces and DSO primitives cannot: they stay ordinary geometry, and the light reports how many it skipped. A CSG leaf emits from the whole leaf, not only from its part of the solid, with a warning.

## Sample image

{{< figs >}}
{{< fig src="images/arealights.png" caption="A square area light above a red sphere, a blue cylinder and a small yellow sphere, casting soft shadows on a grey floor" >}}
{{< /figs >}}

## Recreate this image

The scene uses the raytrace hider and the shipped `arealight`, `ambientlight`, `constant` and `matte` shaders, so there is nothing to compile.

The scene, `arealights.rib`:

```
##RenderMan RIB-Structure 1.0
version 3.03
# Area lights: a 3 x 3 quad emitter above three objects on a floor.
# Made for the raytrace hider and the default shader format (.rslo).
# The emitter is the quad itself, bound by AreaLightSource; the three
# objects carry the transmission flag, so they cast soft shadows.
Hider "raytrace"
PixelSamples 3 3
Display "arealights.tif" "file" "rgb"
Projection "perspective" "fov" 40
Format 640 480 1
Clipping 0.1 1000
Translate 0 0 12
WorldBegin
    LightSource "ambientlight" 1 "float intensity" [0.05]
    AttributeBegin
        Attribute "arealight" "int samples" [16]
        AreaLightSource "arealight" 2 "float intensity" [3]
        Color [1 1 1]
        Surface "constant"
        Polygon "P" [-1.5 3 -1.5  1.5 3 -1.5  1.5 3 1.5  -1.5 3 1.5]
    AttributeEnd
    Illuminate 2 1
    AttributeBegin
        Attribute "visibility" "int transmission" [1]
        Color [0.7 0.2 0.15]
        Surface "matte"
        Translate -1.8 -2 0.5
        Sphere 1 -1 1 360
    AttributeEnd
    AttributeBegin
        Attribute "visibility" "int transmission" [1]
        Color [0.2 0.35 0.7]
        Surface "matte"
        Translate 1.7 -2 -0.2
        Rotate -90 1 0 0
        Cylinder 0.6 -1 1 360
        Disk 1 0.6 360
        Disk -1 0.6 360
    AttributeEnd
    AttributeBegin
        Attribute "visibility" "int transmission" [1]
        Color [0.7 0.6 0.2]
        Surface "matte"
        Translate 0.2 -2.5 -2
        Sphere 0.5 -0.5 0.5 360
    AttributeEnd
    AttributeBegin
        Color [0.7 0.7 0.7]
        Surface "matte"
        Translate 0 -3 0
        Rotate -90 1 0 0
        Disk 0 20 360
    AttributeEnd
WorldEnd
```

Save the scene in an empty folder. From that folder, with `R` set to the root of a built openRender checkout, render it:

```
R=/path/to/openrender
export SHADERS=".:$R/build/shaders"
export DISPLAYS="$R/build/src/display/file"
$R/build/src/orender/orender arealights.rib
```

The image is written to `arealights.tif` in that folder.

## Replacing quadlight and spherelight

The `quadlight` and `spherelight` shaders are deprecated. They stay for existing scenes, with unchanged output, but they cast no shadows (GitHub #169). Use a `Polygon` or a `Sphere` under `AreaLightSource "arealight"` instead. To come close to a `quadlight`, give `arealight` the quadlight's intensity divided by the quad's area. The two differ slightly: the deprecated `quadlight` takes the emitter cosine at the quad's centre, `arealight` at each sample point.

## Known limitations

- The raytrace hider does not draw points and curves, so they cast no shadow from any light (GitHub #195).
- A moving emitter is sampled at the shading point's time. The raytrace hider gives each pixel sample its own time. Reyes and zbuffer shade a static receiver once, at shutter open, so there a moving emitter acts in its shutter-open position (GitHub #196).
