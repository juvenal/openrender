---
title: "Area lights"
aliases:
  - /manual/reference/hardcoded-shaders/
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

- The light is on inside its own block, like a `LightSource`. After `AttributeEnd` it is off again: turn it on for the rest of the scene with `Illuminate`, which switches a bound light as it switches any other.
- Every primitive created while the binding is in force emits: top-level geometry, what a procedural or a delayed archive expands to, and the leaves of an `ObjectInstance`.
- Nested blocks inherit the binding. `AttributeEnd` and `AreaLightSource "null"` end it. A statement that fails (a missing shader, or one that is not a light) also ends it: the geometry after it is ordinary.
- The emitter is ordinary geometry. The camera sees it with its own `Surface`, and openRender adds no radiance to it: a quad under the `constant` shader is bright only because that shader makes it so. The emitter receives no light from its own light, but every other light still lights it. It never shadows its own light.
- `AreaLightSource` before `WorldBegin` makes a light that is not bound to anything, with a warning.
- A light with no emitting geometry in its block warns once and lights nothing. It does not fall back to a point light.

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

For each sample, the renderer picks a point uniformly by area over the light's emitters and runs the shader once, with `P`, `N`, `Ng`, `dPdu`, `dPdv`, `u`, `v`, `s` and `t` set to that point's values. `N` is the emitter's own normal, with `Orientation` applied. Every other global is the lit point's: `Ps` is the point being lit. The derivatives `Du` and `Dv` of these values are 0. The renderer then scales `Cl` by `V / (n p)`, where `V` is 1 if the sample point sees the lit point and 0 if not, `n` is the sample count and `p` is 1 over the emitters' total area. The renderer adds no emitter cosine and no 1/r² falloff: the shader computes both. Any light shader can be bound this way, and it needs nothing special: its `P` and `N` are already the sampled point's, so it does not have to build an axis of its own.

With the shipped shader, the light a point receives is `intensity` times the integral, over the emitters, of the cosine at the emitter times the cosine at the lit point over r². Two consequences:

- The light emits only into the side its normal points to. `Orientation` and `ReverseOrientation` flip that side.
- `intensity` is per unit area, and the area is not divided out: a larger emitter gives proportionally more light. To match a light of a given total power, divide its intensity by the emitter's area.

The light is sampled on the surface as modelled: a displacement shader on the emitter does not move its sample points.

## Shadows

Only objects with the transmission visibility flag shadow an area light:

```
Attribute "visibility" "int transmission" [1]
```

This is the same flag that `transmission()`, `visibility()` and ray-traced `shadow()` read. An object without it, or with `transmission` 0, lets the light through, so a scene written without area lights casts the same shadows as before.

- The shadow test is one ray per sample, and the answer is yes or no. A volume shader along the ray does not attenuate it.
- The light's own emitters never block its samples. They are recognised by the light they belong to, so this holds at grazing angles and on curved emitters.
- Points and curves inside the light's block do not emit, but they are recognised the same way, so they never block their own light. Outside the block, flagged points and curves cast shadows from it on every hider.
- An implicit surface or a DSO primitive inside the light's block is not an emitter and is not excluded that way: with the transmission flag, it can shadow its own light.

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

- Each control is taken from the most specific level that sets it: object, then light, then scene. `samples` and `mode` are resolved separately.
- `off` at any level wins: the light contributes nothing to that receiver.
- `fast` uses a quarter of the samples, rounded up, and at least 1. Each of those samples still has its own shadow ray.
- The cost grows linearly with the sample count: each sample runs the shader once and traces one shadow ray.
- A `samples` value below 1 or an unknown mode is a `CODE_RANGE` error, and an unknown name is a `CODE_BADTOKEN` error. The previous setting is kept.
- A light-level setting must come before `AreaLightSource` in its block.
- When a scene is written back out as RIB, both controls are written. A shader reads them back with `attribute("arealight:samples", ...)`, `attribute("arealight:mode", ...)` and the same names in `option()`. An attribute that was never set is not found.

## Which primitives can emit

