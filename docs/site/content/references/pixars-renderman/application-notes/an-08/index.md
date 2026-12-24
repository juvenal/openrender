---
title: "Application Note #8 — RenderMan Quick Reference"
weight: 8
sidebar: references
---

Every call of the RenderMan Interface that openRender declares in `ri.h`, with its RIB request, where it comes from and
how much of it openRender implements. The C prototypes are in `ri.h` itself; this table is for finding a call and
knowing whether to rely on it.

**Origin** says which document defines the call:

- **3.1**: RenderMan Interface Specification 3.1, and still in 3.2.
- **3.2**: added by the RenderMan Interface Specification 3.2.
- **Extension**: in neither specification. These are requests and functions that RIB files written for later
  renderers use; openRender accepts them in the form those files use.
- **openRender**: openRender's own, with no counterpart elsewhere.

**openRender** says what the call does here: **Yes** (as specified), **Partial** (with the limits given), **No** (an
error, or accepted with no effect), **C only** (no RIB form). Calls ending in `V` (`RiSurfaceV`, ...) are not listed
separately: each takes the same arguments as its plain form, with the parameter list as arrays.

## Session, frame and world

| Call | RIB | Origin | openRender |
|---|---|---|---|
| `RiBegin`, `RiEnd` | (none) | 3.1 | C only. `RiBegin(RI_NULL)` renders, `RiBegin("file.rib")` writes RIB (see [Application Note #4](/references/pixars-renderman/application-notes/an-04/)) |
| `RiContext`, `RiGetContext` | (none) | 3.2 | C only |
| `RiFrameBegin`, `RiFrameEnd` | `FrameBegin`, `FrameEnd` | 3.1 | Yes |
| `RiWorldBegin`, `RiWorldEnd` | `WorldBegin`, `WorldEnd` | 3.1 | Yes |
| `RiDeclare` | `Declare` | 3.1 | Yes. A declaration without a storage class is a vertex variable, where the specification says uniform (GitHub #264; see [Application Note #7](/references/pixars-renderman/application-notes/an-07/#the-default-storage-class)) |

## Camera and image

| Call | RIB | Origin | openRender |
|---|---|---|---|
| `RiFormat` | `Format` | 3.1 | Yes |
| `RiFrameAspectRatio` | `FrameAspectRatio` | 3.1 | Yes. When it does not match the `Format`, openRender reduces the width or the height of the image to match it |
| `RiScreenWindow` | `ScreenWindow` | 3.1 | Yes |
| `RiCropWindow` | `CropWindow` | 3.1 | Yes |
| `RiProjection` | `Projection` | 3.1 | Partial: `"perspective"` (with `"fov"`) and `"orthographic"` only. The default is orthographic |
| `RiClipping` | `Clipping` | 3.1 | Yes |
| `RiClippingPlane` | `ClippingPlane` | 3.2 | Partial: only the rays shaders trace are cut, each where it crosses the plane, whichever way the plane faces; what the camera sees is not clipped on any hider, raytrace included (GitHub #260) |
| `RiDepthOfField` | `DepthOfField` | 3.1 | Yes, with a perspective or an orthographic projection (not on the z-buffer hider) |
| `RiShutter` | `Shutter` | 3.1 | Yes |
| `RiPixelVariance` | `PixelVariance` | 3.1 | No: accepted and stored, no effect |
| `RiPixelSamples` | `PixelSamples` | 3.1 | Yes |
| `RiPixelFilter` | `PixelFilter` | 3.1 | Yes. Filters: box, triangle, catmull-rom, gaussian, sinc (the specification's five), and mitchell, blackman-harris, bessel, disk |
| `RiExposure` | `Exposure` | 3.1 | Yes |
| `RiImager` | `Imager` | 3.1 | Yes, before `WorldBegin` only (see [Imager shaders](/manual/reference/imager-shaders)) |
| `RiQuantize` | `Quantize` | 3.1 | Yes |
| `RiDisplay` | `Display` | 3.1 | Yes, with several displays per frame (see [Display drivers](/manual/reference/display-drivers)) |
| `RiDisplayChannel` | `DisplayChannel` | Extension | Yes; its `quantize` and `dither` parameters are not supported |
| `RiCustomDisplay` | (none) | Extension | C only: a display driven by functions of the program |
| `RiHider` | `Hider` | 3.1 | Yes: `"hidden"` (the reyes hider), `"reyes"`, `"zbuffer"`, `"raytrace"` and `"photon"` (see [Hiders](/manual/reference/hiders)); `"stochastic"` is a deprecated name for `"reyes"`; there is no `"paint"` hider |
| `RiIntegrator` | `Integrator` | openRender | Yes: `"classic"`, the default, is the only built-in integrator |
| `RiColorSamples` | `ColorSamples` | 3.1 | Partial: `Color` and `Opacity` take its number of values and its matrix converts them to RGB; everything else stays RGB |
| `RiRelativeDetail` | `RelativeDetail` | 3.1 | Partial: stored and readable from shaders, but it does not scale the detail that `DetailRange` compares (GitHub #263) |
| `RiOption` | `Option` | 3.1 | Yes (see [Options](/manual/reference/options) and [Application Note #9](/references/pixars-renderman/application-notes/an-09/)) |

## Attributes

| Call | RIB | Origin | openRender |
|---|---|---|---|
| `RiAttributeBegin`, `RiAttributeEnd` | `AttributeBegin`, `AttributeEnd` | 3.1 | Yes |
| `RiColor`, `RiOpacity` | `Color`, `Opacity` | 3.1 | Yes |
| `RiTextureCoordinates` | `TextureCoordinates` | 3.1 | Yes |
| `RiLightSource` | `LightSource` | 3.1 | Yes |
| `RiAreaLightSource` | `AreaLightSource` | 3.1 | Yes: the geometry in its block is the emitter (see [Area lights](/manual/reference/area-lights)) |
| `RiIlluminate` | `Illuminate` | 3.1 | Yes |
| `RiSurface`, `RiDisplacement`, `RiAtmosphere` | `Surface`, `Displacement`, `Atmosphere` | 3.1 | Yes |
| `RiPattern` | `Pattern` | Extension | Yes: a pattern shader under a handle, whose `output` parameters feed the `reference` parameters of a later `Surface`, `Displacement`, `Bxdf` or `Pattern`; not inside `ObjectBegin` (see [Patterns and connected parameters](/manual/reference/patterns)) |
| `RiBxdf` | `Bxdf` | Extension | Partial: the built-in materials `diffuse`, `plastic`, `conductor` and `dielectric`. Until an integrator that consumes closures is installed, an object governed by a `Bxdf` renders with the default surface, with one warning per name per frame (see [Closures, Bxdf and closuremode](/manual/reference/closures)) |
| `RiInterior`, `RiExterior` | `Interior`, `Exterior` | 3.1 | Yes, for the rays shaders trace (see [Interior and Exterior shaders](/manual/reference/interior-and-exterior-shaders)) |
| `RiShadingRate` | `ShadingRate` | 3.1 | Yes |
| `RiShadingInterpolation` | `ShadingInterpolation` | 3.1 | Yes, on every hider; on the raytrace hider it applies to what the camera sees, not to reflections |
| `RiMatte` | `Matte` | 3.1 | Yes |
| `RiBound` | `Bound` | 3.1 | No: accepted and stored, not used |
| `RiDetail`, `RiDetailRange` | `Detail`, `DetailRange` | 3.1 | Yes |
| `RiGeometricApproximation` | `GeometricApproximation` | 3.1 | Partial: `"flatness"` and the deviation types are ignored with a warning; openRender's `"motionfactor"` and `"focusfactor"` work |
| `RiGeometricRepresentation` | `GeometricRepresentation` | Extension | No: an error |
| `RiOrientation`, `RiReverseOrientation` | `Orientation`, `ReverseOrientation` | 3.1 | Yes. `"lh"` is taken as `"outside"` and `"rh"` as `"inside"` |
| `RiSides` | `Sides` | 3.1 | Yes |
| `RiAttribute` | `Attribute` | 3.1 | Yes (see [Attributes](/manual/reference/attributes)) |

## Transformations and coordinate systems

| Call | RIB | Origin | openRender |
|---|---|---|---|
| `RiIdentity`, `RiTransform`, `RiConcatTransform` | `Identity`, `Transform`, `ConcatTransform` | 3.1 | Yes |
| `RiTranslate`, `RiRotate`, `RiScale`, `RiSkew` | `Translate`, `Rotate`, `Scale`, `Skew` | 3.1 | Yes |
| `RiPerspective` | `Perspective` | 3.1 | Partial: in the current code any transformation given before it is lost, and the inverse transformation is not kept up to date (GitHub #259). Use `Projection "perspective"` |
| `RiDeformation` | `Deformation` | 3.1 | No: an error |
| `RiCoordinateSystem` | `CoordinateSystem` | 3.1 | Yes |
| `RiCoordSysTransform` | `CoordSysTransform` | 3.2 | Yes |
| `RiTransformPoints` | (none) | 3.1 | C only |
| `RiTransformBegin`, `RiTransformEnd` | `TransformBegin`, `TransformEnd` | 3.1 | Yes |

## Geometry

| Call | RIB | Origin | openRender |
|---|---|---|---|
| `RiPolygon`, `RiGeneralPolygon` | `Polygon`, `GeneralPolygon` | 3.1 | Yes |
| `RiPointsPolygons`, `RiPointsGeneralPolygons` | `PointsPolygons`, `PointsGeneralPolygons` | 3.1 | Yes |
| `RiBasis` | `Basis` | 3.1 | Yes |
| `RiPatch`, `RiPatchMesh` | `Patch`, `PatchMesh` | 3.1 | Yes |
| `RiNuPatch`, `RiTrimCurve` | `NuPatch`, `TrimCurve` | 3.1 | Yes (see [NURBS and trim curves](/manual/reference/nurbs-trim-curves)) |
| `RiSphere`, `RiCone`, `RiCylinder`, `RiHyperboloid`, `RiParaboloid`, `RiDisk`, `RiTorus` | same names | 3.1 | Yes |
| `RiPoints`, `RiCurves` | `Points`, `Curves` | 3.2 | Yes, on every hider; a curve with neither `"width"` nor `"constantwidth"` crashes the renderer (GitHub #258) |
| `RiSubdivisionMesh` | `SubdivisionMesh` | 3.2 | Yes: Catmull-Clark and Loop (see [Subdivision surfaces](/manual/reference/subdivision-surfaces)) |
| `RiHierarchicalSubdivisionMesh` | `HierarchicalSubdivisionMesh` | Extension | Yes |
| `RiBlobby` | `Blobby` | 3.2 | Yes (see [Blobbies](/manual/reference/blobby-implicit-surfaces)) |
| `RiProcedural` | `Procedural` | 3.1 | Yes: `"DelayedReadArchive"`, `"RunProgram"` and `"DynamicLoad"` in RIB, any function in C |
| `RiProcDelayedReadArchive`, `RiProcRunProgram`, `RiProcDynamicLoad`, `RiProcFree` | (the `Procedural` names) | 3.2 | Yes |
| `RiGeometry` | `Geometry` | 3.1 | Yes: `"implicit"` and `"dlo"` (openRender's), and any other name reads `<name>.rib` from the geometry search path, such as `"teapot"` |

## Solids, objects and motion

| Call | RIB | Origin | openRender |
|---|---|---|---|
| `RiSolidBegin`, `RiSolidEnd` | `SolidBegin`, `SolidEnd` | 3.1 | Yes (see [Solid CSG operations](/manual/reference/solid-csg-operations)) |
| `RiObjectBegin`, `RiObjectEnd`, `RiObjectInstance` | `ObjectBegin`, `ObjectEnd`, `ObjectInstance` | 3.1 | Yes |
| `RiMotionBegin`, `RiMotionEnd` | `MotionBegin`, `MotionEnd` | 3.1 | Partial: only the first and the last key are used, stretched to the shutter interval; keys in between are dropped |

## Textures and maps

| Call | RIB | Origin | openRender |
|---|---|---|---|
| `RiMakeTexture` | `MakeTexture` | 3.1 | Yes |
| `RiMakeBump` | `MakeBump` | 3.1 | Partial: makes an ordinary texture |
| `RiMakeLatLongEnvironment` | `MakeLatLongEnvironment` | 3.1 | Yes |
| `RiMakeCubeFaceEnvironment` | `MakeCubeFaceEnvironment` | 3.1 | Partial: the `fov` argument is ignored |
| `RiMakeShadow` | `MakeShadow` | 3.1 | Yes; a TIFF source whose name has no known image suffix, such as a depth file named `.z`, is recognised by its content |
| `RiMakeBrickMap` | `MakeBrickMap` | Extension | Yes (see [Baking 3D textures](/manual/reference/baking-3d-textures)) |

## Archives, resources and conditions

| Call | RIB | Origin | openRender |
|---|---|---|---|
| `RiArchiveRecord` | (comments) | 3.1 | Writes comments in RIB output; does nothing when rendering (see [Application Note #2](/references/pixars-renderman/application-notes/an-02/)) |
| `RiReadArchive` | `ReadArchive` | 3.2 | Yes; its parameter list is ignored, and the C callback sees only `#!` lines |
| `RiArchiveBegin`, `RiArchiveEnd` | `ArchiveBegin`, `ArchiveEnd` | Extension | Yes; parameter list ignored (see [RIB resources](/manual/reference/rib-resources)) |
| `RiResource`, `RiResourceBegin`, `RiResourceEnd` | `Resource`, `ResourceBegin`, `ResourceEnd` | Extension | Yes (see [RIB resources](/manual/reference/rib-resources)) |
| `RiIfBegin`, `RiElseIf`, `RiElse`, `RiIfEnd` | `IfBegin`, `ElseIf`, `Else`, `IfEnd` | Extension | Yes (see [Conditional RIB](/manual/reference/conditional-rib)) |

## Errors and filter functions

| Call | RIB | Origin | openRender |
|---|---|---|---|
| `RiErrorHandler` | `ErrorHandler` | 3.1 | Yes |
| `RiErrorIgnore`, `RiErrorPrint`, `RiErrorAbort` | (the handler names) | 3.1 | Yes |
| `RiBoxFilter`, `RiTriangleFilter`, `RiCatmullRomFilter`, `RiGaussianFilter`, `RiSincFilter` | (the filter names) | 3.1 | Yes |
| `RiMitchellFilter`, `RiBlackmanHarrisFilter`, `RiBesselFilter`, `RiDiskFilter` | (the filter names) | Extension | Yes |
| `RiGaussianStepFilter`, `RiBoxStepFilter`, `RiTriangleStepFilter`, `RiMitchellStepFilter`, `RiCatmullRomStepFilter` | (none) | Extension | C only: the step filters `filterstep()` uses |

## What is missing

Some requests found in RIB files written for later renderers have no openRender form at all, among them `Camera`
(named cameras), `System`, and the shader-layer requests (`Shader`, `ShaderLayer`, `ConnectShaderLayers`). openRender does not recognise
them: a RIB file that uses one gets a syntax error at that point. The specification's binary RIB encoding is not read either: openRender reads RIB as
text, plain or compressed with gzip.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-08" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-08" "RISpec 3.3 draft" >}}
