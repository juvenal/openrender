---
title: "Attributes"
---

openRender-specific attributes set with `Attribute`.

## Dicing

| Attribute | Default | Meaning |
|---|---|---|
| `"dice" "int numprobes[2]"` |  | u and v samples used to estimate the bound of a primitive piece (the estimate can be too small) |
| `"dice" "int minsplits"` |  | minimum number of splits before a surface enters the Reyes pipeline |
| `"dice" "float boundexpand"` | 0.5 | factor by which the sampled bound is expanded |
| `"dice" "int binary"` | 0 | 1: power-of-two edge counts on grid boundaries, which helps against patch cracks |
| `"displacementbound" "float sphere"` | 0 | how far the displacement shader may move the surface, in the bound's coordinate system |
| `"displacementbound" "string coordinatesystem"` |  | the coordinate system of the bound |

## Visibility

| Attribute | Default | Visible to |
|---|---|---|
| `"visibility" "int camera"` | 1 | camera rays and the scanline hiders |
| `"visibility" "int specular"` | 0 | `trace()` rays |
| `"visibility" "int diffuse"` | 0 | `indirectdiffuse()` and `occlusion()` rays |
| `"visibility" "int photon"` | 0 | photons (the object blocks and bounces them) |
| `"visibility" "int transmission"` | 0 | transmission rays (`shadow()`, `transmission()`) |

## Hit modes

A hit mode decides how a ray hit is shaded: `"primitive"` uses the object's `Opacity` attribute, `"shader"` runs its surface shader.

| Attribute | Default |
|---|---|
| `"shade" "string transmissionhitmode"` | "primitive" |
| `"shade" "string diffusehitmode"` | "primitive" (`"shader"` is not supported) |
| `"shade" "string specularhitmode"` | "shader" |
| `"shade" "string camerahitmode"` | "shader"; `"primitive"` treats the object as opaque |

## Ray tracing

| Attribute | Default | Meaning |
|---|---|---|
| `"trace" "int displacements"` |  | 1: displace the surface before ray tracing it |
| `"trace" "float bias"` | 0.01 | self-intersection bias for ray tracing and shadow-map lookups |
| `"trace" "int maxdiffusedepth"` | 1 | maximum diffuse photon bounces |
| `"trace" "int maxspeculardepth"` | 2 | maximum specular photon bounces |

## Irradiance cache

Used by `indirectdiffuse()` and `occlusion()`. A two-pass workflow writes the cache in the first pass and reads it in the second.

| Attribute | Default | Meaning |
|---|---|---|
| `"irradiance" "string handle"` | "" | cache file for the object |
| `"irradiance" "string filemode"` |  | `"r"` read, `"w"` write |
| `"irradiance" "float maxerror"` |  | cache quality; 0 computes a new sample for every point |
| `"irradiance" "float maxpixeldist"` | 20 | maximum radius of validity of a cache sample, roughly in pixels |

## Photons

| Attribute | Default | Meaning |
|---|---|---|
| `"photon" "string globalmap"` | "" | global photon map written by the photon hider |
| `"photon" "string causticmap"` | "" | caustic photon map written by the photon hider |
| `"photon" "string shadingmodel"` | "matte" | photon scattering: `"matte"`, `"glass"` (index 1.5), `"water"` (index 1.33), `"chrome"`, `"dielectric"` (index from `"ior"` or `"iorrange"`), `"transparent"` (at present it ends a photon's path instead of letting it through); a refracting object must be closed, with its normals pointing out of it (see [Caustics](/manual/reference/global-illumination#caustics)) |
| `"photon" "float ior"` | 1.5 | index of refraction of the dielectric model, the same for every wavelength (sets both values of `"iorrange"`) |
| `"photon" "float[2] iorrange"` | 1.5 1.5 | index of refraction of the dielectric model at the red end, then the blue end, of the spectrum; with `Option "hider" "int samplespectrum" [1]` each photon refracts with its own wavelength's index (see [Dispersion](/manual/reference/global-illumination#dispersion)) |
| `"photon" "int estimator"` | 100 | photons used per irradiance estimate; more is smoother |
