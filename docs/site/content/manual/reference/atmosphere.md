---
title: "Atmosphere"
---

An atmosphere shader is a volume shader that changes the colour and opacity a camera ray brings back from the surface it hits. It models the space between the camera and the surface: fog, haze, depth cueing.

`Atmosphere` is an attribute. It applies to the objects declared after it in the current attribute block, and it is saved and restored with the other attributes.

```
Atmosphere "fog" "float distance" [12] "color background" [0.6 0.65 0.7]
```

## When it runs

- After the surface shader, at a point that a camera ray hits.
- Never on a ray a shader traces (a reflection, a refraction, a shadow ray). An object seen in a mirror is fogged once, at the mirror, not again along the reflected ray.
- Never on an object with `Matte 1`.
- Only where a camera ray hits an object. A pixel that sees no geometry runs no atmosphere shader. To fog the whole frame, put a backdrop behind the scene.

The `fog` shader is tested on the reyes, zbuffer and raytrace hiders, with `.rslo` and `.slo` shaders.

In the shader, `P` is the hit point, `I` is the vector from the camera to it, and `Ci` and `Oi` are the colour and opacity the surface shader produced. The shader writes `Ci` and `Oi`.

`Interior` and `Exterior` are different: they attenuate the rays a surface shader traces, not camera rays.

## The shipped atmosphere shaders

### fog

| Parameter | Type | Default |
|---|---|---|
| `distance` | float | 1 |
| `background` | color | 0 |

```
volume
fog (float distance = 1;
     color background = 0) {

    float d;

    d = 1 - exp(-length(I) / distance);
    Ci = mix(Ci, background, d);
    Oi = mix(Oi, color(1, 1, 1), d);
}
```

The fraction of fog grows exponentially with the distance from the camera. At `distance` units, about 63% of the colour is fog. The opacity rises toward 1 by the same fraction.

### depthcue

| Parameter | Type | Default |
|---|---|---|
| `mindistance` | float | 0 |
| `maxdistance` | float | 1 |
| `background` | color | 0 |

```
volume
depthcue (float mindistance = 0,
                maxdistance = 1;
          color background = 0) {

    float d = clamp((depth(P) - mindistance) / (maxdistance - mindistance), 0, 1);
    Ci = mix(Ci, background, d);
}
```

`depth(P)` is normalised to the clipping range: 0 at the near clipping plane, 1 at the far one. So `mindistance` and `maxdistance` are fractions of that range, not distances in scene units. With `Clipping 0.1 1000`, a point 50 units in front of the camera has a depth of about 0.05. `depthcue` changes the colour only, not the opacity.

## Sample image

{{< figs >}}
{{< fig src="images/atmosphere.png" caption="A row of six plastic spheres on a grey floor, fading into blue-grey fog with distance" >}}
{{< /figs >}}

## Recreate this image

The scene uses the reyes hider and the shipped `fog`, `ambientlight`, `distantlight`, `matte` and `plastic` shaders, so there is nothing to compile. A back wall fills every pixel above the floor, so every camera ray hits geometry and runs the atmosphere.

The scene, `atmosphere.rib`:

```
##RenderMan RIB-Structure 1.0
version 3.03
# Atmosphere: a row of spheres on a floor, receding into fog.
# Made for the reyes hider and the default shader format (.rslo).
# The back wall fills every pixel above the floor, so every camera ray
# hits geometry and runs the atmosphere shader.
Hider "reyes"
PixelSamples 3 3
Display "atmosphere.tif" "file" "rgb"
Projection "perspective" "fov" 40
Format 640 480 1
Clipping 0.1 1000
Translate 0 0 6
Rotate -10 1 0 0
WorldBegin
    LightSource "ambientlight" 1 "float intensity" [0.2]
    LightSource "distantlight" 2 "float intensity" [0.9] "point from" [0 0 0] "point to" [-1 -2 1]
    Atmosphere "fog" "float distance" [12] "color background" [0.6 0.65 0.7]
    AttributeBegin
        Color [0.7 0.7 0.7]
        Surface "matte"
        Polygon "P" [-80 -1.5 -2  80 -1.5 -2  80 -1.5 100  -80 -1.5 100]
        Polygon "P" [-80 -1.5 100  80 -1.5 100  80 60 100  -80 60 100]
    AttributeEnd
    AttributeBegin
        Color [0.8 0.2 0.15]
        Surface "plastic"
        Translate 2.4 -0.7 0
        Sphere 0.8 -0.8 0.8 360
    AttributeEnd
    AttributeBegin
        Color [0.2 0.6 0.3]
        Surface "plastic"
        Translate 1.2 -0.7 4
        Sphere 0.8 -0.8 0.8 360
    AttributeEnd
    AttributeBegin
        Color [0.2 0.35 0.8]
        Surface "plastic"
        Translate 0 -0.7 8
        Sphere 0.8 -0.8 0.8 360
    AttributeEnd
    AttributeBegin
        Color [0.8 0.2 0.15]
        Surface "plastic"
        Translate -1.2 -0.7 12
        Sphere 0.8 -0.8 0.8 360
    AttributeEnd
    AttributeBegin
        Color [0.2 0.6 0.3]
        Surface "plastic"
        Translate -2.4 -0.7 16
        Sphere 0.8 -0.8 0.8 360
    AttributeEnd
    AttributeBegin
        Color [0.2 0.35 0.8]
        Surface "plastic"
        Translate -3.6 -0.7 20
        Sphere 0.8 -0.8 0.8 360
    AttributeEnd
WorldEnd
```

Save the scene in an empty folder. From that folder, with `R` set to the root of a built openRender checkout, render it:

```
R=/path/to/openrender
export SHADERS=".:$R/build/shaders"
export DISPLAYS="$R/build/src/display/file"
$R/build/src/orender/orender atmosphere.rib
```

The image is written to `atmosphere.tif` in that folder.

## Known limitations

- Whether an atmosphere should run only on camera rays and skip matte objects is still to be checked against the RenderMan Interface Specification (GitHub #120). The behaviour above is the current one.
