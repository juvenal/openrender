---
title: "Point based occlusion and color bleeding"
---

Occlusion and colour bleeding can be computed from a point cloud instead of by ray tracing.

## Occlusion

1. Pass 1 bakes the micropolygon areas into a point cloud with `bake3d()`, in a channel named `_area`. `area(P, "dicing")` returns the micropolygon area.
2. Pass 2 calls `occlusion()` with `"pointbased", 1` and `"filename", "<cloud.ptc>"`. The first lookup builds a point hierarchy from the cloud.

`"maxsolidangle"` is the largest solid angle, in steradians, of an approximating disc: smaller is more accurate and slower. The default is 0.05.

```
surface bake_areas(string filename = "")
{
    normal Nn = normalize(N);
    float a = area(P, "dicing");
    bake3d(filename, "_area", P, Nn, "interpolate", 1, "_area", a);
    Ci = Cs * Os * (-normalize(I).Nn);
    Oi = Os;
}

surface ptocclude(string filename = ""; float maxsolidangle = 0.05)
{
    normal Ns = faceforward(normalize(N), I);
    float occ = occlusion(P, Ns, 0, "pointbased", 1, "filename", filename,
                          "maxsolidangle", maxsolidangle);
    Ci = (1 - occ) * Cs * Os;
    Oi = Os;
}
```

Declare the baked channel with `DisplayChannel "float _area"`. These attributes make the bake view-independent:

```
Attribute "cull" "hidden" 0        # bake hidden surfaces
Attribute "cull" "backfacing" 0    # bake back faces
Attribute "dice" "rasterorient" 0  # view-independent dicing
```

{{< figs >}}
{{< fig src="images/Pointbased_killeroo.png" caption="Point-based occlusion on the killeroo" >}}
{{< /figs >}}

## Colour bleeding

Bake both `_area` and `_radiosity` (the radiance, direct lighting included; declare it with `DisplayChannel "color _radiosity"`), then call `indirectdiffuse()` with `"pointbased", 1`, `"filename"` and `"maxsolidangle"`:

```
bake3d(bakefile, "_area,_radiosity", P, Nn, "interpolate", 1, "_area", a, "_radiosity", Ci);
...
indirectdiffuse(P, Ns, 0, "pointbased", 1, "filename", filename,
                "maxdist", maxdist, "maxsolidangle", maxsolidangle);
```

{{< figs >}}
{{< fig src="images/Cornell_bake.png" caption="Pass 1: direct lighting baked with _area and _radiosity" >}}
{{< fig src="images/Cornell_ptc.png" caption="The baked point cloud in orender-wire (the _radiosity channel)" >}}
{{< fig src="images/Cornell_pointbased.png" caption="Pass 2: indirect light from the point cloud" >}}
{{< /figs >}}
