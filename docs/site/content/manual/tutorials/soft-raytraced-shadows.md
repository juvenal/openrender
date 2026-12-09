---
title: "Soft Raytraced Shadows"
date: 2025-12-10
---

A ray-traced shadow, as in [Raytraced Shadows](/manual/tutorials/raytraced-shadows), traces one ray from each shaded point straight at the light, so its edge is hard. A soft edge comes from tracing several rays spread over a cone around that direction and averaging what they find.

## The shadow() parameters

`shadow("raytrace", ...)` takes the cone and the ray count as named parameters:

| Parameter | Default | Meaning |
|---|---|---|
| `"blur"` | 0 | Half-angle of the cone, in radians. |
| `"samplecone"` | 0 | The same half-angle; the larger of `"blur"` and `"samplecone"` is used. |
| `"samples"` | 1 | Number of rays traced per shaded point. |
| `"samplebase"` | 1 | Spreads the rays' origins over a small area around the point, scaled by the point's footprint. `"width"`, `"swidth"` and `"twidth"` scale it further. The older spelling `"sampleBase"` still works and warns once per shader. |
| `"maxdist"` | none | Limits the length of the rays. |
| `"label"` | none | Names the rays. |

The rays are spread evenly over the cone, and the shadow is the average of what they hit. A half-angle of 0.1 is about 5.7 degrees; a value of 1 is about 57 degrees, not a whole hemisphere.

`transmission()` takes `"samplecone"` and `"samples"` as well, but not `"blur"`: it reports an unknown parameter.

Every ray ends at the light's position, whether a light makes the call or a surface does inside `illuminance`, so the softness does not depend on where the call is made. `"sblur"`, `"tblur"`, `"filter"` and `"bias"` belong to the shadow-map form and a traced call ignores them; its bias is the object's `Attribute "trace" "float bias"`. [SL functions](/manual/reference/sl-functions) has the full list.

## A light with a blurred shadow

The shipped `shadowdistant` light passes neither parameter, so write a light that does. `softdistant.sl`:

```
light
softdistant (float intensity = 1;
             color lightcolor = 1;
             point from = point "shader" (0,0,0),
                   to = point "shader" (0,0,1);
             string shadowname = "raytrace";
             float blur = 0;
             float samples = 1) {

    vector dir = to - from;

    solar (dir, 0) {
        color vis = 1;
        if (shadowname != "")
            vis = 1 - shadow(shadowname, Ps, "blur", blur, "samples", samples);
        Cl = vis * intensity * lightcolor;
    }
}
```

Compile it with `oshader softdistant.sl` and put the result on the shader search path. In the scene of the [Raytraced Shadows](/manual/tutorials/raytraced-shadows) tutorial, replace the light with:

```
LightSource "softdistant" 1 "point from" [0 0 0] "point to" [0 0 1] "float intensity" [0.6] "float blur" [0.1] "float samples" [1]
```

The square still needs `Attribute "visibility" "int transmission" [1]` to cast a shadow.

## Samples, noise and cost

With one sample, each shaded point picks one direction inside the cone, and neighbouring points pick different ones: the penumbra is there, but it is noisy. More samples average the noise away. Each sample is one more ray from every shaded point, so the time spent on the shadow grows in proportion to `"samples"`.

{{< figs >}}
{{< fig src="images/scenes/soft-shadow-1-sample.png" caption="blur 0.1 with 1 sample: a noisy penumbra" >}}
{{< fig src="images/scenes/soft-shadow-64-samples.png" caption="blur 0.1 with 64 samples: a smooth penumbra" >}}
{{< /figs >}}

The shadow is computed once per shaded point, and on every hider what the camera sees is shaded on grids set by `ShadingRate`, so raising `PixelSamples` does not smooth it: raise `"samples"`, or shade more finely with a smaller `ShadingRate`.

The draws are keyed to the shaded point, so the noise is the same from one render to the next and at any thread count.

## Area lights instead

A blurred cone only imitates a light of some size. For a physically based soft shadow, bind a light to real geometry with `AreaLightSource`: the light is sampled over the geometry's surface, and the shadow comes out with a true umbra and penumbra. See [Area lights](/manual/reference/area-lights).
