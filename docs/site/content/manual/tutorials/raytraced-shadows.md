---
title: "Raytraced Shadows"
date: 2025-12-08
---

A shadow map needs a pass of its own to render the map before the image. A ray-traced shadow needs no extra pass: the light traces a ray from each shaded point towards itself and looks for something in the way. The cost is paid at every shaded point instead, so a well-made shadow map is usually the faster of the two.

## Which objects cast shadows

Only objects that are visible to transmission rays block them:

```
Attribute "visibility" "int transmission" [1]
```

The default is 0, so no object casts a ray-traced shadow until you turn this on for it.

How much light a blocking object lets through is set by `Attribute "shade" "string transmissionhitmode"`:

- `"primitive"` (the default): the object's opacity is the `Opacity` attribute. No shader runs.
- `"shader"`: the object's surface shader runs at the hit, and its `Oi` is the opacity. This is slower, but it is the only way for a per-vertex `Os`, or an opacity the shader computes, to reach the shadow. Lights do not run inside that shader, so only the opacity it computes matters.

## Tracing a shadow from a shader

Two calls trace shadow rays:

- `shadow()` with `"raytrace"` as the map name returns how much of the light is blocked at the point it is given: `1 - transmission`, so 0 where the light arrives, 1 where it is fully blocked, and in between behind a semi-transparent object (the float form is the mean of the colour channels). The ray runs from that point to the position of a light. A light calls it inside its `illuminate` or `solar` block, usually with `Ps`; a surface calls it inside `illuminance`, where it traces toward each light of the loop. A distant light's ray ends beyond the bounds of the scene. Outside any light the call has nothing to aim at: it returns 0 and warns once.
- `transmission(Psource, Pdest)` returns the colour of the light that gets from one point to the other.

The shipped `shadowdistant` light does the first: when its `shadowname` parameter is `"raytrace"`, it multiplies its light by `1 - shadow("raytrace", Ps)`.

A traced shadow's bias is the object's `Attribute "trace" "float bias"`: the `"bias"` parameter of a `shadow()` call is for shadow maps and a traced call ignores it. `"shadow"` as the map name is an older name for the traced form; it still traces, with a warning once per shader, so write `"raytrace"`. [SL functions](/manual/reference/sl-functions) lists every parameter, and [Raytraced shadows and reflections](/manual/reference/raytraced-shadows-and-reflections) the rules.

## An example

The first frame of the scene, `raytraced-shadows.rib`:

```
Format 400 300 1
Display "raytraced-shadow-opaque.tif" "file" "rgb"
Projection "perspective" "fov" 45
PixelSamples 2 2
PixelFilter "catmull-rom" 3 3
Translate 0 0 10
Rotate 80 1 0 0
Rotate 80 0 0 1
WorldBegin
  LightSource "shadowdistant" 1 "point from" [0 0 0] "point to" [0 0 1] "string shadowname" ["raytrace"] "float intensity" [0.6]
  LightSource "ambientlight" 2 "float intensity" [0.2]
  Surface "matte"
  Polygon "P" [-5 -5 1  5 -5 1  5 5 1  -5 5 1]
  Translate 0 0 -1
  Rotate 40 -1 -1 -1
  Scale 2 2 2
  Attribute "visibility" "int transmission" [1]
  Polygon "P" [-1 -1 0  1 -1 0  1 1 0  -1 1 0]
WorldEnd
```

The floor does not need `transmission`: nothing lies behind it. The square above it casts a solid shadow.

The second frame gives the square a different opacity at each corner and asks for its shader to run at shadow hits. Its last lines become:

```
Attribute "visibility" "int transmission" [1]
Attribute "shade" "string transmissionhitmode" ["shader"]
Polygon "P" [-1 -1 0  1 -1 0  1 1 0  -1 1 0] "Os" [1 0 0  0 1 0  1 1 0  0 0 1]
```

The `matte` shader sets `Oi` to the interpolated `Os`, so the shadow takes on the colours of the light that the square lets through. In the default `"primitive"` mode the per-vertex `Os` would be ignored and the shadow would be solid again.

{{< figs >}}
{{< fig src="images/scenes/raytraced-shadow-opaque.png" caption="An opaque square casts a ray-traced shadow from the shadowdistant light" >}}
{{< fig src="images/scenes/raytraced-shadow-opacity.png" caption="Per-vertex Os with transmissionhitmode set to shader colours the shadow" >}}
{{< /figs >}}

To soften the edge of the shadow, see [Soft Raytraced Shadows](/manual/tutorials/soft-raytraced-shadows).
