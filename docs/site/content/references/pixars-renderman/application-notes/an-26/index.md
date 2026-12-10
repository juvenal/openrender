---
title: "Application Note #26 — Soft Shadows in PhotoRealistic RenderMan"
weight: 26
sidebar: references
---

A real light has a size, so the shadow it casts has a fully dark core, the umbra, and a soft rim, the penumbra, which widens the farther the receiver is from the object that casts the shadow. A shadow map is rendered from a single point, so a plain lookup gives a hard edge. PhotoRealistic RenderMan softened shadow maps by looking up several maps, rendered from points spread over the light, in one `shadow()` call: a comma-separated list of map names, with `"source"` describing the light's shape and `"gapbias"` tuning the lookup. openRender has no such form. It reads the name as one file name, and `"source"` and `"gapbias"` are reported as unknown parameters. It offers three other ways, from the cheapest to the most faithful.

## Blurring one shadow map

`shadow()` takes `"blur"` and `"samples"` for a map as for a traced shadow:

```
atten *= 1 - shadow(shadowname, Ps, "blur", 0.02, "samples", 16);
```

For a shadow map, `"blur"` is measured on the map itself, as a fraction of its width: each of the `"samples"` lookups is moved by up to half of `"blur"` in each direction. The edge softens by the same amount on the map wherever the receiver is, so the penumbra does not widen with distance from the caster as a real one does. `"bias"` sets the depth offset that keeps a surface from shadowing itself.

Maps are made from a depth render with `MakeShadow` or `otexmake -shadow`. A [transparency shadow map](/manual/reference/transparency-shadow-maps) also gives shadows of semi-transparent objects.

## Averaging several maps by hand

The multi-map lookup can be written in the light shader: render a map from each of a few points spread over the light, look each one up, and average. The light below takes up to four maps and blurs each lookup. The file, `multishadowspot.sl`:

```
light
multishadowspot (float intensity = 1;
                 color lightcolor = 1;
                 point to = point "shader" (0, 0, 1),
                       from = point "shader" (0, 0, 0);
                 string map1 = "", map2 = "", map3 = "", map4 = "";
                 float blur = 0, samples = 16, bias = 0.01;
                 float coneangle = radians(30),
                       conedeltaangle = radians(5),
                       beamdistribution = 2)
{
    uniform vector axis = normalize(to - from);
    uniform float cosoutside = cos(coneangle);
    uniform float cosinside = cos(coneangle - conedeltaangle);

    illuminate (from, axis, coneangle) {
        float cosangle = (L . axis) / length(L);
        float atten = pow(cosangle, beamdistribution) / (L . L);
        atten *= smoothstep(cosoutside, cosinside, cosangle);

        float sum = 0, count = 0;
        if (map1 != "") { sum += shadow(map1, Ps, "blur", blur, "samples", samples, "bias", bias); count += 1; }
        if (map2 != "") { sum += shadow(map2, Ps, "blur", blur, "samples", samples, "bias", bias); count += 1; }
        if (map3 != "") { sum += shadow(map3, Ps, "blur", blur, "samples", samples, "bias", bias); count += 1; }
        if (map4 != "") { sum += shadow(map4, Ps, "blur", blur, "samples", samples, "bias", bias); count += 1; }
        if (count > 0)
            atten *= 1 - sum / count;

        Cl = atten * intensity * lightcolor;
    }
}
```

The light is still lit from `from`; only its shadow is the average of the maps. With a few maps the penumbra shows steps, one per map, which the blur of each lookup smooths.

## Ray-traced soft shadows

`shadow("raytrace", Ps, "blur", angle, "samples", n)` traces `n` rays per shaded point inside a cone of half-angle `angle`, in radians, around the direction of the light, and averages what they hit. The objects that should cast shadows need `Attribute "visibility" "int transmission" [1]`. The tutorials [Raytraced shadows](/manual/tutorials/raytraced-shadows) and [Soft raytraced shadows](/manual/tutorials/soft-raytraced-shadows) build such a light step by step and show the noise and cost of the sample count.

## Area lights

`AreaLightSource` binds a light to real geometry: openRender samples points over the geometry and traces a shadow ray to each, so the umbra and penumbra follow from the light's actual shape and distance. This is the physically based choice, on all three camera hiders. See [Area lights](/manual/reference/area-lights) and its [Shadows](/manual/reference/area-lights#shadows) section.

## Compatibility

`shadow()` with `"blur"`, `"samples"`, `"bias"` and `"width"` is part of RISpec 3.2, and so is `AreaLightSource`. Looking up several maps in one `shadow()` call, with `"source"` and `"gapbias"`, was PhotoRealistic RenderMan's own; openRender does not have it.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-26" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-26" "RISpec 3.3 draft" >}}