| Primitive | How it is sampled |
|---|---|
| Polygons and polygon meshes | exactly: triangles, and planar quads |
| Sphere, disk, cylinder, cone | exactly, partial sweeps included, when the transform is a rotation, a translation and one uniform scale |
| Paraboloid, hyperboloid, torus, or a quadric under any other transform | a table of 20 by 20 flat cells of the surface, which holds a little less area than the true surface (about 1.4 % less on a torus) |
| Bilinear patches | exactly when planar, otherwise the 20 by 20 table |
| NURBS patches | the 20 by 20 table |
| Bicubic patches, patch meshes, subdivision surfaces | a table of 8 by 8 cells per patch or face, a little low in area on strongly curved patches |
| Blobbies | through the polygon mesh made from them |

A trimmed surface emits only where the trim keeps it: every sample point is tested against the trim. Its area is approximate along the trim edge, and a surface with nothing left after the trim emits nothing, with a warning.

Points, curves, implicit surfaces and DSO primitives cannot emit: they stay ordinary geometry, and the light reports once how many it skipped. A CSG leaf emits from the whole leaf, not only from its part of the solid, with a warning.

## A bound light as the renderer's own interface sees it

openRender has one internal interface, the light service, through which a renderer component asks any light what it gives a point, and where it would start a path. A light made by `AreaLightSource` is one of its kinds, and nothing about the way you write a scene changes: the service is not called by any hider today, so a render is exactly what it was. What the interface fixes is the meaning of the numbers a bound light gives, so that a future integrator reads them correctly:

- **The geometry term is already in the light.** The value a bound light returns for a point is what its shader computes, which for the shipped `arealight` already holds the emitter's cosine and the 1/r² falloff. A consumer must not apply them a second time. For a rectangle, sphere or mesh light written in C++ (kinds that have no RIB statement) the value is the plain radiance instead, and the consumer applies the geometry itself.
- **The density is by area.** A bound light is sampled uniformly by area over its emitters, so the density it reports is `1` over the total emitter area, in units of area, and not a density by direction.
- **Emission.** When the light is asked where a path would start, the point is drawn by area on the emitters, as the photon pass draws it, and the direction is drawn uniformly over the hemisphere on the side of the emitter's normal. The power the draws add up to for the shipped shader is pi times `intensity` times the total area.

## Photons and motion

A photon pass (`Hider "photon"`) emits each photon of a bound light from a point on its emitters, so caustic and global photon maps see the light's real shape.

An emitter inside `MotionBegin` is sampled at the shading point's time. A frame with motion is shaded at 17 times across the shutter on the reyes and raytrace hiders, and each pixel sample reads the shading at its own time, so a moving emitter blurs on both, even on a receiver that does not move. The zbuffer hider shades at shutter open only, so there a moving emitter acts in its shutter-open position. With `Option "shadingrate" "string camerahits" ["hits"]` the reyes hider also shades a receiver that does not move at shutter open only.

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

The `quadlight` and `spherelight` shaders are deprecated. They stay for existing scenes. As with a bound area light, only objects that carry the `transmission` flag (see above) block their light; before GitHub #169 they cast no shadows at all, so a scene that sets the flag now renders with shadows it did not have.

- A deprecated `quadlight` becomes a `Polygon` with the same four corners under `AreaLightSource "arealight"`. Give `arealight` the quadlight's intensity divided by the quad's area: for a 2 by 2 quad, an intensity of 200 becomes 50. The deprecated shader takes the emitter cosine at the quad's centre, `arealight` at each sample point, so the two differ slightly: on the quad scene `examples/rib/tests/arealight-quadlight-agree-old-raytrace.rib` and its `-new-` counterpart, the two renders differ by about 4.5 of 255 on an 8 by 8 block average.
- A deprecated `spherelight` becomes a `Sphere` under `AreaLightSource "arealight"`, but the two are different lights. The deprecated shader radiates the same way in every direction from every point of its sphere, the far side included. A sphere bound as an emitter radiates only from the points that face the lit point. Expect a different falloff.

The C++ lights that used to stand behind these two names are gone; a scene that names `quadlight` or `spherelight` now loads the deprecated shaders.

## Known limitations

- Network rendering (`-P`) was not extended to bound lights.

A scene with no `AreaLightSource` renders exactly as it did before area lights were added.
