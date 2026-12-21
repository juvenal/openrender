---
title: "Image-Based Relighting"
draft: true
sidebar: references
weight: 23
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

*Pixar Animation Studios, “Image-Based Relighting”, dated November, 2010 in the text. RenderMan 20 documentation (PRMan 20.12 set), as archived on the Bournemouth University mirror, <https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/imageBasedRelighting.html>, retrieved 21 December 2026.*

---

*November, 2010*

- [1   Introduction](#introduction)
- [2   Computing directional visibility](#computing-directional-visibility)
  - [2.1   Generating a point cloud with area data](#generating-a-point-cloud-with-area-data)
  - [2.2   Generating a point cloud with directional visibility data](#generating-a-point-cloud-with-directional-visibility-data)
- [3   Computing spherical harmonics for an environment map](#computing-spherical-harmonics-for-an-environment-map)
- [4   Rendering image-based lighting](#rendering-image-based-lighting)
  - [4.1   Windowing](#windowing)
  - [4.2   Rotation](#rotation)
- [5   Computing directional color bleeding](#computing-directional-color-bleeding)
- [6   Summary](#summary)
- [7   More information](#more-information)

### 1   Introduction {#introduction}

This application note discusses the use of precomputed directional visibility, along with environment maps, for fast interactive lighting and re-lighting of complex scenes. Both the directional visibility at each point and the illumination from an environment map are represented as spherical harmonics. This makes the computation of the environment illumination of the scene a simple dot product of the two sets of spherical harmonic coefficients, which is fast enough to be interactive.

This functionality is new for PRMan version 16.0.

------------------------------------------------------------------------

### 2   Computing directional visibility {#computing-directional-visibility}

The directional visibility at each shading point in the scene can be computed once and for all using either the `ptfilter` stand-alone program, or the RenderMan Shading Language `occlusion()` function.

#### 2.1   Generating a point cloud with area data {#generating-a-point-cloud-with-area-data}

The first step is to generate a point cloud of the geometry in the scene. This is done the same way as if we needed the point cloud for computing point-based ambient occlusion. Here is an example of a shader for this purpose:

```
surface
bake_areas( uniform string filename = "", displaychannels = "" )
{
  normal Nn = normalize(N);
  float a, opacity;

  a = area(P, "dicing"); // micropolygon area
  opacity = 0.333333 * (Os[0] + Os[1] + Os[2]); // average opacity
  a *= opacity; // reduce area if non-opaque

  if (a > 0)
    bake3d(filename, displaychannels, P, Nn, "interpolate", 1, "_area", a);

  Ci = Cs * Os;
  Oi = Os;
}
```

For more details about this step, please see the PRMan application note [Point-based approximate ambient occlusion and color bleeding](/references/pixars-renderman/rispec-33/appnotes/prman-20/point-based/).

#### 2.2   Generating a point cloud with directional visibility data {#generating-a-point-cloud-with-directional-visibility-data}

The directional visibility from a point is basically a function defined over the hemisphere. The function values are 0 and 1. We can approximate this function using spherical harmonic basis functions.

In this step, we'll compute the coefficients of the spherical harmonic representation using `ptfilter`. The computation is very similar to the computation of ambient occlusion, but instead of computing just a single float number (the average occlusion at that point), we compute an array of floats: the spherical harmonic coefficients for the directional visibility.

For example, if we want to compute the first three spherical harmonic bands (9 coefficients) of the directional visibility for a dragon point cloud with area data, we can call `ptfilter` as follows:

```
ptfilter -filter occlusion -shbands 3 dragon_areas.ptc dragon_dirvis3.ptc
```

The resulting point cloud, `dragon_dirvis3.ptc`, has an array of float data called *\_dirvisshcoeffs\[\]*. The name is short for "directional visibility spherical harmonic coefficients". The values of the array can be inspected with the `ptviewer` interactive viewing program. The number of elements in the array (the number of spherical harmonic coefficients) is the square of the number of bands.

As an alternative to `ptfilter`, the `occlusion()` function can also be used to compute the directional visibility spherical harmonic coefficients. The occlusion function has a new optional parameter "`shbands`" (default value: 0) and a new optional output parameter "`dirvisshcoeffs`" (an array of float values with shbands squared elements). If the coeffiecients are computed this way, they should be written out to a point cloud file in preparation for the next steps.

------------------------------------------------------------------------

### 3   Computing spherical harmonics for an environment map {#computing-spherical-harmonics-for-an-environment-map}

The `txmake` utility program can be used to compute a spherical harmonic representation of an environment map. The environment map can be in lat-long or cube-map format, and the input image format can be any of the many image formats that `txmake` supports. The spherical harmonic coefficients are simply stored in the output image file itself (in the header or tail of the file, depending on the image format). Currently the output image has to be in OpenEXR or TIFF format.

For example, to compute five spherical harmonic bands (25 coefficients) for the environment map "rosette_hdr.env", and embed them in the lat-long image "rosette.tex", we can call `txmake` like this:

```
txmake -envlatl -shbands 5 rosette_hdr.env rosette.tex
```

(The default value of shbands is 0, which means that no spherical harmonics are computed.) The image type has to be *envlatl* or *envcube*.

A shader can then read the environment map's spherical harmonic coefficients using the `textureinfo()` function:

```
textureinfo(envmap, "shcoeffs", envmapshcoeffs);
```

(Alternatively, the spherical harmonic representation of the environment map can also be computed in a DSO. This is less elegant than doing it in `txmake`, among other reasons because they have to be computed every time the environment map is being used for rendering.)

------------------------------------------------------------------------

### 4   Rendering image-based lighting {#rendering-image-based-lighting}

At this point we have both directional visibility (at each point) and the environment map represented as spherical harmonic coefficients. Computing the environment illumination at each point can now be done by convolving the the two sets of coefficients. The advantage of the spherical harmonic representation is that convolution is simply done by a dot product of the coefficients, so it is basically just a few multiplies and adds at each shading point. Hence it is very fast!

Here is a shader example that convolves the environment map's spherical harmonic (color) coefficients with the directional visibility's spherical harmonic (float) coefficients.

The environment map's spherical harmonic coefficients are read using `textureinfo()` and then converted to the built-in data type `stdrsl_SphericalHarmonic`. Since the environment map is the same for all surface points, the coefficients are only read once per grid. The coefficients can optionally be rotated, corresponding to rotating the environment map.

At each shading point, the directional visibility's spherical harmonic (float) coefficients are read from a point cloud using `texture3d()`. The coefficients are then converted to the `stdrsl_SphericalHarmonic` data type and convolved with the environment map coefficients using the built-in function `convolve()`.

```
#include <stdrsl/SphericalHarmonics.h>

//
// Fast convolution of environment map with precomputed directional
// visibilities.  Lookup directional visibility SH coefficients in
// point cloud and multiply them with SH coefficients for environment
// map.  The sum of the products is the environment map illumination.
//
surface
fastenvillum(string envmap = "", envspace = "", dirvisfile = "";
             float windowingmode = 0)
{
  uniform stdrsl_SphericalHarmonic envmapsh;
  uniform color envmapshcoeffs[]; // varying-length array
  stdrsl_SphericalHarmonic dirvissh;
  float dirvisshcoeffs[]; // varying-length array
  color envcol = 0;
  float ok;

  // Get environment map SH coeffs (same for entire point cloud).
  // The envmapshcoeffs array is automatically resized to fit the
  // number of SH coefficients in the environment map.
  // (Since this is the same for the entire point cloud, this could
  // be done in an init shader.)
  textureinfo(envmap, "shcoeffs", envmapshcoeffs);

  // Construct standard spherical harmonics type from array of coeffs
  envmapsh->createFromArray(envmapshcoeffs);

  // Rotate the SH coeffs if required
  if (envspace != "")
    envmapsh->rotate(envspace);

  // Lookup directional visibility SH coefficients in point cloud.
  // The dirvisshcoeffs array is automatically resized to fit the
  // number of SH coefficients in the point cloud file.
  ok = texture3d(dirvisfile, P, N, "_dirvisshcoeffs", dirvisshcoeffs);

  if (ok != 0) {
    // Construct standard spherical harmonics type from array of coeffs
    dirvissh->createFromArray(dirvisshcoeffs);

    // Convolve directional visibility SH coeffs with env map SH coeffs.
    // The convolution is simply a dot product; the result is a color.
    // If windowing is turned on, heigher bands (higher frequencies) are
    // weighted less, resulting in reduced ringing (smaller oscillations).
    envcol = envmapsh->convolve(dirvissh, windowingmode);
  }

  Ci = envcol * Cs * Os;
  Oi = Os;
}
```

The image below shows the result of running this shader on a dragon scene:

![images/figures.ImageBasedRelighting/dragon_sh_rosette.jpg](dragon_sh_rosette.jpg)

*Dragon scene illuminated by the Rosette environment map*

Notice how the illumination on the dragon and the soft shadows correspond to the environment map.

There is a sphere in the upper left corner which shows a reflection of the environment map. The background of the image shows part of the same environment map, projected onto a half-sphere behind the rest of the scene.

Rendering this image at 1K resolution on a modern multi-core computer only takes a few seconds. That's fast enough that rotating or changing the environment map (and recomputing its spherical harmonic coeffients) can be done interactively, and the image can be re-rendered many times until the illumination is as desired.

The images below show the same scene illuminated by a few other environment maps:

![images/figures.ImageBasedRelighting/dragon_sh_street.jpg](dragon_sh_street.jpg)

![images/figures.ImageBasedRelighting/dragon_sh_tinny.jpg](dragon_sh_tinny.jpg)

![images/figures.ImageBasedRelighting/dragon_sh_sky.jpg](dragon_sh_sky.jpg)

#### 4.1   Windowing {#windowing}

'Windowing' means weighting higher bands (higher frequencies) less in the convolution, resulting in reduced ringing (smaller oscillations).

The `convolve()` function takes a *windowingmode* parameter for this purpose. If `windowingmode` is 0, no windowing is done. If `windowingmode` is 1 or 2, higher bands are reduced. With `windowingmode` 1, higher bands are reduced using the square root of a cosine. With `windowingmode` 2, higher bands are reduced using a function that minimizes the Laplacian. The exact formulae can be found in `/stdrsl/SphericalHarmonics.h`.

#### 4.2   Rotation {#rotation}

One of the beautiful properties of spherical harmonics is that they are closed under rotation, meaning that any function that can be represented with a given number of spherical harmonic bands can be subjected to any rotation and still be fully represented with the same number of bands. Only the values of the coefficients change due to the rotation. In other words, no accuracy is lost when rotating spherical harmonics.

With the `rotate()` function, it is simple to rotate the precomputed environment map coefficients without having to recompute them (i.e. running `txmake` again).

For example, the tiff/pixar lat-long texture format is defined with a rather unintuitive orientation (to put it mildly): the top image edge maps to +z (i.e. straight ahead), and the left (and right) edge maps to -x (i.e. left). So the center of the image is not straight ahead. We can rotate the SH coefficients of the lat-long environment map to make the orientation more intuitive. This is done simply by defining a coordinate system as follows:

```
# Coordinate system for rotating LatLong env map such that top of the
# map image is in the +y axis direction and the center of the map image
# is in the +z axis direction.  In other words: up is up, center is
# straight ahead, and left and right edges are behind.
TransformBegin
  Rotate 90 1 0 0    # rotate 90 degrees around x axis
  Rotate -90 0 1 0   # rotate -90 degrees around y axis
  CoordinateSystem "rotateLatLong"
TransformEnd
```

and then passing the coordinate system name "rotateLatLong" as the "envspace" shader parameter.

Rotation is also handy when interactively trying out different orientations of an HDRI environment map: just change the rotation and re-render.

------------------------------------------------------------------------

### 5   Computing directional color bleeding {#computing-directional-color-bleeding}

As a step beyond environment illumination, we can also compute a spherical harmonic representation of the directional variation of the indirect illumination at each point.

The first step is to generate a point cloud with area and direct illumination data. The second step is to call `ptfilter` with the *colorbleeding* filter to compute the spherical harmonics.

For example, if we want to compute the first five spherical harmonic bands (25 coefficients) for a point cloud of a (directly) illuminated dragon, we can call `ptfilter` like this:

```
ptfilter -filter colorbleeding -shbands 5 -sortbleeding 1 dragon_radio.ptc dragon_irrad5.ptc
```

In addition to the *\_dirvisshcoeffs\[\]* array, there is also an *\_incradshcoeffs\[\]* array in the `dragon_irrad5.ptc` point cloud. The latter is a spherical harmonic representation of the incident indirect illumination at each point. The coefficients can be inspected with `ptviewer`.

Alternatively, the `indirectdiffuse()` function can be used to compute the same results. Like `occlusion()`, the `indirectdiffuse()` function has a new optional parameter "`shbands`", and it has two optional output variables: the `float dirvisshcoeffs[]` array and `color incradshcoeffs[]` array.

------------------------------------------------------------------------

### 6   Summary {#summary}

Image-based lighting and relighting is fast enough that it can be used as an interactive technique for designing and fine-tuning environment illumination of complex scenes.

An additional use is for computing the directional variation of indirect illumination.

------------------------------------------------------------------------

### 7   More information {#more-information}

More information about spherical harmonics can be found in the following references:

- Press, Flannery, Teukolsky and Vetterling, *Numerical Recipes in C*, Cambridge University Press.
- Francois Sillion, Jim Arvo, Steven Westin and Donald Greenberg, "A global illumination solution for general reflectance distributions", Proc. SIGGRAPH 1991, pp. 187-196.
- Ravi Ramamoorthi and Pat Hanrahan, "An efficient representation for irradiance maps", Proc. SIGGRAPH 2001, pp. 497-500.
- Peter-Pike Sloan, "Stupid spherical harmonics tricks", Microsoft tech report, 2008.
- Matt Pharr and Greg Humphreys, *Physically Based Rendering: From Theory to Implementation*, 2nd edition, Elsevier, 2010.

Another way to compute spherical harmonics for directional visibility -- and a great example of their use for interactive image-based relighting -- is presented in this paper:

- Jacopo Pantaleoni, Luca Fascione, Martin Hill and Timo Aila, "PantaRay: Fast ray-traced occlusion caching of massive scenes", Proc. SIGGRAPH 2010, article 37.
