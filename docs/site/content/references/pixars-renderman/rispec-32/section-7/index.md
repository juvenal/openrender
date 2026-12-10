---
title: "Section 7 - External Resources"
draft: true
sidebar: references
weight: 7
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

**[Texture Map Utilities](#Texture.map) \| [Errors](#Errors) \| [Archive Files](#Archive)**

### <span id="Texture.map">7.1 Texture Map Utilities</span>

The format of the various texture map files is implementation dependent. However, there are standard utilities that convert image files into texture map files.

During two-dimensional texture access, texture coordinates (*s, t*) are mapped onto the texture such that *s=0* maps to *xmin, s=1* maps to *xmax+1, t=0* maps to *ymin*, and *t=1* maps to *ymax+1*. To be precise, all accesses to the half-open interval \[0,1) in *s* and *t* will lie within the picture data.

A *wrapmode* describes how the texture is accessed if the texture coordinates are outside the unit square (less than zero, or greater than or equal to one). The *swrap* and *twrap* strings specify the wrapping behavior of the *s* and *t* coordinates. The standard wrapping behavior for *s* and *t*, "black", is to return the value zero for all accesses outside the unit square. (Thus an RGBa texture will be transparent black, zero on all four channels.) The keyword "periodic" indicates that values of *s* (or *t*) outside \[0,1) will be mapped into \[0,1) by subtracting the largest integer less than or equal to the coordinate (the “floor” of the coordinate). This will wrap the value 1 back to 0, the value 1.25 to 0.25, and the value -0.1 to 0.9. The result will be to repeat the texture as a tile that fills texture space in the s (or t) direction. The keyword "clamp" indicates that values of *s* (or *t*) outside \[0,1) will be mapped into \[0,1) by clamping them at their minimum and maximum values. All values below zero will be clamped to zero and all values greater than or equal to one will be clamped to a value slightly less than one (at the last texture pixel).

Textures are often prefiltered so that subsequent antialiasing calculations can be done more quickly at run-time. This is controlled by giving a *filterfunc*, which is the same as the *filterfunc* used in **RiPixelFilter**, and an *swidth* and *twidth*.

#### 7.1.1 Making texture maps

Surface textures are used to modify the properties of a surface, such as color and opacity. A surface texture is accessed using the surface texture coordinates (see the section on [Texture coordinates](../section-4/#Texture.coordinates)) or any other two-dimensional coordinates computed by a user-defined shader. A surface texture consists of one or more *channels*. A single channel or a group of *n* channels (usually an RGB color) can be accessed using the *texture* function of the Shading Language. The *texture* function requires the name of a *texture file* containing the texture.

------------------------------------------------------------------------

\
**<span id="RiMakeTexture">RiMakeTexture</span>** ( char \*picturename, char \*texturename, **RtToken** swrap, **RtToken** twrap,\
        **RtFilterFunc** filterfunc, **RtFloat** swidth, **RtFloat** twidth, *...parameterlist...*)

Convert an image in a standard picture file whose name is *picturename* into a texture file whose name is *texturename*. All channels of the picture file will be converted (in order) to texture *channels*. The storage format of the texture file and the precision of stored texture channels are implementation-dependent.

The picture file used as input is not changed or otherwise affected by **RiMakeTexture**.

\
RIB BINDING\
    **MakeTexture** picturename texturename swrap twrap filter swidth twidth *...parameterlist...*\

The *filter* parameter should be one of "box", "triangle", "catmull-rom", "b-spline", "gaussian" and "sinc". These correspond to the predefined filter functions described in **RiPixelFilter**.

\
EXAMPLE\
    **RiMakeTexture**("globe.pic", "globe.tx", "periodic", "clamp",\
        **RiGaussianFilter**, 2.0, 2.0, RI_NULL);\
\
SEE ALSO\
    **[RiTextureCoordinates](../section-4/#RiTextureCoordinates)**, *[texture](../section-15/#texture)()* in the Shading Language\

------------------------------------------------------------------------

#### 7.1.2 Making environment maps

Environment maps are images representing the color of an environment in a particular direction. An environment map is accessed using a direction vector; this vector is often the direction of a mirror reflection and hence environment maps are often referred to as reflection maps. However, any direction can be computed by a user-defined shader. An environment map image consists of one or more *channels*. A single channel or a group of *n* channels (usually an RGB color) can be accessed using the *environment* function in the Shading Language. Environment maps can be input in two formats. The first is as a single latitude-longitude image. Environment maps in this form are fairly easy to create using a paint system. The second format is a set of six cube face projections. Environment maps in this form are naturally created by the rendering program.

------------------------------------------------------------------------

\
**<span id="RiMakeLatLongEnvironment">RiMakeLatLongEnvironment</span>** ( char \*picturename, char \*texturename,\
        **RtFilterFunc** filterfunc, **RtFloat** swidth, **RtFloat** twidth, *...parameterlist...*)

Convert an image in a standard picture file representing a latitude-longitude map whose name is *picturename* into an environment map whose name is *texturename*. The storage format of the texture file and the precision of stored texture channels are implementation-dependent.

This image has longitude equal to 0 degrees at the left, and 360 degrees at the right. The latitude at the bottom is -90 degrees and at the top is 90 degrees. The bottom of the picture is at the south pole and the top the north pole. The direction in space corresponding to each of the points on the image is given by:

<img src="90.gif" />

Notice that latitude-longitude environment maps are sensitive to the handedness of the coordinate system in which they will be accessed. Environment maps which are intended to be accessed in a right-handed coordinate system will, if displayed, appear as a mirror image of those intended to be accessed in a left-handed coordinate system.

\
RIB BINDING\
    **MakeLatLongEnvironment** picturename texturename filter swidth twidth *...parameterlist...*\

The *filter* parameter should be one of "box", "triangle", "catmull-rom", "b-spline", "gaussian" and "sinc". These correspond to the predefined filter functions described with **RiPixelFilter**.

\
EXAMPLE\
    **MakeLatLongEnvironment** "long.pic" "long.tx" "catmull-rom" 3 3\
\
SEE ALSO\
    **[RiMakeCubeFaceEnvironment](#RiMakeCubeFaceEnvironment)**, *[environment](../section-15/#environment)()* in the Shading Language

------------------------------------------------------------------------

\
**<span id="RiMakeCubeFaceEnvironment">RiMakeCubeFaceEnvironment</span>** ( char \*px, char \*nx, char \*py, char \*ny, char \*pz, char \*nz,\
        char \*texturename, **RtFloat** fov, **RtFilterFunc** filterfunc,\
        **RtFloat** swidth, **RtFloat** twidth, *...parameterlist...*)

Convert six images in standard picture files representing six viewing directions into an environment map whose name is *texturename*. The image *pz* (*nz*) is the image as viewed in the positive (negative) *z* direction. The remaining images are those viewed along the positive and negative *x* and *y* directions. The storage format of the texture file and the precision of stored texture channels are implementation-dependent.

Each image is normally produced by a rendering program by placing the eye at the center of the environment (usually the origin) and generating a picture in each of the six directions. These pictures are the projection of the environment onto a set of cube faces. Each face is usually assumed to be unit distance from the eye point. Cube face environment maps should be generated with the following orientations:

| Image | Forward Axis | Up Axis | Right Axis |
|-------|--------------|---------|------------|
| px    | +X           | +Y      | -Z         |
| nx    | -X           | +Y      | +Z         |
| px    | +Y           | -Z      | +X         |
| nx    | -Y           | +Z      | +X         |
| px    | +Z           | +Y      | +X         |
| nx    | -Z           | +Y      | -X         |

Notice that cube face environment maps are sensitive to the handedness of the coordinate system in which they will be accessed. Environment maps which are intended to be accessed in a right-handed coordinate system will, if displayed, appear as a mirror image of those intended to be accessed in a left-handed coordinate system.

The *fov* is the full horizontal field of view used to generate these images. A value of 90 degrees will cause the cube face edges to meet exactly. Using a slightly larger value will cause the cube faces to intersect. Having a slight overlap helps remove artifacts along the seams where the different pictures are joined.

\
RIB BINDING\
    **MakeCubeFaceEnvironment** px nx py ny pz nz texturename fov filter swidth twidth\
    *...parameterlist...*\

The *filter* parameter should be one of "box", "triangle", "catmull-rom", "b-spline", "gaussian" and "sinc". These correspond to the predefined filter functions described with **RiPixelFilter**.

\
EXAMPLE\
    **RiMakeCubeFaceEnvironment**("foo.x", "foo.nx", "foo.y", "foo.ny",\
        "foo.z", "foo.nz", "foo.env", 95.0,\
        **RiTriangleFilter**, 2.0, 2.0, RI_NULL);\
\
SEE ALSO\
    **[RiMakeLatLongEnvironment](#RiMakeLatLongEnvironment)**, *[environment](../section-15/#environment)()* in the Shading Language

------------------------------------------------------------------------

#### 7.1.3 Making shadow maps

Shadow maps are depth buffer images from a particular view. They are generally used in light source shaders to cast shadows onto objects. A shadow map is accessed by point in the camera coordinate system corresponding to that view. This point must be computed in the shader. A shadow map texture can be accessed using the *shadow* function of the Shading Language. The *shadow* function requires the name of a *texture file* containing the texture.

------------------------------------------------------------------------

\
**<span id="RiMakeShadow">RiMakeShadow</span>** ( char \*picturename, char \*texturename, *...parameterlist...*)

Create a depth image file named *picturename* into a shadow map whose name is *texturename*. The storage format of the shadow map texture file and the precision of stored texture channels are implementation-dependent.

\
RIB BINDING\
    **MakeShadow** picturename texturename *...parameterlist...*\
\
EXAMPLE\
    **MakeShadow** "shadow.pic" "shadow.tex"\
\
SEE ALSO\
    *[shadow](../section-15/#shadow)()* in the Shading Language

------------------------------------------------------------------------

### <span id="Errors">7.2 Errors</span>

RenderMan Interface procedures do not return error status codes. Instead, the user may specify an error handling routine that will be called whenever an error is encountered.

------------------------------------------------------------------------

\
**<span id="RiErrorHandler">RiErrorHandler</span>** ( **RtErrorHandler** handler )

This procedure sets the error handling procedure invoked by the renderer when an error is detected. Error handling procedures have the following form:

\
    **RtVoid** handler ( **RtInt** code, **RtInt** severity, char \*message )

*code* indicates the type of error, and *severity* indicates how serious the error is. Values for *code* and severity are defined in "ri.h". The *message* is a character string containing an error message formatted by the renderer which can be printed or displayed, as the handler desires.

The following standard error handlers are defined:

\
    **RtVoid RiErrorIgnore**;\
    **RtVoid RiErrorPrint**;\
    **RtVoid RiErrorAbort**;\
    **RtInt RiLastError**;

If **RiErrorIgnore** is specified, all errors are ignored and no diagnostic messages are generated. If **RiErrorPrint** is specified, a diagnostic message is generated for each error. The rendering system will attempt to ignore the erroneous information and continue rendering. If **RiErrorAbort** is specified, the first error will cause a diagnostic message to be generated and the rendering system will immediately terminate. Each of the standard error handlers saves the last error code in the global variable **RiLastError**. This procedure can be called outside an **RiBegin**-**RiEnd** block.

\
RIB BINDING\
    **ErrorHandler** "ignore"\
    **ErrorHandler** "print"\
    **ErrorHandler** "abort"

If "ignore", "print", or "abort" is specified, the equivalent predefined error handling procedure will be invoked in the RIB server. Notice that the RIB parser process may detect RIB stream syntax errors which make it impossible to correctly parse a request. In this case, the error procedure will be invoked and the parser will do its best to resynchronize the input stream by scanning for the next recognizable token.

\
EXAMPLE\
    **ErrorHandler** "ignore"

------------------------------------------------------------------------

### <span id="Archive">7.3 Archive Files</span>

One important use of the RIB protocol is to store a scene description in an archive file for rendering at a later time or in a remote location from the modeling application. [Appendix D, RenderMan Interface Bytestream Conventions](../appendix-d/), outlines a structuring conventions to make these archives as portable and useful as possible.

------------------------------------------------------------------------

\
**<span id="RiArchiveRecord">RiArchiveRecord</span>** ( **RtToken** type, char \*format \[, arg ...\] )

This call writes a user data record (data which is outside the scope of the requests described in the rest of Part I of this document) into a RIB archive file or stream. *type* is one of "comment", or "structure", or "verbatim". "comment" begins the user data record with a RIB comment marker and terminates it with a newline. "structure" begins the user data record with a RIB structuring convention preface and terminates it with a newline. "verbatim" just outputs the data as-is, with no leading comment character and no trailing newline. The user data record itself is supplied as a `printf()` format string with optional arguments. It is an error to embed newline characters in the format or any of its string arguments.

------------------------------------------------------------------------

\
**<span id="RiReadArchive">RiReadArchive</span>** ( **RtToken** name, RtVoid (\*callback)(**RtToken**,char\*,...), *...parameterlist...*)

This function will read the named file. Each RIB command in the archive will be parsed and executed exactly as if it had been called by the application program directly, or been in-line in the calling RIB file, as the case may be. This is essentially a RIB-file include mechanism.

In the C API version, the *callback* parameter is a function which will be called for any RIB user data record or structure comment which is found in the file. This routine has the same prototype as **RiArchiveRecord**, and allows the application routine to notice user data records and then execute special behavior based on them as the file is being read into the renderer. If a NULL value is passed for *callback*, comments and structures in the RIB file will simply be ignored.

\
RIB BINDING\
    **ReadArchive** filename\
\
EXAMPLE\
    **ReadArchive** "sodacan.rib"\
\
SEE ALSO\
    **[RiArchiveRecord](#RiArchiveRecord)**

------------------------------------------------------------------------

------------------------------------------------------------------------

------------------------------------------------------------------------

Copyright © 2005 Pixar. All rights reserved. RenderMan® is a registered trademark of Pixar.

{{< pixar-permission >}}
