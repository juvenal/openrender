---
title: "Baking To Textures"
---

**Warning:** for now this technique works only with shaders compiled to `.rslo` (the default format). Under `.slo`, `bake3d()` and `texture3d()` ignore their channels and their named parameters, such as `"coordsystem"` and `"radiusscale"` ([#97](https://github.com/juvenal/openrender/issues/97)): `bake3d()` writes the points but not the shader's values, so the channels in the file hold undefined data, and `texture3d()` leaves its output variables unchanged.
{.warn}

3D baking can produce ordinary 2D textures: bake the result of a render into a point cloud, then render the point cloud back into an image. The object needs a valid s,t mapping.

1. Add a `bake3d()` call to the surface shader of each object to bake.
2. Render: this writes a point cloud.
3. Render the point cloud onto a full-screen polygon to make the texture. Optionally, convert the cloud to a brick map first, for larger blurs.

## Add baking to the shader

Starting from the shipped `mirror` shader, add a parameter that names the point cloud and a `bake3d()` call at the end:

```
surface mirror_bake(float Ka=1,Ks=1,Kr=1,roughness=.1,samples=1,blur=0; string texname="raytrace";
                    string pointcloudname = "") {
    ... /* body of mirror */
    point Pbake = point(s,t,0);
    bake3d(pointcloudname, "BakeCol", Pbake, normal(0), "coordsystem", "current", "BakeCol", Ci);
}
```

- `point(s,t,0)` stores the shading points in the space of the uv mapping, so the mapping can be unwrapped.
- `normal(0)` bakes the data as volume data, so no point faces away from the surface used to rebuild the texture.
- `"coordsystem", "current"` bakes with no transform, because the coordinate systems of the bake and of the read-back do not match.

## The baking RIB

Declare the channel before `WorldBegin`:

```
DisplayChannel "varying color BakeCol"
```

Give the objects to bake the shader and these attributes:

```
Surface "mirror_bake" "pointcloudname" "myobject.ptc"
Attribute "dice" "rasterorient" 0
Attribute "cull" "backfacing" 0
Attribute "cull" "hidden" 0
Attribute "dice" "binary" 1
ShadingRate 0.5
```

- `"dice" "rasterorient" 0` dices independently of the view, so the grids are more even.
- `"cull" "backfacing" 0` and `"cull" "hidden" 0` shade back-facing and hidden parts, so they are baked too.
- A smaller `ShadingRate` gives a denser point cloud without moving the camera.

{{< figs >}}
{{< fig src="images/bake2d_object.png" caption="The object being baked" >}}
{{< fig src="images/Bake2DPointCloud.png" caption="The baked point cloud in orender-wire: the points lie at (s,t,0)" >}}
{{< /figs >}}

## Make the texture

Render a flat polygon covering the whole view, with a shader that reads the point cloud back:

```
FrameBegin 1
Display "2DBake.tif" "file" "rgb"
Display "+2DBake.tif" "framebuffer" "rgba"
Format 1024 1024 1            # size of the texture
PixelSamples 2 2
PixelFilter "gaussian" 2 2
ShadingInterpolation "smooth"
Projection "orthographic"
WorldBegin
  Sides 2
  AttributeBegin
    Color [ 1 1 1 ]
    Surface "read2dbm" "pointcloudname" "myobject.ptc" "bluramt" 0.3
    Translate 0 0 0.02
    Polygon "P" [ -1 -1 0  1 -1 0  1 1 0  -1 1 0 ] "st" [ 0 0  1 0  1 1  0 1 ]
  AttributeEnd
WorldEnd
FrameEnd
```

```
surface read2dbm(string pointcloudname = ""; float bluramt = 0)
{
    point Pbake = point(s,t,0);
    texture3d(pointcloudname, Pbake, normal(0), "coordsystem", "current",
              "radiusscale", 1 + bluramt, "BakeCol", Ci);
    Oi = Os;
}
```

{{< figs >}}
{{< fig src="images/2DBake.png" caption="The texture made from the point cloud" >}}
{{< /figs >}}

Gaps where the renderer did not need to shade (for example at the poles of a NURBS sphere) close with a smaller shading rate and a little more blur.
