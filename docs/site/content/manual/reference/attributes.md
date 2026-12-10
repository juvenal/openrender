---
title: "Attributes"
---

openRender-specific attributes set with `Attribute`.

## Dicing

| Attribute | Default | Meaning |
|---|---|---|
| `"dice" "int numprobes[2]"` | 4 4 | u and v samples used to estimate the bound of a primitive piece (the estimate can be too small) |
| `"dice" "int minsplits"` | 0 | minimum number of splits before a surface enters the Reyes pipeline |
| `"dice" "float boundexpand"` | 0.5 | factor by which the sampled bound is expanded |
| `"dice" "int binary"` | 0 | 1: power-of-two edge counts on grid boundaries, which helps against patch cracks |
| `"dice" "int rasterorient"` | 1 | 1: measure a piece's size for dicing as its projected length on screen, in pixels; 0: measure it in three dimensions at the object's distance, so parts seen edge-on are not diced more coarsely than the rest (used when baking) |
| `"displacementbound" "float sphere"` | 0 | how far the displacement shader may move the surface, in the bound's coordinate system |
| `"displacementbound" "string coordinatesystem"` | none: camera space | the coordinate system of the bound |

`"dice" "minsubdivision"` and `"dice" "maxsubdivision"` are still accepted, but they are ignored with a warning.

## Culling

| Attribute | Default | Meaning |
|---|---|---|
| `"cull" "int hidden"` | 1 | 0: shade the parts of the object that are hidden behind other objects too |
| `"cull" "int backfacing"` | 1 | 0: shade the parts of the object that face away from the camera too |

Both are meant for baking, where every point of a surface must be shaded, not only the ones the camera sees:

```
Attribute "dice" "rasterorient" 0
Attribute "cull" "backfacing" 0
Attribute "cull" "hidden" 0
```

## Visibility

| Attribute | Default | Visible to |
|---|---|---|
| `"visibility" "int camera"` | 1 | camera rays and the scanline hiders |
| `"visibility" "int specular"` | 0 | `trace()` rays |
| `"visibility" "int diffuse"` | 0 | `indirectdiffuse()` and `occlusion()` rays |
| `"visibility" "int photon"` | 0 | photons (the object blocks and bounces them) |
| `"visibility" "int transmission"` | 0 | transmission rays (a traced `shadow()`, `transmission()`) |

## Hit modes

A hit mode decides how a ray hit is shaded: `"primitive"` uses the object's `Opacity` attribute, `"shader"` runs its surface shader.

| Attribute | Default |
|---|---|
| `"shade" "string transmissionhitmode"` | "primitive" |
| `"shade" "string diffusehitmode"` | "primitive" (`"shader"` is not supported) |
| `"shade" "string specularhitmode"` | "shader" |
| `"shade" "string camerahitmode"` | "shader" |

The camera hit mode is the exception: with `"primitive"` the shaders still run for every camera-visible object, and only the opacity they compute is replaced by the `Opacity` attribute. Setting `Opacity [1 1 1]` with it makes the object opaque, so the objects behind it can be culled. It applies to every camera hider and to points as well as surfaces.

An object made by a `Geometry "dlo"` plug-in always runs its shader when a reflection or another secondary ray hits it: `specularhitmode "primitive"` does not apply to it. Its `camerahitmode` and `transmissionhitmode` apply as for any other object.

## Ray tracing

| Attribute | Default | Meaning |
|---|---|---|
| `"trace" "int displacements"` | 1 | 1: displace the surface before ray tracing it |
| `"trace" "float bias"` | 0.01 | self-intersection bias for ray tracing and shadow-map lookups |
| `"trace" "int maxdiffusedepth"` | 1 | maximum diffuse photon bounces |
| `"trace" "int maxspeculardepth"` | 2 | maximum specular photon bounces |

Ray tracing a displaced surface is expensive: the ray tracer has to tessellate it finely enough that each piece is smaller than a ray's footprint, where an undisplaced surface only needs pieces that are flat enough. Turn `displacements` off on objects whose displacement makes no visible difference in reflections, refractions or shadows.

The one `bias` value serves every ray the object's shaders trace and their shadow-map lookups; there is no separate shadow bias. A `"bias"` parameter on a `trace()`, `transmission()`, `gather()`, `occlusion()` or `indirectdiffuse()` call overrides it for that call. `shadow()` is the exception: a traced call (`shadow("raytrace", ...)`) ignores its `"bias"` and uses this attribute, and the call's `"bias"` is the depth bias of a shadow-map lookup only.

