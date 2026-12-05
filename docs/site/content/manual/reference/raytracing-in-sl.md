---
title: "Raytracing in SL"
date: 2025-12-10
---

# Raytracing in SL

The shading language has four calls that trace rays from the shaded point: `trace()` (a reflection or refraction ray, returns a colour),
`transmission()` (the transmission between two points), `visibility()` (a yes or no between two points) and `shadow("raytrace", ...)`
(the occlusion between a point and a light). `gather()`, `occlusion()` and `indirectdiffuse()` sample directions. A shader of any type may
call them; they only trace when the call makes sense where it is made.

## `shadow("raytrace", P)` from every shader type

A traced `shadow()` has to know where the light is. The ray therefore runs

- in a light, inside `illuminate` or `solar`, from `P` to the light's position (`Ps - L`);
- in a surface or volume shader, inside `illuminance`, from `P` to the position of each light of the loop (`Ps + L`; beyond the world bound for a
  distant light, at the sampled point of a [bound area light](../area-lights/));
- nowhere in any other place, where the call answers 0, builds no ray and warns once. `oshader` warns when it sees such a call.

```
surface lit(float Kd = 1)
{
    normal Nf = faceforward(normalize(N), I);
    color C = 0;
    illuminance(P, Nf, PI / 2) {
        C += Cl * (Nf . normalize(L)) * (1 - shadow("raytrace", P));
    }
    Ci = Cs * Kd * C;
    Oi = Os;
}
```

The call, its result (`1 - transmission`, the mean of the channels for the float form) and its parameters are in
[SL functions](../sl-functions/#shadow); what a ray hits is in [Raytraced shadows and reflections](../raytraced-shadows-and-reflections/).
`Attribute "trace" "bias"` is the bias of a traced call, and the `"bias"` parameter of the call applies to shadow maps only. A call made at the
maximum ray depth (`Option "trace" "maxdepth"`) traces nothing and answers 0.
