---
title: "Raytraced Shadows and Reflections"
date: 2025-12-10
---

# Raytraced Shadows and Reflections

A shader traces a shadow with `shadow("raytrace", P)` and a reflection with `trace()` or `environment("raytrace", R)`. This page
is about the shadow: where the ray goes, what it returns and what blocks it. The call and its parameters are in
[SL functions](../sl-functions/#shadow); the tutorials show it at work ([Raytraced shadows](../../tutorials/raytraced-shadows/),
[Soft raytraced shadows](../../tutorials/soft-raytraced-shadows/)).

## What a traced `shadow()` is

The ray runs from the argument point `P` to the position of a light, and the call answers how much of the light the objects in between block:
`1 - transmission` for each colour channel, and the mean of the channels for the float form. A semi-transparent occluder blocks part of the light.
The call may be made from any shader type; where it traces depends on where the light is known.

| Where the call is made | The ray ends at |
|---|---|
| In a light shader, inside `illuminate` or `solar` | the light's position, `Ps - L` (beyond the world bound for `solar`) |
| In a surface shader, inside `illuminance` | the light's position, `Ps + L`, once for each light of the loop: for a point or spot light its position, for a distant light a point beyond the world bound, for a [bound area light](../area-lights/) the point sampled on the emitter for that pass |
| In an `Interior`, `Exterior` or `Atmosphere` shader, inside `illuminance` | as in a surface (`illuminance` in a volume shader is an openRender extension of RISpec 3.2) |
| Anywhere else (a surface outside `illuminance`, after it, or a surface with no lights; a light outside its block) | nowhere: the call answers 0 (not shadowed), builds no ray and warns once |

The origin is always `P`, the argument: a point offset along the normal moves the origin and not the end of the ray. With four points
the origin is their centroid.

## What blocks the ray

Only objects with `Attribute "visibility" "int transmission" [1]` are seen by the ray, and their `"string transmission"` decides how
much they block: `"opaque"` blocks all of it, `"Os"` uses the surface's opacity, `"shader"` runs the surface shader to find its opacity, and `"transparent"`
(the default) lets the ray through. `Attribute "trace" "bias"` is the bias of the ray; a `"bias"` given in the call is ignored (it applies to
shadow maps only). The ray is limited by `Option "trace" "maxdepth"`: a call made at the maximum ray depth traces nothing and answers 0.

A ray that starts at a surface also meets the volume shaders of the surface it leaves ([Interior and Exterior shading](../solid-csg-operations/#interior--exterior-shading)),
and the `"maxdist"` parameter of the call shortens it.

## Reflections

`trace()` and `environment("raytrace", R)` trace a reflection ray from the shaded point; `environment("reflection", R)` is the older name of the
same traced lookup. They are not changed by anything above. The name `"shadow"` was the former second name of the traced `shadow()`
and is deprecated: it still traces and warns once per shader, naming `"raytrace"`.