## Irradiance cache

Used by `indirectdiffuse()` and `occlusion()`. A two-pass workflow writes the cache in the first pass and reads it in the second.

| Attribute | Default | Meaning |
|---|---|---|
| `"irradiance" "string handle"` | "" | cache file for the object |
| `"irradiance" "string filemode"` | "w" | how the file is used (see below) |
| `"irradiance" "float maxerror"` | 0.6 | cache quality; 0 computes a new sample for every point |
| `"irradiance" "float maxpixeldist"` | 20 | maximum radius of validity of a cache sample, roughly in pixels |

| `filemode` | Reads the file | Computes new samples | Writes the file |
|---|---|---|---|
| `"w"` | no | yes | yes |
| `"r"` | yes | yes | no |
| `"rw"` | yes | yes | yes |
| `"R"` | yes | no: only the samples in the file answer | no |
| anything else, `""` included | no | yes | no: the cache lives in memory for the frame |

The handle is an attribute, so different objects can use different cache files. Objects that name the same handle share one cache.

The two quality settings work differently. `maxerror` is adaptive: a sample's radius of validity follows the distance to the surrounding geometry, so samples crowd together near other surfaces and in corners. `maxpixeldist` caps that radius at about that many pixels everywhere, which adds samples evenly over the image. The `"maxerror"`, `"maxpixeldist"`, `"handle"` and `"filemode"` parameters of an `occlusion()` or `indirectdiffuse()` call override the attributes for that call.

## Photons

| Attribute | Default | Meaning |
|---|---|---|
| `"photon" "string globalmap"` | "" | global photon map written by the photon hider |
| `"photon" "string causticmap"` | "" | caustic photon map written by the photon hider |
| `"photon" "string shadingmodel"` | "matte" | photon scattering: `"matte"`, `"glass"` (index 1.5), `"water"` (index 1.33), `"chrome"`, `"dielectric"` (index from `"ior"` or `"iorrange"`), `"transparent"` (at present it ends a photon's path instead of letting it through); a refracting object must be closed, with its normals pointing out of it (see [Caustics](/manual/reference/global-illumination#caustics)) |
| `"photon" "float ior"` | 1.5 | index of refraction of the dielectric model, the same for every wavelength (sets both values of `"iorrange"`) |
| `"photon" "float[2] iorrange"` | 1.5 1.5 | index of refraction of the dielectric model at the red end, then the blue end, of the spectrum; with `Option "hider" "int samplespectrum" [1]` each photon refracts with its own wavelength's index (see [Dispersion](/manual/reference/global-illumination#dispersion)) |
| `"photon" "int estimator"` | 100 | photons used per irradiance estimate; more is smoother |
| `"photon" "int illuminatefront"` | 0 | 1: a photon that reaches the back of the object (the side its normal points away from) stops there |

Photons are stored only where they land on a `"matte"` surface. Every such hit goes into the object's global map. If the object also has a caustic map, a hit whose previous bounce was specular goes into it as well, and that photon's path ends there. `"chrome"` reflects photons, and `"glass"`, `"water"` and `"dielectric"` reflect or refract them; none of the four stores anything. An unknown model is an error and gives `"matte"`. `"translucent"` is accepted but does nothing yet.

The estimator trades noise for blur. More photons per estimate average over a wider area, which gives smoother but blurrier lighting; fewer give sharper but noisier lighting.

## Blobbies

| Attribute | Default | Meaning |
|---|---|---|
| `"blobby" "float tolerance"` | derived from the primitive | edge length of the lattice a blobby is polygonised on, in the primitive's object space |

When the tolerance is not set, the renderer derives a lattice size from the primitive's extent and from its smallest field. The mesh's distance from the true surface falls roughly with the square of the tolerance: halving it is a clear gain in accuracy and four times as many cells. Zero, a value larger than the whole primitive, or a value that would need more than 1500 cells across it is reported, and a usable size is taken instead. See [Blobbies](/manual/reference/blobby-implicit-surfaces).

## Trim curves

| Attribute | Default | Meaning |
|---|---|---|
| `"trimcurve" "string sense"` | "inside" | which side of a NURBS patch's trim loops is cut away: `"inside"` cuts away the region the loops enclose, `"outside"` keeps only that region |

Any other value is an error and leaves the sense unchanged. It is an attribute, so it applies to every `TrimCurve` in its scope. See [NURBS and trim curves](/manual/reference/nurbs-trim-curves).
