---
title: "Interior and Exterior shaders"
---

`Interior` and `Exterior` bind a volume shader to the two sides of a surface. When a surface shader traces a ray, the volume shader of the side the ray leaves into runs over the stretch of the ray. It changes the colour and opacity that the ray returns. Fog inside a glass object is the typical use.

This works for every surface, on the raytrace, reyes and zbuffer hiders, with `.rslo` and `.slo` shaders.

## Syntax

```
Interior "name" parameterlist
Exterior "name" parameterlist
```

Both are attributes. They apply to the geometry that follows, inside the current attribute block. The shader is a `volume` shader, for example the shipped `fog`:

| Parameter of `fog` | Default | Meaning |
|---|---|---|
| `float distance` | 1 | Distance over which the fog builds up. The blend is `1 - exp(-length(I) / distance)`. |
| `color background` | 0 | Colour the ray's colour is blended toward. |

```
Interior "fog" "float distance" [1] "color background" [0.9 0.1 0.1]
Exterior "fog" "float distance" [4] "color background" [0.1 0.1 0.9]
```

## Which rays, which side

- The rays are those a shader spawns with `trace()`, `environment("raytrace", ...)`, `gather()`, `transmission()` and a ray-traced `shadow()`: a surface's traced `shadow()` runs inside `illuminance`, toward the position of each light of the loop, and a light's runs inside its `illuminate` or `solar` block, toward the light. The volume belongs to the surface whose shader made the call, also for a light's call (the side of the surface the shader is shading).
- The volume belongs to the surface whose shader made the call, not to the surface the ray hits.
- The side is the sign of the ray direction against that surface's `N` at the call. A positive dot product reads `Exterior`. Zero or negative reads `Interior`.
- A side with no shader bound changes nothing.
- Camera rays get no volume step. A surface seen directly by the camera is not fogged by its own `Interior` or `Exterior`. Only the rays its shader traces are. A surface whose shader traces nothing shows no effect.
- `visibility()` and the float form of `trace()` run no volume step. Rays traced by a volume shader carry no volume.
- `Atmosphere` is separate. It applies to camera rays only.

### Segments

The shader runs once per segment of the ray. A segment ends at a hit or where the ray passes through a transparent surface; a new segment then starts with the same shader. A ray that hits nothing ends at `gather()`'s finite `maxdist`, at the destination of `transmission()`, or, for a traced `shadow()`, at the light's position (for a surface's call, the position of the light of the `illuminance` pass: a distant light's is a point beyond the scene's bound, a bound area light's the emitter point sampled for that pass), or else where it leaves the scene's bounds.

In the volume shader, `P` is the segment's end point and `I` is the segment vector, not normalised. `Ci` and `Oi` hold the colour and opacity the ray would otherwise return. The shader changes colour and opacity only.

### Visibility

`trace()` rays only hit objects visible to specular rays, and `transmission()` rays only objects visible to transmission rays. Both are off by default. Turn them on for the scene:

```
Attribute "visibility" "int specular" [1] "int transmission" [1]
```

## Sample image

{{< figs >}}
{{< fig src="images/volume-glass-fog.png" caption="Two glass spheres in front of a checkerboard; the right sphere has a red Interior fog" >}}
{{< /figs >}}

Both spheres use the shipped `glass` shader. Only the right one has `Interior "fog"`. The ray `glass` refracts into a sphere goes into its interior side, so the fog applies to the path through the glass. The rays leaving the sphere go to the exterior side, which has no shader. The scene is meant for the raytrace hider and `.rslo` shaders.

## Recreate this image

The scene uses the raytrace hider. It uses only shaders shipped with openRender, so there is nothing to compile.

The scene, `volume-glass-fog.rib`:

```
##RenderMan RIB-Structure 1.0
version 3.03
# Interior volume sample: two glass spheres in front of a checkerboard.
# Left sphere: glass only. Right sphere: the same glass plus Interior "fog" (red).
# Hider: raytrace. Shaders: shipped glass, fog, checker, ambientlight, distantlight.
# The format is pinned to .rslo: glass renders wrong under .slo (GitHub #157).
Option "shaderformat" "default" ["rslo"]
Hider "raytrace"
PixelSamples 4 4
Format 640 480 1
Display "volume-glass-fog.tif" "file" "rgb"
Projection "perspective" "fov" [40]
Clipping 0.1 1000
WorldBegin
  LightSource "ambientlight" 1 "float intensity" [0.3]
  LightSource "distantlight" 2 "float intensity" [0.9] "point from" [5 5 -5] "point to" [0 0 0]
  # trace() rays only see objects that are visible to specular rays
  Attribute "visibility" "int specular" [1] "int transmission" [1]
  AttributeBegin
    Color [0.9 0.9 0.9]
    Surface "checker" "float Kd" [0.8] "float frequency" [12] "color blackcolor" [0.1 0.1 0.15]
    Patch "bilinear" "P" [-10 -10 12  10 -10 12  -10 10 12  10 10 12]
  AttributeEnd
  AttributeBegin
    Color [1 1 1]
    Surface "glass"
    Translate -1.6 0 7
    Sphere 1.2 -1.2 1.2 360
  AttributeEnd
  AttributeBegin
    Color [1 1 1]
    Surface "glass"
    Interior "fog" "float distance" [4] "color background" [0.9 0.1 0.1]
    Translate 1.6 0 7
    Sphere 1.2 -1.2 1.2 360
  AttributeEnd
WorldEnd
```

The `Option "shaderformat"` line pins the `.rslo` shaders, because `glass` renders wrong under `.slo` (GitHub #157).
{.warn}

Save the scene in an empty folder. From that folder, with `R` set to the root of a built openRender checkout, render it:

```
R=/path/to/openrender
export SHADERS=".:$R/build/shaders"
export DISPLAYS="$R/build/src/display/file"
$R/build/src/orender/orender volume-glass-fog.rib
```

The image is written to `volume-glass-fog.tif` in that folder.

## Limitations

- The side comes from the shader's global `N` at the call. A shader that rewrites `N` before tracing, for example `N = faceforward(N, I)`, changes which volume its rays get.
- A camera ray gets no volume step, inside a solid or not.
- `trace()` ignores `maxdist` (GitHub #98).
- The shipped `glass` shader renders wrong, and differently at different thread counts, under `.slo`. Use `.rslo` (GitHub #157).
