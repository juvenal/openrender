---
title: "Raytraced shadows / reflections"
---

Pass `"raytrace"` as the map name to `environment()` to ray trace a reflection, or to `shadow()` to ray trace a shadow. `"samples"` sets the number of rays, and `"blur"` blurs the reflection or the shadow. The shipped `mirror` shader uses this.

```
/* mirror.sl */
Kr * environment(texname, R, "samples", samples, "blur", blur)
/* shadowpoint.sl */
vis = (1 - shadow("raytrace", Ps));
```

{{< figs >}}
{{< fig src="images/RaytraceReflections.png" caption="environment(\"raytrace\"): blur 0, 0.05 and 0.15" alt="Ray-traced reflections through environment(\"raytrace\") at blur 0, 0.05 and 0.15" >}}
{{< /figs >}}

## Where a traced `shadow()` goes

The ray runs from the argument point `P` to the position of a light, and the call answers how much of the light the objects in between block:
`1 - transmission` for each colour channel, and the mean of the channels for the float form. A semi-transparent object blocks part of the light.
Any shader type may make the call; where it traces depends on where the light is known.

| Where the call is made | The ray ends at |
|---|---|
| In a light shader, inside `illuminate` or `solar` | the light's position, `Ps - L` (beyond the bounds of the scene for `solar`) |
| In a surface shader, inside `illuminance` | the light's position, `Ps + L`, once for each light of the loop: a point or spot light's position, a point beyond the bounds of the scene for a distant light, the point sampled on the emitter for a [bound area light](/manual/reference/area-lights) |
| In an `Interior`, `Exterior` or `Atmosphere` shader, inside `illuminance` | as in a surface (`illuminance` in a volume shader is an openRender extension of RISpec 3.2) |
| Anywhere else (a surface outside `illuminance`, after it, or with no lights; a light outside its block) | nowhere: the call answers 0 (not shadowed), builds no ray and warns once; `oshader` warns when it can see such a call |

The origin is always `P`, the argument: a point offset along the normal moves the origin and not the end of the ray. With four points
the origin is their centroid.

## What blocks the ray

Only objects with `Attribute "visibility" "int transmission" [1]` are seen by the ray. How much one blocks is set by its
`Attribute "shade" "string transmissionhitmode"`: `"primitive"` (the default) takes its `Opacity`, `"shader"` runs its surface shader and takes
the `Oi` it computes. `Attribute "trace" "float bias"` is the bias of the ray; a `"bias"` given in the call is ignored (it applies to shadow maps
only). The ray is limited by `Option "trace" "maxdepth"`: a call made at the maximum ray depth traces nothing and answers 0. The `"maxdist"`
parameter of the call shortens the ray, and a ray that starts at a surface meets the volume shaders of the surface it leaves (see
[Interior and Exterior shaders](/manual/reference/interior-and-exterior-shaders)).

The name `"shadow"` was a second name of the traced form and is deprecated: it still traces, and warns once per shader, naming `"raytrace"`.
`environment("reflection", R)` is the older name of `environment("raytrace", R)`.
