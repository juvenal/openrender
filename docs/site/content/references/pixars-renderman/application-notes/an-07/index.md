---
title: "Application Note #7 — Reserved RenderMan Parameter Names"
weight: 7
sidebar: references
---

A parameter name in a RenderMan call has to tell the renderer the type and the number of the values that follow it.
openRender keeps one table of declared names for the whole session: the names it declares itself, and the names a scene
adds with `Declare` (`RiDeclare` in C). A name in that table means the same thing wherever it appears, and that is
where clashes come from. This page lists the names openRender reserves and the conventions its shaders follow.

## How a name gets its type

In order:

1. **A type written in place** always wins: `"float frequency"`, `"varying color Cs"`, `"string texturename"`. Nothing
   is added to the table, and nothing can clash.
2. **A name in the declared table** takes the declared type.
3. **The parameters of a shader statement** (`Surface`, `Displacement`, `LightSource`, `AreaLightSource`, `Atmosphere`,
   `Interior`, `Exterior`) are not checked against the table when a RIB file is read; they are matched against the
   shader's own parameter list when the shader is bound.

An `Imager` statement is the exception to rule 3: its parameters must be declared or typed in place, or the imager is
not loaded, with a warning that says so. Write `Imager "background" "color bgcolor" [0.2 0.2 0.3]`, not
`"bgcolor" [...]`.

A name used nowhere in the table and given no type, on a primitive or an option, is an error:
`Parameter "<name>" is not declared`.

## Names openRender declares

### Standard variables

These are the variables of the RenderMan Interface. On a primitive they carry per-vertex, per-face or per-object data
to the shaders:

| Name | Declared as |
|---|---|
| `P`, `Ps` | vertex point |
| `Pw` | vertex homogeneous point (4 values) |
| `Pz` | vertex float |
| `N`, `Ng` | varying normal |
| `Np` | uniform normal |
| `dPdu`, `dPdv` | vertex vector |
| `Cs`, `Os` | varying color |
| `s`, `t`, `u`, `v`, `du`, `dv` | varying float |
| `st` | varying float[2] |
| `width` | varying float |
| `constantwidth` | constant float |
| `I`, `L`, `dPdtime` | varying vector |
| `E` | varying point |
| `Cl`, `Ol`, `Ci`, `Oi` | varying color |
| `alpha`, `time` | varying float |
| `ncomps`, `dtime` | uniform float |

### openRender's own names

The parameters of openRender's options and attributes, and of its display drivers, are declared too, so a scene can
write `Option "limits" "bucketsize" [32 32]` without a type:

```
samples imageio backend archive procedural texture shader display resource geometry
bucketsize metabuckets inheritattributes gridsize eyesplits texturememory brickmemory
numthreads threadstride geocachememory othreshold zthreshold radiancecache jitter
falsecolor emit samplespectrum depthfilter filter mode maxdepth endofframe filelog
progress enable directory sampler seed quantize dither gamma gain near far Software
compression NP Nl numprobes minsubdivision maxsubdivision minsplits boundexpand binary
rasterorient sphere displacement coordinatesystem tessellationtolerance displacements
bias maxdiffusedepth maxspeculardepth samplemotion handle filemode maxerror maxpixeldist
globalmap causticmap shadingmodel estimator illuminatefront ior iorrange transmission
camera specular diffuse photon diffusehitmode specularhitmode transmissionhitmode
camerahitmode shaderformat tolerance opcodeorder default name hidden backfacing sense
closuremode camerahits
```

Their types are those of the [options](/manual/reference/options) and [attributes](/manual/reference/attributes) that
use them. Some (`bucketsize`, `gridsize`, `texturememory`, `eyesplits`, `binary`, `sphere`, `coordinatesystem`,
`name`, `jitter`) are the names PhotoRealistic RenderMan used for the same purposes (see
[Application Note #9](/references/pixars-renderman/application-notes/an-09/)).

### What a clash does

- A primitive variable with one of these names, given without a type, takes the declared type. `"sphere"` on a polygon
  is a float, whatever the scene meant by it. Give your own variables a type in place, or a name that is not in the
  lists.
- Declaring one of these names again with a different size or as a string, `Declare "sphere" "color"` for example, is
  an error (`Variable "sphere" was previously defined differently`), and the old declaration stays. Only the storage
  class (constant, uniform, varying, vertex, facevarying) of a declared name can be changed.

### The default storage class

A declaration without a storage class, `Declare "foo" "float"` or `"float foo"` in place, makes a vertex variable in
openRender: one value per vertex of the primitive. The specification makes it uniform: one value per face (GitHub #264). The names
openRender declares for its options and attributes are declared that way, which does not matter for an option or an
attribute. For a primitive variable it does: a file that gives such a variable one value for a four-sided polygon is
refused with `Invalid number of items for the parameter "foo" (expecting 4, found 1)`. Write the class,
`"uniform float foo"` or `"varying float foo"`, and the file means the same thing in every renderer.

## Conventions for shader parameters

Shader parameters can have any name: they belong to the shader. The shaders openRender ships follow the conventions of
the RenderMan standard shaders, and a new shader is easier to use if it does too:

| Name | Type | Meaning | Shipped shaders that use it |
|---|---|---|---|
| `Ka`, `Kd`, `Ks` | float | ambient, diffuse and specular weights | `matte`, `plastic`, `metal`, `paintedplastic`, ... |
| `Kr` | float | reflection weight | `mirror`, `shinymetal`, `shinyplastic`, `glass` |
| `roughness` | float | size of the highlight | `plastic`, `metal`, `shinymetal`, ... |
| `specularcolor` | color | colour of the highlight | `plastic`, `paintedplastic`, ... |
| `texturename` | string | an image texture | `paintedplastic`, `emboss` |
| `intensity`, `lightcolor` | float, color | a light's strength and colour | every shipped light |
| `from`, `to` | point | a light's position and the point it aims at | `pointlight`, `distantlight`, `spotlight`, ... |
| `coneangle`, `conedeltaangle`, `beamdistribution` | float | a spotlight's cone, its soft edge and its falloff | `spotlight`, `shadowspot` |
| `mindistance`, `maxdistance`, `background` | float, float, color | the range and colour of a depth cue | `depthcue` |
| `distance`, `background` | float, color | the range and colour of fog | `fog` |

When openRender writes RIB from a C program, it knows the types of most of these names without a declaration (see
[Application Note #4](/references/pixars-renderman/application-notes/an-04/#parameter-types)).

## Reserved light parameters

Three parameter names have a meaning to the renderer when a light shader declares them:

| Parameter | Declared as | Effect |
|---|---|---|
| `__category` | `string` | the categories the light belongs to, separated by commas or spaces; an `illuminance` loop with a category argument visits only the matching lights |
| `__nondiffuse` | `output float` | `diffuse()` scales the light by 1 minus this value: 1 removes the light from diffuse shading |
| `__nonspecular` | `output float` | `specular()` and `phong()` scale the light by 1 minus this value |

A light can set the two `output` values per point, and a RIB statement can set them as parameters:
`LightSource "mylight" 3 "float __nonspecular" [1]`. Both are honoured for `.rslo` and `.slo` shaders and for area lights.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-07" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-07" "RISpec 3.3 draft" >}}
