---
title: "The RenderMan Interface Specification in openRender"
linkTitle: "RISpec"
date: 2026-08-29
# The file keeps its path (tests/arealight/check_doc_paths.cmake reads it by path); its address is under Pixar's RenderMan.
url: /references/pixars-renderman/rispec/
aliases:
  - /references/renderman-rispec/
  - /references/renderman-specs/
  - /references/renderman-rsl/
---

openRender implements the **RenderMan Interface Specification, version 3.2.1** (Pixar, November 2005). This page goes through the
specification one section at a time: what each section is about, and what openRender does with it today. It then lists the
specification's advanced capabilities, the known gaps, the features that only version 3.1 had, and openRender's extensions.

Read it before you render a scene written for another RenderMan renderer: most scenes render as their authors intended, and the
few places where they would not are listed here.

## Advanced capabilities

The specification names eleven advanced capabilities and asks a renderer to describe itself in those terms. openRender has
**9 of the 11**.

| Capability | Status | In openRender |
|---|---|---|
| Solid Modeling | **Yes** | `SolidBegin`/`SolidEnd` with union, intersection and difference, nested to any depth, under every camera hider. Which primitives can be operands: [Solid modelling (CSG)](/manual/reference/solid-csg-operations). |
| Level of Detail | **Yes** | `Detail` and `DetailRange` pick a model by its size on screen and fade between models across the transition ranges. `RelativeDetail` is accepted but does not change the choice (see the gaps below). |
| Motion Blur | **Yes** | Moving transformations and moving vertices inside `MotionBegin`/`MotionEnd`, on the reyes and raytrace hiders. A rotating camera turns along an arc. Only the first and last key of a motion block are used. The zbuffer hider does not blur. |
| Depth of Field | **Yes** | `DepthOfField` on the reyes and raytrace hiders, which share one lens model. |
| Special Camera Projections | **No** | `Projection` takes `"perspective"` and `"orthographic"`. Any other name is an error and the projection does not change. |
| Displacements | **Yes** | `Displacement` shaders, with the `"displacementbound"` attribute. The ray tracer displaces too: see [Attributes](/manual/reference/attributes#ray-tracing). |
| Spectral Colors | **No** | `ColorSamples` sets how many values `Color` and `Opacity` take (another count is an error), and its matrix converts those values to RGB as the specification defines. Everything else is three-component RGB: colour primitive variables, shader parameters and all shading. |
| Volume Shading | **Yes** | `Atmosphere` acts on camera rays. `Interior` and `Exterior` act on the rays a surface shader traces, as 3.2.1 asks. See [Atmosphere](/manual/reference/atmosphere) and [Interior and Exterior shaders](/manual/reference/interior-and-exterior-shaders). |
| Ray Tracing | **Yes** | A `raytrace` hider, and `trace()`, `transmission()`, `gather()`, ray-traced `shadow()` and `environment()` under every hider. See [Raytracing in SL](/manual/reference/raytracing-in-sl). |
| Global Illumination | **Yes** | Photon maps, an irradiance cache, and point-based occlusion and colour bleeding. See [Global illumination](/manual/reference/global-illumination) and [Point based occlusion and color bleeding](/manual/reference/point-based-gi). |
| Area Light Sources | **Yes** | `AreaLightSource` makes the geometry of its attribute block the light's emitter: the light shader runs on sampled points of that geometry, on every camera hider and with both shader formats. See [Area lights](/manual/reference/area-lights). |

`ColorSamples` is the one to watch: a scene set up for spectral rendering renders in RGB, and only its `Color` and `Opacity` values are converted from its colour samples.

An area light emits from one side of its geometry, displacement is not applied to the emitter, points, curves and implicit
surfaces cannot emit, and only objects with `Attribute "visibility" "int transmission" [1]` cast its shadows. The older
`quadlight` and `spherelight` shaders are deprecated in favour of `AreaLightSource`.

## Part I: the RenderMan Interface

**Section 1, Introduction.** What a conforming renderer must always provide, and the list of advanced capabilities above.
openRender provides the graphics state, both standard projections, depth-based hiding, filtering, gamma, dithering and
quantization, RGB, alpha and depth output, the primitives and the shading language. Of the fifteen standard shaders it ships
fourteen: `bumpy` is missing (Appendix A).

**Section 2, Language binding.** The C binding (the header `ri.h`) and the byte stream (RIB). openRender declares every procedure
of the specification's procedure list in `ri.h`, and every type, `RtVector`, `RtNormal` and `RtHpoint` included. `orender` reads ASCII RIB, compressed with gzip or not. It does not read the binary encoding of RIB.

**Section 3, Relationship to the Shading Language.** How shaders and the interface meet: parameter lists, and declaring the type
of a token. Both `Declare` and inline declarations such as `"float Kd"` work.

**Section 4, Graphics state.** Options (the camera, the displays, the hider and others) and attributes (colour, shaders,
shading rate, sides, detail, transformations).

- Camera: `Format`, `FrameAspectRatio`, `ScreenWindow`, `CropWindow`, `Projection`, `Clipping`, `DepthOfField` and
  `Shutter` work. With no `Projection` statement the projection is orthographic, as the specification says.
  `ClippingPlane` is accepted but does not clip what the camera sees on any hider; it only shortens the rays that shaders
  trace (GitHub #260).
- Displays: `PixelSamples`, `PixelFilter`, `Exposure`, `Imager`, `Quantize` and `Display` work, and so do the arbitrary output
  variables of 3.2. `PixelVariance` is stored and has no effect. The drivers are listed in
  [Display drivers](/manual/reference/display-drivers), imager shaders in [Imager shaders](/manual/reference/imager-shaders).
- Hider: the standard `"hidden"` selects the reyes hider. The standard `"null"` hider is missing (see the gaps). openRender's
  own hiders are on [Hiders](/manual/reference/hiders).
- Attributes: colour, opacity, texture coordinates, light sources, surface, displacement and volume shaders, `ShadingRate`,
  `ShadingInterpolation`, `Matte`, `Bound`, `Detail`, `DetailRange`, `Orientation`, `ReverseOrientation` and `Sides` work.
  `ShadingRate` applies on every hider: the raytrace hider shades what the camera sees on the same grids reyes dices.
  `ShadingInterpolation "constant"` flattens micropolygons on the reyes and zbuffer hiders and the shaded grids of the
  raytrace hider.
- `GeometricApproximation`: the standard type `"flatness"` is ignored, with a warning. openRender has two types of its own,
  `"motionfactor"` and `"focusfactor"`.
- Transformations, named coordinate systems, `CoordSysTransform` and `TransformPoints` work.
- Implementation-specific options and attributes are openRender's: [Options](/manual/reference/options) and
  [Attributes](/manual/reference/attributes).

**Section 5, Geometric primitives.** Polygons, patches and patch meshes, NURBS with trim curves, subdivision meshes, quadrics,
points, curves, blobbies, procedural primitives, `Geometry`, solids and retained (instanced) geometry. All of them are there.

- `Geometry` takes two openRender types, `"implicit"` and `"dlo"` (plug-ins: [Plug-in ABI](/manual/reference/plugin-abi)).
  Any other name reads `<name>.rib` from the geometry search path; the distribution ships `teapot.rib` and a few other models.
- The three built-in procedurals, `DelayedReadArchive`, `RunProgram` and `DynamicLoad`, work.
- Primitive variables take all five storage classes: constant, uniform, varying, vertex and facevarying.
- The reference pages: [Subdivision surfaces](/manual/reference/subdivision-surfaces),
  [NURBS and trim curves](/manual/reference/nurbs-trim-curves), [Blobbies](/manual/reference/blobby-implicit-surfaces),
  [Solid modelling (CSG)](/manual/reference/solid-csg-operations).

The specification's table of blobby opcodes makes 4 subtract and 5 divide; Pixar's Application Note #31 gives them the other way
round. openRender follows the specification by default, and `Option "blobby" "string opcodeorder" ["appnote"]` swaps the two for
RIB written against the note: see [Options](/manual/reference/options#blobby-options).

**Section 6, Motion.** Moving transformations, vertices and attribute values given at several times. openRender blurs a motion
block between two positions: the first and last keys, extended in a straight line to shutter open and shutter close. Keys in
between are dropped without a warning, so a curved path becomes a straight one.

**Section 7, External resources.** Making textures, environment maps and shadow maps, error handling, and archive files.

- `MakeTexture`, `MakeLatLongEnvironment`, `MakeCubeFaceEnvironment` and `MakeShadow` work. The source image can be TIFF, PNG,
  OpenEXR or Radiance RGBE, and a texture lookup can also read such a file directly, without a baking step. `otexmake` does the
  same from the command line.
- `MakeCubeFaceEnvironment` ignores its field-of-view argument.
- `ErrorHandler` works, with the three standard handlers (ignore, print, abort).
- `ReadArchive` works. The specification defines no parameter for it: one given to it is ignored, with a warning.
  `ArchiveRecord` is written out when you generate RIB, and ignored when you
  render.

## Part II: the Shading Language

**Section 8, Introduction to the Shading Language,** **Section 9, Overview of the shading process** and **Section 10, Relationship
to the RenderMan Interface** explain the model: which shader runs where, and what it reads and writes. openRender compiles a shader
with `oshader` to bytecode (`.rslo`) for its interpreter, or with `oshader --jit` to LLVM bitcode (`.slo`) that runs as native
code. See [Installing / running openRender](/manual/reference/installing-and-running#compiling-shaders).

**Section 11, Types.** Floats, colours, points, vectors, normals, matrices, strings, arrays, and uniform and varying storage. All
are supported. Every colour space of the specification's table is recognised, spelled as the table spells it: `"rgb"`, `"hsv"`,
`"hsl"`, `"xyz"` or `"XYZ"`, and `"YIQ"`. openRender also takes `"yiq"`, `"cie"`, and 3.1's `"xyY"` (or `"xyy"`). A name it
does not know warns each time it is used and is taken as `"rgb"`.

**Section 12, Shader execution environment.** The global variables each kind of shader sees. Surface, light, volume, displacement
and imager shaders work. A transformation shader compiles, but nothing can bind it: it belonged to `Deformation`, which 3.2
removed.

**Section 13, Language constructs.** Expressions, `if`, `while`, `for`, `break` and `continue`, and the `illuminance`,
`illuminate` and `solar` blocks, including light categories in `illuminance`. All work.

**Section 14, Shaders and functions.** Shader and function definitions, output parameters, `extern` variables. All work.

**Section 15, Built-in functions.** The mathematical, geometric, colour, matrix, string, shading, texture and message-passing
functions. Almost all are there; [SL Functions](/manual/reference/sl-functions) lists them with openRender's additions. The
exceptions:

- `Dtime()`, named in Appendix I's list of new functions, does not exist (`oshader` reports the function as not found).
- The texture options `"sblur"` and `"tblur"` are rejected as unknown parameters; `"blur"`, `"width"`, `"swidth"`, `"twidth"`,
  `"filter"`, `"fill"` and `"samples"` work.
- `bump()` is a 3.1 function (see below).

**Section 16, Example shaders.** Short example shaders. openRender does not ship them as such; its own shader collection is in
`shaders/`.

## Appendices

**A, Standard shaders.** The fifteen shaders every renderer must provide. openRender ships `null`, `constant`, `matte`, `metal`,
`shinymetal`, `plastic`, `paintedplastic`, `ambientlight`, `distantlight`, `pointlight`, `spotlight`, `depthcue`, `fog` and
`background`. `bumpy` is missing; `dented` is a displacement shader that does the same kind of job.

**B, Shading Language syntax.** The grammar. `oshader` implements it.

**C, Language binding details.** The full `ri.h` and the RIB syntax, including its binary encoding. See Section 2: three types
and the binary encoding are missing.

**D, RIB conventions.** Structure comments (`##`) that describe a file to other programs, entity files, and renderer resource
files. openRender writes a structure header when it generates RIB. When it reads RIB it skips `##` lines as comments, and no
renderer resource file ships with it.

**E, Standard filters.** Box, triangle, Catmull-Rom, Gaussian and sinc. All are there, plus Mitchell, Blackman-Harris, Bessel and
disk.

**F, Standard basis matrices.** Bézier, B-spline, Catmull-Rom, Hermite and power. All are there, plus a linear basis.

**G, Quick reference** and **H, List of procedures.** Summaries of every call. Every procedure on the list is declared in `ri.h`.

**I, Differences between 3.2.1 and 3.1.** What changed. The additions are covered above; the removals are in "Features only 3.1
had" below.

**J, Pixar's copyright and trademark rights.** The terms under which a program may use the interface. RenderMan® is a registered
trademark of Pixar.

## Known gaps

What a 3.2.1 scene or shader can ask for that openRender does not do:

- **Binary RIB.** Only ASCII RIB is read (GitHub #476, spec 073).
- **`Hider "null"`.** It is reported as unavailable and the frame renders with the reyes hider (GitHub #553).
- **`GeometricApproximation "flatness"`.** Ignored, with a warning (GitHub #554).
- **Motion keys.** Only the first and last key of a motion block count (GitHub #555).
- **`RelativeDetail`.** Stored, and returned by `option("RelativeDetail")`, but it does not scale the level-of-detail choice
  (GitHub #263).
- **`Perspective`.** The transformations given before it are lost (GitHub #259); use `Projection "perspective"`.
- **Declarations without a storage class.** They get the `vertex` class instead of `uniform` (GitHub #264).
- **`Curves` without a width.** A curve with neither `"width"` nor `"constantwidth"` crashes the renderer (GitHub #258).
- **`"NDC"`, `"raster"` and `"screen"` in shaders.** They are the same as camera space (GitHub #253).
- **`cellnoise()` and `pnoise()` at negative coordinates.** Every negative cell of `cellnoise()` has the same value
  (GitHub #254), and `pnoise()` is periodic only where all coordinates are positive (GitHub #255).
- **`PixelVariance`.** Stored, no effect (GitHub #556).
- **`ColorSamples`.** Converts `Color`, `Opacity` and the colour parameters given to a `Bxdf`; the colours given to
  shaders and lights and the `Cs` and `Os` of a primitive are not converted (GitHub #557).
- **`MakeCubeFaceEnvironment`.** The field of view is ignored (GitHub #558).
- **`Dtime()`.** Missing from the shading language (GitHub #560).
- **`"sblur"` and `"tblur"`.** `shadow()` takes them; `texture()` and `environment()` refuse them as an unknown
  parameter (GitHub #561).
- **`"xyY"`.** A colour converted to xyY holds Z in its third channel, where Y belongs (GitHub #573).
- **`bumpy`.** The one missing standard shader (GitHub #232).

## Features only 3.1 had

Version 3.2 removed a few things that 3.1 described. openRender treats them this way:

- **Deformation and transformation shaders.** `Deformation` is reported as not supported and is ignored. A `transformation`
  shader compiles but cannot be bound. A deformation belongs in the modelling program; for moving vertices use a motion block, and
  for a shape change at render time use a displacement shader.
- **Bump maps and `bump()`.** `MakeBump` makes an ordinary texture. `bump()` is not usable: `oshader` accepts the six-argument
  form for `.rslo`, but the runtime has no such function, so the shader fails to load; `oshader --jit` rejects it. Use a
  displacement shader: it changes `N` the way `bump()` did, and moves `P` too if you want the silhouette to change.
- **The Painter's hider.** There is no `"paint"` hider. `Hider "paint"` is reported as unavailable and the reyes hider renders the
  frame.
- **Flatness.** 3.1 made it the approximation criterion and 3.2.1 still names it; openRender ignores it either way. The size of
  the pieces a surface is diced into is set by `ShadingRate` and by the [dicing attributes](/manual/reference/attributes#dicing)
  (GitHub #554).
- **Radiosity.** 3.1 called the capability Radiosity, 3.2 calls it Global Illumination. openRender has no radiosity solver; its
  global illumination is the photon maps, irradiance cache and point-based methods above.

## Extensions beyond the specification

Calls and settings that are not in 3.2.1. They are new statements or namespaced settings, so they do not clash with standard ones.
Some of them are in the RISpec 3.3 draft, which is marked on each.

- `IfBegin`/`ElseIf`/`Else`/`IfEnd` (in RISpec 3.3, not 3.2): [Conditional RIB](/manual/reference/conditional-rib)
- `Resource` (in RISpec 3.3, not 3.2): [RIB Resources](/manual/reference/rib-resources)
- `DisplayChannel`, `ArchiveBegin`/`ArchiveEnd`, `HierarchicalSubdivisionMesh` (in RISpec 3.3, not 3.2). `ArchiveBegin` takes
  PRMan's `__handleid` as the archive's name and warns for any other parameter. An archive with no name and the handle
  `ArchiveBegin` returns are not supported yet (GitHub #576).
- `MakeBrickMap` and the 3D texture functions (in RISpec 3.3, not 3.2): [Baking 3D Textures](/manual/reference/baking-3d-textures)
- `GeometricApproximation "motionfactor"` (in RISpec 3.3, not 3.2: named as an attribute `attribute()` can read)
- `GeometricApproximation "focusfactor"`
- user attributes and options (in RISpec 3.3, not 3.2): [User Attributes and Options](/manual/reference/user-attributes-and-options)
- the hiders `raytrace`, `zbuffer` and `photon`: [Hiders](/manual/reference/hiders)
- the `"implicit"` and `"dlo"` geometry types: [Plug-in ABI](/manual/reference/plugin-abi)
- `Integrator`, a statement that picks how a frame is rendered: openRender ships `"classic"`, the default, and `"direct"`
- `Attribute "trimcurve" "string sense"` (in RISpec 3.3, not 3.2), which inverts which side of a trim loop is kept: [Attributes](/manual/reference/attributes#trim-curves)
- `Attribute "blobby" "float tolerance"`: [Attributes](/manual/reference/attributes#blobbies)
- `Option "blobby" "string opcodeorder"`: [Options](/manual/reference/options#blobby-options)

Two calls that other renderers offer are not available. The RISpec 3.3 draft gives `occlusion()`, `indirectdiffuse()` and
`transmission()` a `"subset"` parameter that limits the rays to a group of objects; openRender has no groups. `trace()`,
`transmission()`, `environment("raytrace")` and a traced `shadow()` accept it and ignore it, `occlusion()` and
`indirectdiffuse()` warn that it is ignored, and `gather()` refuses it (GitHub #564). `GeometricRepresentation`, in
neither version of the specification, is reported as not supported (GitHub #565).

{{< pixar-original "/references/pixars-renderman/rispec-32" >}}
{{< pixar-original "/references/pixars-renderman/rispec-31" >}}
