---
title: "Raytraced Shadows"
date: 2025-12-08
---

# Raytraced Shadows

In general, shadow mapped shadows are faster if generated correctly. The disadvantage of creating shadows with shadow mapping is the need for a separate shadow map generation.

To make sure an object casts shadows, you need to set the visibility attribute:

```
Attribute "visibility" "transmission" "opaque|Os|shader|transparent"
```

The default value of this attribute is `transparent`. This means by default no object will cast any shadows. opaque means the object will cast a completely opaque shadow. Os means the shadow opacity will be determined from the opacity attribute and finally, shader means the surface shader will be executed to find the shadow opacity. Notice that shader is naturally slower than the other alternatives that don't require shader execution.

In order to compute the amount of visibility between two points, you may use the transmission function, which returns the visibility between two points.

You can also use the shadow function with "raytrace" as the shadow map name to figure out the visibility of the query point using raytracing. The ray runs from the point you give to the position of a light, and the call answers `1 - transmission`: 0 where the light arrives, 1 where it is fully blocked, and in between where an occluder is semi-transparent (the float form is the mean of the colour channels). A light calls it inside its `illuminate` or `solar` block; a surface calls it inside `illuminance`, where it traces toward each light of the loop. A distant light's ray ends beyond the bounds of the scene. Outside any light the call has no end point: it answers 0 and warns once. See [SL functions](../../reference/sl-functions/#shadow) for the parameters and [Raytraced shadows and reflections](../../reference/raytraced-shadows-and-reflections/) for the rules.

The bias of a traced shadow comes from `Attribute "trace" "bias"`; the `"bias"` parameter of the `shadow()` call applies to shadow maps only and is ignored on a traced call. The name `"shadow"`, which used to be a second name for the traced form, is deprecated: it still traces and warns once per shader, so use `"raytrace"`.

The following RIB file demonstrates the raytraced shadows using the shadowdistant light source:

```
Display "shadow.tif" "framebuffer" "rgb"
Projection "perspective" "fov" 45
PixelSamples 2 2
PixelFilter "catmull-rom" 3 3
Translate 0 0 10
Rotate 80 1 0 0
Rotate 80 0 0 1
WorldBegin
LightSource "shadowdistant" 1 "from" [0 0 0] "to" [0 0 1] "shadowname" "raytrace" "intensity" 0.6
LightSource "ambientlight" 2 "intensity" 0.2
Surface "matte"
Polygon "P" [-5 -5 1 5 -5 1 5 5 1 -5 5 1]
Translate 0 0 -1
Rotate 40 -1 -1 -1
Scale 2 2 2
Attribute "visibility" "transmission" "opaque"
Polygon "P" [-1 -1 0 1 -1 0 1 1 0 -1 1 0]
WorldEnd
```

It generates the following image:

![Raytraced shadow example showing a polygon casting shadow using shadowdistant light source with 'raytrace' shadow name](/openrender/static/images/Shadow1.jpg)

Notice that shadowdistant uses the shadow call with "raytrace" as the shadow name. If you change:

```
Attribute "visibility" "transmission" "opaque"
Polygon "P" [-1 -1 0 1 -1 0 1 1 0 -1 1 0]
```

to

```
Attribute "visibility" "transmission" "shader"
Polygon "P" [-1 -1 0 1 -1 0 1 1 0 -1 1 0] "Os" [1 0 0 0 1 0 1 1 0 0 0 1]
```

You should get the following picture:

![Raytraced shadow example with shader-based transmission showing transparency effects](/openrender/static/images/Shadow2.jpg)