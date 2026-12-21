---
title: "Global Illumination, Ambient Occlusion, and Image-Based Illumination"
draft: true
sidebar: references
weight: 22
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

*Pixar Animation Studios, “Global Illumination, Ambient Occlusion, and Image-Based Illumination”. RenderMan 20 documentation (PRMan 20.12 set), as archived on the Bournemouth University mirror, <https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/globalIllumination.html>, retrieved 21 December 2026.*

---

*April 2002 (Revised January 2011)*

- [1   Introduction](#introduction)
- [2   Ambient Occlusion](#ambient-occlusion)
  - [2.1   Ambient Occlusion Using a Gather Loop](#ambient-occlusion-using-a-gather-loop)
  - [2.2   Ambient Occlusion Using the `occlusion()` Function](#ambient-occlusion-using-the-occlusion-function)
  - [2.3   Artistic Choices with Ambient Occlusion](#artistic-choices-with-ambient-occlusion)
  - [2.4   Another Example of Ambient Occlusion](#another-example-of-ambient-occlusion)
- [3   Environment Illumination and Image-based Illumination](#environment-illumination-and-image-based-illumination)
  - [3.1   Image-based Illumination Using a Gather Loop](#image-based-illumination-using-a-gather-loop)
  - [3.2   Image-based Illumination Using the `occlusion()` Function](#image-based-illumination-using-the-occlusion-function)
  - [3.3   Improved Image-based Illumination](#improved-image-based-illumination)
- [4   Color Bleeding](#color-bleeding)
  - [4.1   Color Bleeding and Efficient Surface Shaders](#color-bleeding-and-efficient-surface-shaders)
  - [4.2   Color Bleeding Without Surface Shaders](#color-bleeding-without-surface-shaders)
- [5   Multiple Bounces of Color Bleeding](#multiple-bounces-of-color-bleeding)
- [6   Photon Map Global Illumination](#photon-map-global-illumination)
  - [6.1   Generating the Global Photon Map](#generating-the-global-photon-map)
  - [6.2   Precomputing Radiosities](#precomputing-radiosities)
  - [6.3   Rendering Global Illumination](#rendering-global-illumination)
- [7   Baking of Ambient Occlusion and Indirect Illumination](#baking-of-ambient-occlusion-and-indirect-illumination)
  - [7.1   Occlusion and Irradiance Point Cloud Files](#occlusion-and-irradiance-point-cloud-files)
    - [7.1.1   Displaying Occlusion and Irradiance Point Cloud Files](#displaying-occlusion-and-irradiance-point-cloud-files)
- [8   Examples](#examples)
  - [8.1   Baking and Reusing Ambient Occlusion](#baking-and-reusing-ambient-occlusion)
  - [8.2   Baking and Reusing Indirect Diffuse Illumination](#baking-and-reusing-indirect-diffuse-illumination)
  - [8.3   Baking Occlusion for a Camera Fly-through](#baking-occlusion-for-a-camera-fly-through)
- [9   Frequently Asked Questions](#frequently-asked-questions)
- [10   More Information](#more-information)
- [11   Known Limitations](#known-limitations)

### 1   Introduction {#introduction}

The purpose of this application note is to provide recipes and examples for how to render global illumination effects with Pixar's RenderMan. Among the possible effects are super-soft shadows from ambient occlusion, image-based environment illumination (including high dynamic range images, or HDRI), color bleeding, and general global illumination. We also show how to "bake" ambient occlusion and indirect illumination for reuse in an animation.

------------------------------------------------------------------------

### 2   Ambient Occlusion {#ambient-occlusion}

An approximation of the very soft contact shadows that appear on an overcast day can be found by computing how large a fraction of the hemisphere above each point is covered by other objects. This is referred to as *ambient occlusion*, *geometric occlusion*, *coverage*, or *obscurance*.

#### 2.1   Ambient Occlusion Using a Gather Loop {#ambient-occlusion-using-a-gather-loop}

The occlusion can be computed with a gather loop:

```
float hits = 0;
gather("illuminance", P, N, PI/2, samples, "distribution", "cosine") {
  hits += 1;
}
float occlusion = hits / samples;
```

This gather loop shoots rays in random directions on the hemisphere; the number of rays is specified by the "samples" parameter. The rays are distributed according to a cosine distribution, i.e. more rays are shot in the directions near the zenith (specified by the normalized surface normal N) than in directions near the horizon. For each ray hit, the variable 'hits' is incremented by one. After the gather loop, occlusion is computed as the number of hits divided by the number of samples. "samples" is a quality-knob: more samples give less noise but take longer. Any value of "samples" can be used, but for the cosine distribution "samples" values of 4 times a square number (i.e. 4, 16, 36, 64, 100, 144, 196, 256...) are particularly cost-efficient.

This gather loop can be put in a surface shader or in a light shader. The following is an example of a surface shader that computes the occlusion at the shading point. The color is bright if there is little occlusion and dark if there is much occlusion.

```
surface
occsurf1(float samples = 64)
{
  normal Ns = shadingnormal(N);

  /* Compute occlusion */
  float hits = 0;
  gather("illuminance", P, Ns, PI/2, samples, "distribution", "cosine") {
    hits += 1;
  }
  float occlusion = hits / samples;

  /* Set Ci and Oi */
  Ci = (1.0 - occlusion) * Cs;
  Oi = 1;
}
```

And here is a light source shader that does the same; this color is then added in the diffuse loop of surface shaders.

```
light
occlusionlight1(
  float samples = 64;
  color filter = color(1);
  output float __nonspecular = 1;)
{
  normal Ns = shadingnormal(N);

  illuminate (Ps + Ns) {  /* force execution independent of light location */

    /* Compute occlusion */
    float hits = 0;
    gather("illuminance", Ps, Ns, PI/2, samples,
           "distribution", "cosine") {
      hits += 1;
    }
    float occlusion = hits / samples;

    /* Set Cl */
    Cl = filter * (1 - occlusion);
  }
}
```

The following RIB file contains a matte sphere, box, and ground plane. The objects are illuminated by the 'occlusionlight1' light, which adds occlusion-dependent color to the diffuse loop in the matte shader.

```
FrameBegin 1
  Format 400 300 1
  PixelSamples 4 4
  ShadingInterpolation "smooth"
  Display "occlusion" "it" "rgba"   # render image to 'it'
  Projection "perspective" "fov" 22
  Translate 0 -0.5 8
  Rotate -40  1 0 0
  Rotate -20  0 1 0

  WorldBegin
    LightSource "occlusionlight1" 1 "samples" 16

    Attribute "visibility" "int diffuse" 1   # make objects visible to rays
    Attribute "visibility" "int specular" 1   # make objects visible to rays
    Attribute "trace" "bias" 0.005

    # Ground plane
    AttributeBegin
      Surface "matte"
      Color [1 1 1]
      Scale 3 3 3
      Polygon "P" [ -1 0 1  1 0 1  1 0 -1  -1 0 -1 ]
    AttributeEnd

    # Sphere
    AttributeBegin
      Surface "matte"
      Color 1 0 0
      Translate -0.7 0.5 0
      Sphere 0.5  -0.5 0.5  360
    AttributeEnd

    # Box (with normals facing out)
    AttributeBegin
      Surface "matte"
      Translate 0.3 0.01 0
      Rotate -30  0 1 0
      Color [0 1 1]
      Polygon "P" [ 0 0 0  0 0 1  0 1 1  0 1 0 ]   # left side
      Polygon "P" [ 1 1 0  1 1 1  1 0 1  1 0 0 ]   # right side
      Color [1 1 0]
      Polygon "P" [ 0 1 0  1 1 0  1 0 0  0 0 0 ]   # front side
      Polygon "P" [ 0 0 1  1 0 1  1 1 1  0 1 1 ]   # back side
      Color [0 1 0]
      Polygon "P" [ 0 1 1  1 1 1  1 1 0  0 1 0 ]   # top
    AttributeEnd
  WorldEnd
FrameEnd
```

The resulting image (below, left) is very noisy since "samples" was set to only 16. This means that the occlusion at each point was estimated with only 16 rays. In the image on the right, "samples" was set to 256. As one would expect, the noise is significantly reduced.

|  |  |
|---|---|
| ![](occlusion16.gif) | ![](occlusion256.gif) |

#### 2.2   Ambient Occlusion Using the `occlusion()` Function {#ambient-occlusion-using-the-occlusion-function}

Computing occlusion using gather at every shading point is very time-consuming. But, since occlusion varies slowly at locations far from other objects, it is often sufficient to do gathers only at the shading points that are at corners of micropolygon grids and just interpolate the occlusion at other shading points. In a typical scene relatively few parts of the scene are so close to other objects that occlusion has to be computed at every single shading point.

We exploit this fact with the `occlusion()` function. The occlusion function only does gathers where it has to; at most locations it can just interpolate occlusion from other gathers nearby. Similar to the gather loops discussed above, "samples" is a quality-knob: more samples give less noise but take longer. Once again, any value of "samples" can be used, but values of 4 times a square number (ie. 4, 16, 36, 64, 100, 144, 196, 256...) are particularly cost-efficient.

The occlusion function can be called from surface or light shaders. Here is an example of a surface shader that calls occlusion:

```
surface
occsurf2(float samples = 64, maxvariation = 0.02)
{
  normal Ns = shadingnormal(N); // normalize N and flip it if backfacing

  // Compute occlusion
  float occ = occlusion(P, Ns, samples, "maxvariation", maxvariation);

  // Set Ci and Oi
  Ci = (1 - occ) * Cs * Os;
  Oi = Os;
}
```

And here is an example of a light shader that calls occlusion:

```
light
occlusionlight2(
  float samples = 64, maxvariation = 0.02;
  color filter = color(1);
  output float __nonspecular = 1;)
{
  normal Ns = shadingnormal(N);

  illuminate (Ps + Ns) { /* force execution independent of light location */
    float occ = occlusion(Ps, Ns, samples, "maxvariation", maxvariation);
    Cl = filter * (1 - occ);
  }
}
```

If the RIB file in section 2.1 is changed to use occlusionlight2 instead of occlusionlight1, the following image will be computed.

![images/figures.globillum/occlusion2.gif](occlusion2.gif)

Using occlusionlight2 (with 256 samples and maxvariation 0.05) instead of occlusionlight1 makes rendering this scene approximately 20 times faster.

The occlusion function uses the parameter "maxvariation" as a time/quality knob. "maxvariation" specifies how much the interpolated occlusion values are allowed to deviate from the true occlusion. PRMan uses this value to determine where the occlusion can be interpolated and where it must be computed (using ray tracing). If "maxvariation" is 0, the occlusion is computed at every shading point. If "maxvariation" is very high (like 1), occlusion is only computed at the corners of micropolygon grids and interpolated everywhere else. With intermediate values for "maxvariation", the occlusion is computed sparsely where it varies slowly and consistently, and computed densely where it changes rapidly. For high-quality final rendering, "maxvariation" values in the 0.01 to 0.02 range are typical; for quick preview renderings values of 0.05 or even 0.1 can be used.

The occlusion interpolation can only work if it gets reliable occlusion values at those positions where it deems it necessary to shoot rays. If the number of rays is too low, there will be too much noise in the ray-traced occlusion results, and any attempt at interpolating between those noisy values is bound to fail. As a rule of thumb, 1/"samples" should be smaller than "maxvariation". In addition, the optional "hitsides" parameter should be left at its default value - "both" - for occlusion interpolation to work. Note that, as of PRMan 16.0, when "maxvariation" is larger than 0, PRMan will print a warning if the number of samples is too low for the given maxvariation or if hitsides isn't "both".

In earlier versions of PRMan the occlusion time/quality was determined by a parameter called "maxerror"; this parameter is still used if "maxvariation" is not specified (or is negative). If neither "maxvariation" nor "maxerror" is given as a parameter to the `occlusion()` function, the value of the maxerror attribute will be used (the default value is 0.5).

- **Note**

  > maxerror is a multiplier on the harmonic mean distance of the rays that were shot to estimate the occlusion at a point - a fairly unintuitive and non-linear control. The "maxvariation" parameter was introduced in PRMan 12.5.1. "maxvariation" is a better error metric than "maxerror" - the same quality can be obtained with fewer occlusion calculations, delivering faster results. Furthermore, the control is more intuitive.

Another optimization that `occlusion()` uses is adaptive sampling of the hemisphere. This is turned on by default if the number of samples is at least 64. If you want to turn it off, set the optional parameter "adaptive" to 0. If "adaptive" is on and the optional parameter "minsamples" is supplied the hemisphere will be adaptively sampled with at least "minsamples"; if "minsamples" is not supplied, "samples"/4 will be used. Setting minsamples to less than one quarter of "samples" is not recommended. Adaptive sampling gives good speedups for most scenes, with the exception of scenes that contain a lot of tiny objects.

In the example above, the box was slightly above the ground plane. If it was exactly on the plane, or going through the plane, the occlusion right on the edge would be very jagged and aliased. One way to overcome this is to jitter the origins of the rays shot to sample the hemisphere. This is done with the optional "samplebase" parameter of `occlusion()`. A value of 0 means no jittering, a value of 1 means jittering over the size of a micropolygon.

#### 2.3   Artistic Choices with Ambient Occlusion {#artistic-choices-with-ambient-occlusion}

There are a few knobs to tweak for artistic choices for the ambient occlusion "look".

- The *maxdist* parameter determines at what distance an object can cause occlusion. Small values make the ambient occlusion a more local effect. The default value is 1e30.
- The *coneangle* parameter specifies how large a fraction of the hemisphere above a point should be taken into account when computing ambient occlusion. The default value is pi/2, corresponding to the entire hemisphere. If "coneangle" is smaller than the "specularthreshold" option the rays will have type *specular*, otherwise they have type *diffuse*. (The "specularthreshold" default is 10 degrees.)
- *subset* is a name of a subset of objects to consider for ray tracing.
- *type* is "transmission", "diffuse" or "specular". The default ray type in PRMan 17.0 is "transmission"; in 16.X versions of PRMan the default was "diffuse".
- *hitmode* determines how the opacity should be computed at ray hit points. The four possible values are "primitive" (use the object's Os vertex variable or Opacity), "cache" (look the color up in a point cloud or brick map), "shader" (run the surface shader), and "default" (let the hit object decide). (If "hitmode" is "default", the attribute `"shade" "transmissionhitmode"` at the hit surface can modify how the opacity should be computed. Possible attribute values are "primitive", "cache", and "shader". In "transmissionhitmode" "cache", the file name can be specified with `Attribute "shade" "transmissionhitcache" "file:..."`, and the opacity channel name can be specified with `Attribute "shade" "transmissionhitopacitychannel" "..."`. If the ray type is "diffuse" (as is the default in PRMan 16.5 and older), the "diffusehitmode" is used. If the surface is not opaque, the hit will count as less than a hit for occlusion purposes and a continuation ray will be shot.
- *hitsides* can be "front", "back", or "both". When a ray hits a one-sided surface (spedified with Sides 1), the hit is rejected if the side does not match "hitsides". The default is "both".
- *distribution* can be "cosine" or "uniform" (with "cosine" the default).
- *falloffmode* is used to choose between two types of distance falloff. Set to 0 (the default), the occlusion contribution of a ray hit has exponential falloff; set to 1, the occlusion contribution of a ray hit is computed as `(1 - dist/maxdist)^falloff`.
- *falloff* determines the occlusion falloff with distance. When the "falloffmode" parameter is set to 0 (its default), indicating exponential falloff, the `occlusion()` function uses the "falloff" parameter to determine the rate of falloff via `exp(-falloff*dist)`. This can be used to model, for example, attenuation through a volume. When the "falloffmode" is set to 1 the occlusion contribution of a ray hit is computed as `(1 - dist/maxdist)^falloff`. In this case, "falloff" = 1 gives linear falloff. Note that the default value for "falloff" is 0, meaning no distance falloff regardless of the "falloffmode" setting.
- *seed* can be used to seed the random ray directions. The main use is that if seed is computed as a function of a Pref, then the sampling noise patterns will follow an object even when it moves. For example: float seed = abs(123 \* Pref\[0\] + 456 \* Pref\[1\] + 789 \* Pref\[2\]); (Less useful: if "seed" is a constant value then the ray directions from all points will be the same, leading to no noise but heavy aliasing.) If `"seed"` is set to -1 or not specified, the ray directions will depend on position and change when points move.

The shader occsurf3 below shows an example of using the "maxdist" and "coneangle" parameters.

```
surface occsurf3(float samples = 64, maxdist = 1e30, coneangle = PI/2)
{
  normal Ns = shadingnormal(N); // normalize N and flip it if backfacing

  // Compute occlusion
  float occ = occlusion(P, Ns, samples, "maxdist", maxdist, "coneangle", coneangle);

  // Set Ci and Oi
  Ci = (1 - occ) * Cs * Os;
  Oi = Os;
}
```

The figure below shows nine variations of "maxdist" and "coneangle".

The figure below shows nine variations of "maxdist" and "coneangle".

|  | **maxdist = 1** | **maxdist = 0.5** | **maxdist = 0.2** |
|---|---|---|---|
| **coneangle = pi/2** | ![](occlusion3a.jpg) | ![](occlusion3b.jpg) | ![](occlusion3c.jpg) |
| **coneangle = pi/4** | ![](occlusion3d.jpg) | ![](occlusion3e.jpg) | ![](occlusion3f.jpg) |
| **coneangle = pi/8** | ![](occlusion3g.jpg) | ![](occlusion3h.jpg) | ![](occlusion3i.jpg) |

The figure below shows an example of the use of the "hitmode" parameter. The scene consists of a ground plane and a single square polygon floating above it. The square polygon has a checkerboard shader that returns green or transparent depending on the (s,t) of each shading point. The shader on the white ground plane computes ambient occlusion. In the left image, the `occlusion()` parameter "hitmode" is set to "default" or "primitive". In the image to the right, "hitmode" is set to "shader". (The effect in the right image can also be obtained by setting the square polygon's attribute "shade" "diffusehitmode" to "shader".)

|  |  |
|---|---|
| ![](opacitymode_primitiveos.jpg) **Hit mode "default"** | ![](useopacity.gif) **Hit mode "shader"** |

The `occlusion()` function has a few additional optional parameters:

- *bias* can be used to override the ray tracing bias attribute.
- *maxpixeldist* can be used to override the attribute.

#### 2.4   Another Example of Ambient Occlusion {#another-example-of-ambient-occlusion}

Here is a more complicated scene showing ambient occlusion. The areas under the car, as well as the concave parts of the car body, have the very soft darkening that one would expect. (The bumpers and body trim have a chrome material attached to them, so they just reflect light from the mirror direction.)

![images/figures.globillum/alscarocc.jpg](alscarocc.jpg)

------------------------------------------------------------------------

### 3   Environment Illumination and Image-based Illumination {#environment-illumination-and-image-based-illumination}

For some looks, we want to illuminate the scene with light from the environment. Most commonly, the light from the environment is determined from an environment map image; this technique is called *image-based environment illumination*, or simply *image-based illumination*.

To compute image-based illumination we can either extend the gather loop or use more information from the occlusion function. There are two commonly used ways of doing the environment map look-ups: either compute the average ray direction for ray misses and use that direction to look up in a pre-blurred environment map, or do environment map look-ups for all ray misses. The examples in this section show both these variations. Common to all these techniques is that the images used can be high dynamic range images (HDRI).

#### 3.1   Image-based Illumination Using a Gather Loop {#image-based-illumination-using-a-gather-loop}

We first extend the gather loop to compute the average ray direction for ray misses. This direction is sometimes called a "bent normal", but we prefer the terms "average unoccluded direction" or "environment direction". This direction is used to look up in a pre-blurred environment map. (The environment map should be blurred a lot!)

Here is an example of a light source shader that computes image-based illumination this way:

```
light
environmentlight1(
  float samples = 64;
  string envmap = "";
  color filter = color(1);
  output float __nonspecular = 1;)
{
  normal Ns = shadingnormal(N);

  illuminate (Ps + Ns) { /* force execution independent of light location */

    /* Compute occlusion and average unoccluded dir (environment dir) */
    vector dir = 0, envdir = 0;
    float hits = 0;
    gather("illuminance", Ps, Ns, PI/2, samples,
           "distribution", "cosine", "ray:direction", dir) {
      hits += 1;
    } else { /* ray miss */
      envdir += dir;
    }
    float occ = hits / samples;
    envdir = normalize(envdir);

    /* Lookup in pre-blurred environment map */
    color envcolor = environment(envmap, envdir);

    /* Set Cl */
    Cl = filter * (1 - occ) * envcolor;
  }
}
```

For a first example of image-based illumination, we can replace the light source in the previous scene with

```
LightSource "environmentlight1" 1 "environmentmap" "greenandblue.tex" "samples" 256
```

(Here `greenandblue.tex` is a texture that is green to the left, blue to the right, and cyan in between.) All objects are white and pick up color from the environment map. The resulting images (with "samples" set to 16 and 256, respectively) look like this:

|  |  |
|---|---|
| ![](envillum16.gif) **16 samples** | ![](envillum256.gif) **256 samples** |

#### 3.2   Image-based Illumination Using the `occlusion()` Function {#image-based-illumination-using-the-occlusion-function}

We can improve the efficiency of image-based illumination by using the `occlusion()` function. `occlusion()` computes the average unoccluded direction while it is computing the occlusion, and also interpolates the unoccluded directions.

```
light
environmentlight2(
  float samples = 64, maxvariation = 0.02;
  string envmap = "";
  color filter = color(1);
  output float __nonspecular = 1;)
{
  normal Ns = shadingnormal(N);

  illuminate (Ps + Ns) { /* force execution independent of light location */

    /* Compute occlusion and average unoccluded dir (environment dir) */
    vector envdir = 0;
    float occ = occlusion(Ps, Ns, samples, "maxvariation", maxvariation,
                          "environmentdir", envdir);

    /* Lookup in pre-blurred environment map */
    color envcolor = environment(envmap, envdir);

    /* Set Cl */
    Cl = filter * (1 - occ) * envcolor;
  }
}
```

The resulting image (using 256 samples) looks like this:

![images/figures.globillum/envillum2.gif](envillum2.gif)

Because of the interpolation done in the occlusion function, this image is much faster to compute than the image shown in the previous section, at right. Again, the environment image needs to be blurred a lot.

#### 3.3   Improved Image-based Illumination {#improved-image-based-illumination}

We can improve the accuracy of the image-based illumination with little extra cost by performing one environment map lookup for each ray miss (instead of averaging the ray miss directions and doing one environment map lookup at the end).

```
light
environmentlight3(
  float samples = 64;
  string envmap = "";
  color filter = color(1);
  output float __nonspecular = 1;)
{
  normal Ns = shadingnormal(N);

  illuminate (Ps + Ns) { /* force execution independent of light location */

    /* Compute average color of ray misses */
    vector dir = 0;
    color irrad = 0;
    gather("illuminance", Ps, Ns, PI/2, samples,
           "distribution", "cosine", "ray:direction", dir) {
      /* (do nothing for ray hits) */
    } else { /* ray miss */
      /* Lookup in environment map */
      irrad += environment(envmap, dir);
    }
    irrad /= samples;

    /* Set Cl */
    Cl = filter * irrad;
  }
}
```

In the example above this wouldn't make much difference, but if the environment texture had more variation there could be a big difference between the color seen in the average unoccluded direction and the average of the colors seen in the unoccluded directions. An example of a case where this would make a big difference is right under an object: the average direction may be right through the object while the visible parts of the environment form a "rim" around the object.

For improved efficiency, we can again replace the gather loop with a call of the `occlusion()` function. This version of the environment light looks like this:

```
light
environmentlight4(
  float samples = 64, maxvariation = 0.02;
  string envmap = "";
  color filter = color(1);
  output float __nonspecular = 1;)
{
  normal Ns = shadingnormal(N);

  illuminate (Ps + Ns) { /* force execution independent of light location */

    /* Compute average color of ray misses (ignore occlusion) */
    color irrad = 0;
    float occ = occlusion(Ps, Ns, samples, "maxvariation", maxvariation,
                          "environmentmap", envmap,
                          "environmentcolor", irrad);

    /* Set Cl */
    Cl = filter * irrad;
  }
}
```

For reduced noise, it pays off to pre-blur the environment map a bit. (This gives less noise in the sampling of the environment map.)

When the `occlusion()` function is provided an environment map for image-based illumination, the environment map will automatically be used to importance sample the hemisphere: more rays will be shot in directions where the environment map is bright than in directions where it is dark. This significantly reduces the noise in the computed "environmentcolor", and makes it possible to reduce the number of samples. The meaning of the value returned by the `occlusion()` function changes when an environment map is used like this: instead of being the fraction of the hemisphere that is occluded by objects, it is the *brightness-weighted* fraction of the hemisphere that is occluded by objects.

The images below were computed with image-based illumination. For the image on the left, the environment map is a high-dynamic range image of a stained-glass rosette window; for the image on the right, the environment map is a high-dynamic range image of a small, very bright spot light. Both images were computed with 256 samples and "maxvariation" 0. (The same visual quality can be obtained faster by using 1024 samples and maxvariation 0.02.)

|  |  |
|---|---|
| ![](envillum_hdri1.jpg) **Illumination by HDR image of stained-glass rosette window** | ![](envillum_hdri2.jpg) **Illumination by HDR image of spotlight** |

This image-based importance sampling can be explicitly turned off by setting the parameter "brightnesswarp" to 0. The images below show how noisy the images will be, particularly if the environment map is a high-dynamic range image with a lot of brightness variation. (Both images were again computed with 256 samples and "maxvariation" 0.)

|  |  |
|---|---|
| ![](envillum_hdri3.jpg) **Illumination by HDR image of stained-glass rosette window** | ![](envillum_hdri4.jpg) **Illumination by HDR image of spotlight** |

The only case where it makes sense to turn off the "brightnesswarp" parameter is if the environment map has nearly uniform brightness everywhere. In that case the importance sampling is a waste of time and gives no improvement in image quality.

One slightly confusing effect for environment sampling (both brighness-warped and not) is that when the number of samples changes, not only does the noise change, but the sharpness of the illumination variation changes, too. This is because the filter size of the environment map lookups is determined by the number of samples: the more samples (rays), the smaller the filter size.

------------------------------------------------------------------------

### 4   Color Bleeding {#color-bleeding}

Color bleeding is a term that is used to describe the effect of a red carpet next to a white wall giving a pink tint to the wall. Color bleeding is a diffuse-to-diffuse effect.

In this section we will only look at how to compute a single bounce of diffuse-to-diffuse reflection. In the following sections, we will consider multiple bounces.

The illumination at a point on a diffuse surface due to light scattered from other diffuse surfaces can be found with the `indirectdiffuse()` function:

```
indirectdiffuse(P, N, samples, ...)
```

The `indirectdiffuse()` function contains a gather loop plus some time-saving shortcuts described below. P is the point where the indirect diffuse illumination should be computed. N is the normalized surface normal at P. The "samples" parameter specifies how many rays should be shot to sample the hemisphere above point P. As with the gather loop mentioned above, "samples" is a quality-knob: more samples give less noise but take longer. Again, any value of "samples" can be used, but values of 4 times a square number (ie. 4, 16, 36, 64, 100, 144, 196, 256...) are particularly cost-efficient. An optional "environmentmap" can be used to look up an environment color when a ray does not hit any object. When a ray hits an object the surface shader of that object is evaluated.

The `indirectdiffuse()` function can be called from surface shaders or light shaders. The advantage of doing it in a light shader is that the regular old-fashioned non-globillum-savvy surface shaders such as matte and paintedplastic can still be used. An example of a surface shader calling `indirectdiffuse()` is:

```
surface
indirectsurf(float samples = 16, maxvariation = 0.02; string envmap = "")
{
  normal Ns = shadingnormal(N);
  Ci = diffuse(Ns)
     + indirectdiffuse(P, Ns, samples, "maxvariation", maxvariation,
                       "environmentmap", envmap);
  Ci *= Cs * Os;   /* for colors and transparency */
  Oi = Os;
}
```

An example of a light source calling `indirectdiffuse()` is:

```
light
indirectlight(
  float samples = 64, maxvariation = 0.02;
  string envmap = "";
  color filter = color(1);
  output float __nonspecular = 1;)
{
  normal Ns = shadingnormal(N);

  /* Compute indirect diffuse illumination */
  illuminate (Ps + Ns) {  /* force execution independent of light location */
    Cl = filter * indirectdiffuse(Ps, Ns, samples, "maxvariation", maxvariation,
                                  "environmentmap", envmap);
  }
}
```

The following RIB file uses indirectlight to add diffuse-to-diffuse light to the matte shader. The sphere and box have constant, bright colors, and those colors "bleed" onto the diffuse ground plane.

```
FrameBegin 1
  Format 400 300 1
  PixelSamples 4 4
  ShadingInterpolation "smooth"
  Display "colorbleeding" "it" "rgba"   # render image to 'it'
  Projection "perspective" "fov" 22
  Translate 0 -0.5 8
  Rotate -40  1 0 0
  Rotate -20  0 1 0

  WorldBegin

    LightSource "indirectlight" 1 "samples" 16 "maxvariation" 0
      "environmentmap" "sky.tex"

    Attribute "visibility" "int diffuse" 1   # make objects visible to rays
    Attribute "visibility" "int specular" 1   # make objects visible to rays
    Attribute "trace" "bias" 0.005

    # Ground plane
    AttributeBegin
      Surface "matte" "Kd" 0.9
      Color [1 1 1]
      Scale 3 3 3
      Polygon "P" [ -1 0 1  1 0 1  1 0 -1  -1 0 -1 ]
    AttributeEnd

    # Sphere
    AttributeBegin
      Surface "constant"
      Color 1 0 0
      Translate -0.7 0.5 0
      Sphere 0.5  -0.5 0.5  360
    AttributeEnd

    # Box (with normals facing out)
    AttributeBegin
      Surface "constant"
      Translate 0.3 0.01 0
      Rotate -30  0 1 0
      Color [0 1 1]
      Polygon "P" [ 0 0 0  0 0 1  0 1 1  0 1 0 ]   # left side
      Polygon "P" [ 1 1 0  1 1 1  1 0 1  1 0 0 ]   # right side
      Color [1 1 0]
      Polygon "P" [ 0 1 0  1 1 0  1 0 0  0 0 0 ]   # front side
      Polygon "P" [ 0 0 1  1 0 1  1 1 1  0 1 1 ]   # back side
      Color [0 1 0]
      Polygon "P" [ 0 1 1  1 1 1  1 1 0  0 1 0 ]   # top
    AttributeEnd
  WorldEnd
FrameEnd
```

The resulting image (below, left) is very noisy, since "samples" was set to only 16. In the image on the right, "samples" was set to 256.

|  |  |
|---|---|
| ![](colorbleeding16.gif) **16 samples** | ![](colorbleeding256.gif) **256 samples** |

Shooting 256 rays from every single shading point is very time-consuming. Fortunately, diffuse-to-diffuse effects such as color bleeding usually have slow variation. We can therefore determine the diffuse-to-diffuse illumination at sparsely distributed locations and then simply interpolate between these values, typically providing speedups of a factor of 10 or more. Illumination can be safely interpolated at shading points where the illumination changes slowly and consistently. The tolerance is specified by the "maxvariation" parameter, just as for the `occlusion()` function (see above). Low values of "maxvariation" give higher precision but make rendering take longer. Setting "maxvariation" too high can result in splotchy low-frequency artifacts where illumination is interpolated too far.

In the example above, the "maxvariation" parameter was set to 0, turning interpolation off. If we replace that value with 0.02 and rerender, we get the following image:

![images/figures.globillum/colorbleeding_maxerror05.gif](colorbleeding_maxerror05.gif)

This image is indistinguishable from the one above, and was computed much faster.

Let's look at another example. A simple RIB file describing a matte box with two spheres in it looks like this:

```
FrameBegin 1
  Format 400 400 1
  ShadingInterpolation "smooth"
  PixelSamples 4 4
  Display "Cornell box, 1 bounce" "it" "rgba"   # render image to 'it'
  Projection "perspective" "fov" 30
  Translate 0 0 5

  WorldBegin
    LightSource "cosinelight_rts" 1 "from" [0 1.0001 0] "intensity" 4
    LightSource "indirectlight" 2 "samples" 256 "maxvariation" 0

    Attribute "visibility" "int diffuse" 1   # make objects visible to diffuse rays
    Attribute "visibility" "int specular" 1   # make objects visible to refl. rays

    # Matte box (with normals pointing inward)
    AttributeBegin
      Surface "matte" "Kd" 0.8   # gets indirect diffuse from diffuse()
      Color [1 0 0]
      Polygon "P" [ -1 1 -1  -1 1 1  -1 -1 1  -1 -1 -1 ]   # left wall
      Color [0 0 1]
      Polygon "P" [ 1 -1 -1  1 -1 1  1 1 1  1 1 -1 ]   # right wall
      Color [1 1 1]
      Polygon "P" [ -1 1 1  1 1 1  1 -1 1  -1 -1 1 ]   # back wall
      Polygon "P" [ -1 1 -1  1 1 -1  1 1 1  -1 1 1 ]   # ceiling
      Polygon "P" [ -1 -1 1  1 -1 1  1 -1 -1  -1 -1 -1 ]   # floor
    AttributeEnd

    # Tiny sphere indicating location of light source (~ "light bulb")
    AttributeBegin
      Attribute "visibility" "int diffuse" 0   # make light bulb invisible to rays
      Attribute "visibility" "int specular" 0   # make light bulb invisible to rays
      Attribute "visibility" "int transmission" 0   # and shadows
      Surface "constant"
      Translate 0 1 0
      Sphere 0.03  -0.03 0.03  360
    AttributeEnd

    Attribute "visibility" "int transmission" 1 # the spheres cast shadows
    Attribute "shade" "string transmissionhitmode" "primitive"

    # Left sphere (chrome)
    AttributeBegin
      Surface "mirror"
      Translate -0.3 -0.7 0.3
      Sphere 0.3  -0.3 0.3  360
    AttributeEnd

    # Right sphere (matte)
    AttributeBegin
      Surface "matte" "Kd" 0.8
      Translate 0.3 -0.7 -0.3
      Sphere 0.3  -0.3 0.3  360
    AttributeEnd
  WorldEnd
FrameEnd
```

Below we see two images of the box. On the left, the box has only direct illumination (the line `'LightSource "indirectlight" 2 ...'` has been commented out). On the right, the box has direct illumination and one-bounce indirect illumination.

|  |  |
|---|---|
| ![](cornell_direct.jpg) **Direct illumination** | ![](cornell_1bounce.jpg) **One-bounce indirect illumination** |

For historical reasons, this type of illumination computation is sometimes called *final gathering only*.

Changing the "maxvariation" parameter to a value larger than 0 enables interpolation of the indirect illumination. This can speed up the rendering significantly. Values for "maxvariation" in the range 0.01 to 0.02 are typical. Larger values speed up rendering but can result in splotchy artifacts.

The interpolation can only work if it gets reliable indirect illumination values at those positions where it deems it necessary to shoot rays. If the number of rays is too low, there will be too much noise in the ray-traced results, and any attempt at interpolating between those noisy values is bound to fail. As a rule of thumb, 1/"samples" should be smaller than "maxvariation". (In addition, the optional "occlusionhitsides" parameter should be left at its default value "both" for the interpolation to work.) As of PRMan 16.0, when "maxvariation" is larger than 0, PRMan will print a warning if the number of samples is too low for the given "maxvariation" or if "occlusionhitsides" isn't "both".

Another optimization is adaptive sampling of the hemisphere. As with adaptive sampling in `occlusion()`, this is turned on by default if the number of samples is at least 64. If you want to turn it off, set the optional parameter "adaptive" to 0. If "adaptive" is on and the optional parameter "minsamples" is supplied, the hemisphere will be adaptively sampled with at least "minsamples" (if "minsamples" is not supplied, "samples"/4 will be used). It is not recommended to set "minsamples" to less than one quarter of "samples". Adaptive sampling gives good speedups if the scene contains large bright and dark regions. If the scene contains a lot of small details (for example: small objects, small shadows, or high-frequency textures), adaptive sampling does not give any significant speedup.

#### 4.1   Color Bleeding and Efficient Surface Shaders {#color-bleeding-and-efficient-surface-shaders}

It is important that surface shaders do not do any view-dependent computations, such as specular reflection, if running due to a diffuse ray hit. There are two reasons for this:

1.  Light paths from the light source through specular reflection(s) to diffuse reflection is classified as a caustic path and is better computed with [photon mapping](#photon-map-global-illumination).
2.  With the radiosity cache introduced in PRMan 16.0 the computed colors are reused for other ray directions, so the colors must be view-independent.

For performance, it is important that the surface shaders (at the objects the diffuse rays hit) are as efficient as possible. It is often possible to simplify the surface shader computation considerably for diffuse ray hits. For example, one can often reduce the number of texture map lookups, reduce the accuracy of procedurally computed values, et cetera.

One very important example of this occurs for light shaders that shoot multiple rays to compute antialiased ray-traced shadows. Such antialiasing is important for directly visible objects or objects that are specularly reflected or refracted, but not necessary when we deal with diffuse reflection. (One might suspect that the same issue would apply to ray-traced reflection and refraction rays - shot by `trace()` or "illuminance" gather loops - but trace and gather already check the ray type and don't shoot any rays if the ray type is *diffuse*.)

So, when using a shader in a scene with color bleeding computations it is good shader programming style to check if the ray type is diffuse (or, in general, if "diffusedepth" is greater than 0), and to skip view-dependent calculations and use simpler, approximate computations wherever possible, and only one shadow ray for ray-traced shadows. The ray type can be checked with a call of `rayinfo("type", type)` and the diffuse ray depth can be found with a call of `rayinfo("diffusedepth", ddepth)`.

<a id="plastic-example"></a>

For example, here is the old-fashioned standard shader paintedplastic rewritten to follow these guidelines:

```
surface
paintedplasticGI( float Ks=.5, Kd=.5, Ka=1, roughness=.1;
                  color specularcolor=1;
                  string texturename = "";
                  float samples = 256, maxvar = 0.0 )
{
    normal Nf;
    vector V;
    color Ct = 1;
    uniform float sam = samples, ddepth;

    Nf = faceforward(normalize(N), I);

    rayinfo("diffusedepth", ddepth);

    // Compute view-independent part
    if (texturename != "") Ct = color texture(texturename);
    if (ddepth > 0) sam = max(sam/4, 1);
    Ci = Cs * Ct * (Ka * ambient() +
                    Kd * diffuse(Nf) +
                    Kd * indirectdiffuse(P, Nf, sam,
                                         "maxvariation", maxvar));

    // Compute view-dependent part if diffuse depth is 0
    if (ddepth == 0) {
        V = -normalize(I);
        Ci += specularcolor * Ks * specular(Nf,V,roughness);
    }

    // Deal with opacity
    Ci *= Os;
    Oi = Os;
}
```

If these rules are followed, computing color bleeding can be almost as fast as computing ambient occlusion - well, at least within a factor of two.

#### 4.2   Color Bleeding Without Surface Shaders {#color-bleeding-without-surface-shaders}

It is also possible to entirely avoid evaluating the surface shader at the diffuse ray hit points. The `indirectdiffuse()` function has an optional parameter called "hitmode" (similar to `occlusion()`'s "hitmode" parameter), that can have four possible values: "default", "primitive", "cache", and "shader". If "hitmode" is set to "primitive", the object's Cs and Os vertex variables are interpolated and used instead of running the shader. If the object has no Cs vertex variables, the object's Color attribute is used instead, and similar for Os and Opacity. If "hitmode" is set to "cache", the color and opacity is determined by looking up in a point cloud or brick map (determined by `Attribute "shade" "diffusehitcache" "file:foobar.ptc"`). If "hitmode" is "shader", the surface shader will be evaluated at the hit points. If "hitmode" is "default" then an attribute at the hit object decides: `Attribute "shade" "diffusehitmode"` can be "primitive", "cache", or "shader".

The figure below shows two examples of the use of the "hitmode" parameter with `indirectdiffuse()`. The scene consists of a ground plane and square polygon floating above it. The square has a constant shader that returns Cs. The shader on the white ground plane computes indirect diffuse. The `indirectdiffuse()` parameter "hitmode" is set to "primitive". In the image to the left, the square has no Cs vertex variables, and the Color attribute (which is green) is used. In the image to the right, the square has Cs vertex variables corresponding to black, red, green, and yellow. For this particular scene, this gives the same result as if the "hitmode" was "shader", but faster.

|  |  |
|---|---|
| ![](colorhitmode1.jpg) **No shader evaluation, using Color attribute** | ![](colorhitmode2.jpg) **No shader evaluation, using Cs vertex variables** |

In the example below the "hitmode" parameter is set to "cache", and the attribute "shade" "diffusehitcache"\`\` is set to `"file:tinnysquare.ptc"`, where `tinnysquare.ptc` is point cloud file with baked colors in channel "Cs". (A different color channel name can be specified with `Attribute "shade" "diffusehitcolorchannel" "..."`, and an opacity channel name can be specified with `Attribute "shade" "diffusehitopacitychannel" "..."`.)

![images/figures.globillum/colorhitmode3.jpg](colorhitmode3.jpg)

**No shader evaluation, using 3D point cloud texture**

------------------------------------------------------------------------

### 5   Multiple Bounces of Color Bleeding {#multiple-bounces-of-color-bleeding}

In the previous section, only one bounce of indirect diffuse light was computed. To get multiple bounces, set the trace "maxdiffusedepth" to 2 - `Attribute "trace" "int maxdiffusedepth" [2]` - or 3, or whatever the required number of bounces is. In PRMan versions before 16, this would take a very long time to render, but with the introduction of the radiosity cache, the render time is much more reasonable.

As a further optimization, it pays off to reduce the number of rays shot for diffuse depths greater than 0. An example of this is shown in the [paintedplasticGI](#plastic-example) shader presented above. With this optimization, computing two bounces typically only increases render time by around 10-20%. Computing three bounces adds another 10-20%, and so on.

The images below show 0, 1, 2, and 3 bounces of color bleeding with the paintedplasticGI shader. The images were rendered with 800x800 pixels on an 8-core machine.

|  |  |
|---|---|
| ![](box_paintedplastic0.jpg) **Direct illumination (6 sec)** | ![](box_paintedplastic1.jpg) **One bounce (37 sec)** |
| ![](box_paintedplastic2.jpg) **Two bounces (41 sec)** | ![](box_paintedplastic3.jpg) **Three bounces (50 sec)** |

------------------------------------------------------------------------

### 6   Photon Map Global Illumination {#photon-map-global-illumination}

An alternative way of getting multiple bounces is using photon maps. With the photon map method we get multiple bounces essentially for free, since they are precomputed in the photon map; only the last bounce to the eye is expensive (as above). Furthermore, it is often the case that rendering using lookups in a global photon map is faster than computing color bleeding without the photon map. This is because the photon map lookups save us the time spent evaluating the (possibly ray-traced) shadows at the ray hit points.

#### 6.1   Generating the Global Photon Map {#generating-the-global-photon-map}

Generating the global photon map is very similar to the generation of a caustic photon map (described in the separate application note [Caustics in PRMan](/references/pixars-renderman/rispec-33/appnotes/prman-20/caustics/)).

Photon maps are generated in a separate photon pass before rendering. To switch PRMan from normal rendering mode to photon map generation mode the hider has to be set to "photon". For example:

```
Hider "photon" "emit" 300000
```

The total number of photons emitted from all light sources is specified by the "emit" parameter to the photon hider. PRMan will automatically analyze the light shaders and determine how large a fraction of the photons should be emitted from each light. Bright lights will emit a larger fraction of the photons than dim lights.

The name of the file that the global photon map should be stored in is specified by a "globalmap" attribute. For example:

```
Attribute "photon" "globalmap" "cornell.gpm"
```

If no "globalmap" name is given, no global photon map will be stored. (It is possible to generate global photon maps and caustic photon maps at the same time: just specify both "globalmap" and "causticmap" attributes. We're not doing that in the following examples to avoid potential confusion.)

To emit the photons, the light sources are evaluated and photons are emitted according to the light distribution of each light source. This means that, for example, "cookies", "barn doors", and textures in the light source shaders are taken into account when the photons are emitted. The light sources are specified as usual. For example:

```
LightSource "cosinelight_rts" 1 "from" [0 0.999 0] "intensity" 4
```

(There are currently some limitations on the distance falloff for light sources: point lights and spot lights must have quadratic falloff, solar lights must have no falloff. This is because photons from a point or spot light naturally spread out, so that their densities have a quadratic falloff, and photons from solar lights are parallel, so they inherently have no falloff. We might implement a way around this in a future version of PRMan.)

When a photon has been emitted from a light, it is scattered (i.e. reflected and transmitted) through the scene. What happens when a photon hits an object depends on the shading model assigned to that object. All photons that hit a diffuse surface are stored in the global photon map - it doesn't matter whether the photon came from a light source, a specular surface, or a diffuse surface. Photons are not stored on surfaces with no diffuse component, though. The photon will be absorbed, reflected or transmitted according to the shading model and the color of the object. The shading model is set by an attribute:

```
Attribute "photon" "shadingmodel" ["matte"|"translucent"|"chrome"|"glass"|"water"|"transparent"|"refractive:ior=..."|"dielectric"|"pointcloud:..."|"brickmap:..."|"absorbing"]
```

Currently, *matte*, *translucent*, *chrome*, *glass*, *water*, *transparent*, *refractive* (with an explicit index of refraction), *dielectric*, and *absorbing* are the built-in shading models used for photon scattering. These shading models use the color of the object (but opacity is ignored). If the color is set to `[0 0 0]` photons that hit the object will not be scattered. The *pointcloud* and *brickmap* shading models look up the diffuse and specular colors in a file. The *absorbing* shading model neither stores nor scatters photons, independent of the color. (In the future, regular surface shaders will also be able to control photon scattering. Regular shaders are of course more flexible, but will be less efficient than these built-in shading models.)

Let's look at an example that puts all this together. A simple RIB file describing photon map generation in the same matte box with two spheres looks like this:

```
FrameBegin 1
  Hider "photon" "emit" 300000
  Format 512 512 1   # not necessary but makes ptviewer able to display nicer
  Projection "perspective" "fov" 30   # ditto
  Translate 0 0 5

  WorldBegin
    LightSource "cosinelight_rts" 1 "from" [0 0.999 0] "intensity" 4

    Attribute "photon" "globalmap" "cornell.gpm"
    Attribute "trace" "maxspeculardepth" 5
    Attribute "trace" "maxdiffusedepth" 5

    # Matte box
    AttributeBegin
      Attribute "photon" "shadingmodel" "matte"
      Color [0.8 0 0]
      Polygon "P" [ -1 1 -1  -1 1 1  -1 -1 1  -1 -1 -1 ]   # left wall
      Color [0 0 0.8]
      Polygon "P" [ 1 -1 -1  1 -1 1  1 1 1  1 1 -1 ]   # right wall
      Color [0.8 0.8 0.8]
      Polygon "P" [ -1 -1 1  1 -1 1  1 -1 -1  -1 -1 -1 ]   # floor
      Polygon "P" [ -1 1 -1  1 1 -1  1 1 1  -1 1 1 ]   # ceiling
      Polygon "P" [ -1 1 1  1 1 1  1 -1 1  -1 -1 1 ]   # back wall
    AttributeEnd

    # Back sphere (chrome)
    AttributeBegin
      Attribute "photon" "shadingmodel" "chrome"
      Translate -0.3 -0.7 0.3
      Sphere 0.3  -0.3 0.3  360
    AttributeEnd

    # Front sphere (matte)
    AttributeBegin
      Attribute "photon" "shadingmodel" "matte"
      Translate 0.3 -0.7 -0.3
      Sphere 0.3  -0.3 0.3  360
    AttributeEnd
  WorldEnd
FrameEnd
```

A photon map is a special kind of point cloud file (the data at each point are photon power, photon incident direction, and now also the diffuse surface color) and can be displayed with the interactive point cloud display application `ptviewer`. `ptviewer` can display photon maps (and other point clouds files) in three modes: points, normals, or disks. `ptviewer` is very useful for navigating around the photon map (rotate, zoom, etc.) to gain a better understanding of the photon distribution.

The photon powers in the photon map `cornell.gpm` are shown below (displayed with `ptviewer -multiply 10000` since the stored photon powers are very dim):

![images/figures.globillum/cornell_photons.gif](cornell_photons.gif)

Note that the color of each photon is the color it has as it hits the surface, i.e. before surface reflection can change its color. Also note that photons are only deposited on diffuse surfaces; there are no photons on the chrome sphere.

#### 6.2   Precomputing Radiosities {#precomputing-radiosities}

In the next step, the radiosity value is computed at all photon positions. Each of these radiosity values are estimated from the density and power of the nearest photons, and the stored diffuse surface color. This is done using the `ptfilter` program:

```
ptfilter -photonmap -nphotons 100 cornell.gpm cornell_rad.ptc
```

`ptviewer` can show the computed radiosity values at the photon positions. Here is the radiosity point cloud:

![images/figures.globillum/cornell_rad_ptc.jpg](cornell_rad_ptc.jpg)

To make it possible for the `texture3d()` function to read these radiosity values in an efficient manner, a brick map must be constructed. This is done using the `brickmake` program:

```
brickmake cornell_rad.ptc cornell_rad.bkm
```

The brick map can be inspected using the interactive program `brickviewer`. For example, here is a snapshot of the brick map's level 2:

![images/figures.globillum/cornell_brickviewer2.jpg](cornell_brickviewer2.jpg)

#### 6.3   Rendering Global Illumination {#rendering-global-illumination}

A shader can get the global illumination color using the `texture3d()` function. For example, a surface shader might call like this:

```
success = texture3d(filename, P, N, "_radiosity", rad);
Ci = Kd * rad;
```

Here *filename* is the name of the brick map file, *P* is the position at which to estimate the global illumination, *N* is the normalized surface normal at *P*, and *irrad* is the variable that the texture lookup result is assigned to. Note that this photon map lookup gives a (rough) estimate of the total illumination at each point, so it would be wrong to add direct illumination using, for example, an illuminance loop or the diffuse function. Unfortunately, images rendered in this way have too much noise. Global photon maps simply have too much low frequency noise in them to be acceptable for direct rendering. Two examples are shown below. They use 50 and 500 photons (the `-nphotons` parameter to `ptfilter`) to estimate the illumination, respectively.

|  |  |
|---|---|
| ![](cornell_pmaplookup50.jpg) | ![](cornell_pmaplookup500.jpg) |

As these images show, increasing the number of photons used to estimate the indirect illumination decreases the noise but also blurs the illumination. In order to get crisp, noise-free images, an extraordinarily large number of photons would have to be stored in the photon map. This is not viable with current technology.

Instead, we have to use the `indirectdiffuse()` function again - similar to the previous sections. The difference is that the shader now has to look up the irradiance (with a `texture3d` call) if the max diffuse ray depth (usually 1) has been reached.

As above, the `indirectdiffuse()` function can be in a surface shader or in a light source shader. For example, we can use the following surface shader:

```
surface matte_finalgather(uniform string filename = "";
                          float Kd = 1, samples = 64, maxvariation = 0.02)
{
  color irrad = 0, radio = 0;
  normal Nn = normalize(N);
  uniform float maxddepth, ddepth;

  attribute("trace:maxdiffusedepth", maxddepth);
  rayinfo("diffusedepth", ddepth);

  if (ddepth == maxddepth) { // brick map lookup
    // Lookup in 3D radiosity texture
    texture3d(filename, P, Nn, "_radiosity", radio);
    Ci = radio;
    Oi = 1;
  } else { // shoot final gather rays
    irrad = diffuse(Nn)
          + indirectdiffuse(P, Nn, samples, "samplebase", 0.1,
                            "maxvariation", maxvariation);
    Ci = Kd * Cs * irrad;
    Ci *= Os; // premultiply opacity
    Oi = Os;
  }
}
```

Here's a RIB file for rendering the box using the radiosity brick map `cornell_rad.bkm`:

```
FrameBegin 1
  Format 400 400 1
  ShadingInterpolation "smooth"
  PixelSamples 4 4
  Display "cornell box with spheres" "it" "rgba"   # render image to 'it'
  Projection "perspective" "fov" 30
  Translate 0 0 5

  Option "limits" "brickmemory" 102400   # 100 MB brick cache

  WorldBegin
    LightSource "cosinelight_rts" 1 "from" [0 1.0001 0] "intensity" 4

    Attribute "visibility" "int diffuse" 1    # make objects visible to diffuse rays
    Attribute "visibility" "int specular" 1   # make objects visible to refl. rays
    Attribute "trace" "bias" 0.0001   # to avoid bright spot under sphere

    Sides 1

    Surface "matte_finalgather" "filename" "cornell_rad.bkm"
      "Kd" 0.8 "samples" 1024 "maxvariation" 0.02

    # Matte box
    AttributeBegin
      Color [1 0 0]
      Polygon "P" [ -1 1 -1  -1 1 1  -1 -1 1  -1 -1 -1 ]   # left wall
      Color [0 0 1]
      Polygon "P" [ 1 -1 -1  1 -1 1  1 1 1  1 1 -1 ]   # right wall
      Color [1 1 1]
      Polygon "P" [ -1 1 1  1 1 1  1 -1 1  -1 -1 1 ]   # back wall
      Polygon "P" [ -1 1 -1  1 1 -1  1 1 1  -1 1 1 ]   # ceiling
      Polygon "P" [ -1 -1 1  1 -1 1  1 -1 -1  -1 -1 -1 ]   # floor
    AttributeEnd

    # Tiny sphere indicating location of light source (~ "light bulb")
    AttributeBegin
      Attribute "visibility" "int diffuse" 0   # make light bulb invisible to rays
      Attribute "visibility" "int specular" 0   # make light bulb invisible to rays
      Attribute "visibility" "int transmission" 0   # and shadows
      Surface "constant"
      Translate 0 1 0
      Sphere 0.03  -0.03 0.03  360
    AttributeEnd

    Attribute "visibility" "int transmission" 1 # the spheres cast shadows
    Attribute "shade" "string transmissionhitmode" "primitive"

    # Left sphere (chrome)
    AttributeBegin
      Surface "mirror"
      Translate -0.3 -0.7 0.3
      Sphere 0.3  -0.3 0.3  360
    AttributeEnd

    # Right sphere (matte)
    AttributeBegin
      Translate 0.3 -0.7 -0.3
      Sphere 0.3  -0.3 0.3  360
    AttributeEnd
  WorldEnd
FrameEnd
```

Below we see two images of the box. On the left, the box has only direct illumination and one bounce of indirect illumination. On the right, the box has a full global illumination solution.

|  |  |
|---|---|
| ![](cornell_1bounce.jpg) **Single bounce global illumination** | ![](cornell_global.jpg) **Multi-bounce global illumination** |

Again, changing the "maxvariation" parameter to a value larger than 0 enables interpolation of the indirect illumination. This will typically speed up the rendering significantly.

Note that, since photon maps are generated in a separate pass, the scene used for photon map generation can be different from the rendered scene. This gives a lot of possibilities to "cheat" and alter the indirect illumination. Also, the indirect illumination computed using the photon map can be used just as a basis for the rendering - nothing prevents us from adding more direct lights for localized effects, cranking the color bleeding up or down, et cetera.

------------------------------------------------------------------------

### 7   Baking of Ambient Occlusion and Indirect Illumination {#baking-of-ambient-occlusion-and-indirect-illumination}

Sampling the hemisphere above a point is a very expensive operation, since it involves tracing many rays, potentially many shader evaluations, et cetera. To save time, we interpolate ambient occlusion and soft indirect illumination between shading points whenever possible, rather than sampling the hemisphere. To save more time, we can also reuse computed occlusion and indirect illumination from one frame to the next in animations. This is often referred to as *baking* the occlusion and indirect illumination. If the occlusion or indirect illumination doesn't change significantly on some objects during an animation, we can precompute the occlusion and indirect illumination on these objects once and for all, and use those values in all frames.

#### 7.1   Occlusion and Irradiance Point Cloud Files {#occlusion-and-irradiance-point-cloud-files}

Precomputing and reusing computed data in multiple renderings or multiple frames is useful to speed up ambient occlusion and indirect illumination (environment illumination, color bleeding, and photon map global illumination). We call such data files *occlusion point cloud files* or *irradiance point cloud files*, depending on which data they contain. There are no restrictions on the naming of these files. One convenient convention is to use the suffix ".ptc" for point cloud files. Point cloud files can be generated by the `bake3d()` function and can be read by the `texture3d()` function.

Here is a list of important things to remember when generating an occlusion or irradiance point cloud for later use in rendering of animations:

1.  It is recommended to turn off culling of hidden surfaces. This is to ensure that occlusion/irradiance is computed even on surfaces that are hidden behind other objects for the current viewpoint. This is done with `Attribute "cull" "hidden" 0`.
2.  If the baked data are to be used for other viewpoints of the visible objects, and objects have "Sides 1", turning off backface culling is recommended. Otherwise, the back sides will not be shaded, and no occlusion/irradiance values will be computed there. This is done with `Attribute "cull" "backfacing" 0`.
3.  To ensure an even distribution of irradiance data, turn view-dependent dicing off. This is done with `Attribute "dice" "rasterorient" 0`.
4.  If the baked data are to be used for other viewpoints, bringing parts that were previously outside the viewing frustum into view, the camera needs to be moved such that those parts of the scene are also visible during baking. Trying to interpolate occlusion/irradiance data from locations where the file does not have any information will give incorrect values (no occlusion and black irradiance).
5.  During the generation of the point cloud, values are written out for each shading point, so the density of the point cloud data is determined by the image resolution and shading rate.

- **Tip**

  > *Be careful about which direction the normals face when generating the occlusion and irradiance data.* If the normals face opposite when baking vs. lookup, no data will be found. Also, if the normals are unintentionally pointing inside closed objects (either because the object was modeled that way or because `faceforward()` was called), full occlusion will be computed.

- **Important**

  > *If the objects have displacements, make sure to turn on the "trace" "displacements" option.* This is necessary since the occlusion is computed using ray tracing.

Also see the section on common pitfalls and known issues in the [Baking 3D Textures](/references/pixars-renderman/rispec-33/appnotes/prman-20/baking3d/) application note; note that the issues discussed here also apply for brick maps.

##### 7.1.1   Displaying Occlusion and Irradiance Point Cloud Files {#displaying-occlusion-and-irradiance-point-cloud-files}

The interactive application `ptviewer` is helpful for navigating (rotate, zoom, etc.) around the point cloud data to gain a better understanding of the distribution and values of the occlusion and irradiance data.

Here are images of occlusion (left) and irradiance (right):

|  |  |
|---|---|
| ![](occlusion_ocf.gif) **Occlusion values (zoomed in)** | ![](cornell_icf.jpg) **Irradiance values in Cornell box (rotated)** |

------------------------------------------------------------------------

### 8   Examples {#examples}

#### 8.1   Baking and Reusing Ambient Occlusion {#baking-and-reusing-ambient-occlusion}

The following shader computes ambient occlusion values with a gather loop and bakes it using the `bake3d()` function. (It is much faster and more convenient to use the `occlusion()` function to generate ambient occlusion data than to use a gather loop as shown here. To do this, simply replace the gather loop in the bake_occ shader with a call to the `occlusion()` function.)

```
surface
bake_occ(string filename = "", displaychannels = "", coordsys = "";
         float samples = 64)
{
  normal Nn = normalize(N);

  // Compute occlusion at P (it would be more efficient to call occlusion())
  float hits = 0;
  gather ("illuminance", P, Nn, PI/2, samples, "distribution", "cosine") {
    hits += 1;
  }
  float occ = hits / samples;

  // Bake occlusion in point cloud file (in 'coordsys' space)
  bake3d(filename, displaychannels, P, Nn, "coordsystem", coordsys,
         "_occlusion", occ);

  // Set Ci and Oi
  Ci = (1 - occ) * Cs * Os;
  Oi = Os;
}
```

The following is a simple RIB file for generating three occlusion point cloud files: `wall.ptc`, `floor.ptc`, and `hero.ptc`.

```
FrameBegin 0

  Format 300 300 1
  ShadingInterpolation "smooth"
  PixelSamples 4 4
  Display "bake_occ" "it" "rgba"
  Projection "perspective" "fov" 30
  Translate 0 0 5

  DisplayChannel "float _occlusion"

  WorldBegin

    ShadingRate 4   # to avoid too many points in point cloud file
    Attribute "cull" "hidden" 0   # to ensure occl. is comp. behind objects
    Attribute "cull" "backfacing" 0 # to ensure occl. is comp. on backsides
    Attribute "dice" "rasterorient" 0   # view-independent dicing
    Attribute "visibility" "int diffuse" 1   # make objects visible to rays
    Attribute "visibility" "int specular" 1   # make objects visible to rays

    # Wall
    AttributeBegin
      Surface "bake_occ" "filename" "wall.ptc" "displaychannels" "occlusion"
        "samples" 1024
      Polygon "P" [ -1 1 1  1 1 1  1 -1.1 1  -1 -1.1 1 ]
    AttributeEnd

    # Floor
    AttributeBegin
      Surface "bake_occ" "filename" "floor.ptc" "displaychannels" "occlusion"
        "samples" 1024
      Polygon "P" [ -0.999 -1 1  0.999 -1 1  0.999 -1 -0.999  -0.999 -1 -0.999]
    AttributeEnd

    # "Hero character": cylinder, cap, and sphere
    AttributeBegin
      Translate -0.3 -1 0   # this is the local coord sys of the "hero"
      CoordinateSystem "hero_coord_sys0"
      Surface "bake_occ" "filename" "hero.ptc" "displaychannels" "_occlusion"
        "coordsys" "hero_coord_sys0" "samples" 1024
      AttributeBegin
        Translate 0 0.3 0
        Scale 0.3 0.3 0.3
        ReadArchive "nurbscylinder.rib"
      AttributeEnd
      AttributeBegin
        Translate 0 0.6 0
        Rotate -90 1 0 0
        Disk 0 0.3 360
      AttributeEnd
      AttributeBegin
        Translate 0 0.9 0
        Sphere 0.3 -0.3 0.3 360
      AttributeEnd
    AttributeEnd

  WorldEnd
FrameEnd
```

Running this RIB file produces the image and three point cloud files shown below. Note that the images show the occlusion (white meaning full occlusion, black meaning no occlusion) while the image is rendered using *1 minus occlusion*.

|  |  |
|---|---|
| ![](baking_irradcache0.gif) **Rendered Image** | ![](floor_ocf.gif) **floor.ocf** |
| ![](wall_ocf.gif) **wall.ocf** | ![](hero_ocf.gif) **hero.ocf** |

Next, we want to reuse as much of these occlusion data as possible in an animation where the camera moves and the "hero character" (the cylinder with a sphere on top of it) moves to the right. The back wall is static and the "true" occlusion changes so little that we can reuse the occlusion baked in `wall.ocf`. The "hero" moves perpendicular to the wall and ground plane, and deforms a bit. His occlusion (in `hero.ocf`) can also be reused without introducing too much of an error. It is only the floor's occlusion that cannot be reused: moving the hero changes the occlusion on the floor too much - reusing the baked occlusion would leave a black occluded spot on the ground at the place where the hero initially was.

Creating brick maps of the occlusion data for the wall and hero is done using the `brickmake` program:

```
brickmake wall.ptc wall.bkm
brickmake hero.ptc hero.bkm
```

The read_occ shader reads these data with the `texture3d()` function:

```
surface
read_occ(string filename = "", coordsys = "")
{
  normal Nn = normalize(N);
  float occ = 0;

  // Read occlusion from brick map file (in 'coordsys' space)
  texture3d(filename, P, Nn, "coordsystem", coordsys,
            "_occlusion", occ);

  // Set Ci and Oi
  Ci = (1 - occ) * Cs * Os;
  Oi = Os;
}
```

The read_occ shader can be used if the objects undergo rigid transformations. For deforming objects, it is simple to write a similar shader (called read_occ_Pref) that reads the occlusion values at reference points. The only difference from the previous shader is that Prefs are passed in as a shader parameter (`varying point Pref = (0,0,0)`) and Pref is used instead of P in the `texture3d()` lookup. The read_occ_Pref shader is useful for reusing occlusion values on deforming objects with reference points.

Here is the RIB file for the same scene with the camera moved and the hero character moved and deformed.

```
FrameBegin 3

  Format 300 300 1
  PixelSamples 4 4
  ShadingInterpolation "smooth"
  Display "read_occ" "it" "rgba"
  Projection "perspective" "fov" 30
  Translate 0 0 5
  Rotate -20 1 0 0

  DisplayChannel "float _occlusion"

  WorldBegin

    Attribute "visibility" "int diffuse" 1
    Attribute "visibility" "int specular" 1
    Sides 1

    # Wall
    AttributeBegin
      Surface "read_occ" "filename" "wall.bkm"
      Polygon "P" [ -1 1 1  1 1 1  1 -1 1  -1 -1 1 ]
    AttributeEnd

    # Floor -- no reuse here
    AttributeBegin
      Surface "bake_occ" "filename" "floor.ptc" "displaychannels" "_occlusion"
        "samples" 1024
      Polygon "P" [ -1 -1 1  1 -1 1  1 -1 -1  -1 -1 -1 ]
    AttributeEnd

    # Cylinder + cap + sphere
    AttributeBegin
      Translate 0.3 -1 0
      CoordinateSystem "hero_coord_sys3"
      Surface "read_occ" "filename" "hero.bkm"
        "coordsys" "hero_coord_sys3"
      AttributeBegin
        Surface "read_occ_Pref" "filename" "hero.bkm"
          "coordsys" "hero_coord_sys3"
        Translate 0 0.3 0
        Scale 0.3 0.3 0.3
        ReadArchive "/nurbscylinder_deformed.rib"
      AttributeEnd
      AttributeBegin
        Translate 0 0.6 0
        Rotate -90 1 0 0
        Disk 0 0.3 360
      AttributeEnd
      AttributeBegin
        Translate 0 0.9 0
        Sphere 0.3 -0.3 0.3 360
      AttributeEnd
    AttributeEnd

  WorldEnd
FrameEnd
```

The RIB file nurbscylinder_deformed contains a deformed NURBS cylinder with Pref points corresponding to the undeformed NURBS cylinder. Running this RIB file produces the image below much faster than if the occlusion values weren't reused.

![images/figures.globillum/baking_irradcache.gif](baking_irradcache.gif)

**Reuse of baked occlusion**

- **Tip**

  > *When baking ambient occlusion, it often pays off to not bake points with full occlusion.* If a point is fully occluded, we will never get to see it, no matter what the camera point and direction are. This reduces the size of the point cloud file, and can also help avoid problems on very thin walls where the inside is fully occluded but the outside is not.

#### 8.2   Baking and Reusing Indirect Diffuse Illumination {#baking-and-reusing-indirect-diffuse-illumination}

Consider again the scene with the "hero" character in a room. We'll now replace the shaders in the example above with shaders that bake and reuse irradiance instead of occlusion. We'll also add a large bright green patch to the scene. All other surfaces are white.

The shader bake_indidiff computes indirect illumination using the `indirectdiffuse()` function and bakes it using the `bake3d()` function:

```
surface
bake_indidiff(string filename = "", displaychannels = "", coordsys = "";
              float samples = 64, maxvariation = 0.02, maxdist = 1e30)
{
  normal Nn = normalize(N);
  color indidiff = 0;
  uniform float ddepth;

  rayinfo("diffusedepth", ddepth);

  if (ddepth == 0) {
    indidiff = indirectdiffuse(P, Nn, samples, "maxvariation", maxvariation,
                               "maxdist", maxdist);
    bake3d(filename, displaychannels, P, Nn, "coordsystem", coordsys,
           "_indirectdiffuse", indidiff);
  }

  Ci = indidiff * Cs * Os;
  Oi = Os;
}
```

Note that we had to take special care not to bake at the points where the indirectdiffuse rays hit, i.e. when the diffuse ray depth is 1. (This is not an issue when we're only computing ambient occlusion since occlusion does not require the evaluation of the shader at the ray hit points.)

Here is the RIB file for generating three point cloud files with irradiance data: `wall.ptc`, `floor.ptc`, and `hero.ptc`.

```
FrameBegin 0

  Format 300 300 1
  ShadingInterpolation "smooth"
  PixelSamples 4 4
  Display "bake_indidiff" "it" "rgba"
  Projection "perspective" "fov" 30
  Translate 0 0 5

  DisplayChannel "color _indirectdiffuse"

  WorldBegin

    ShadingRate 4   # to avoid too many values in point cloud file
    Attribute "cull" "hidden" 0   # to ensure occl. is comp. behind objects
    Attribute "cull" "backfacing" 0 # to ensure occl. is comp. on backsides
    Attribute "dice" "rasterorient" 0   # view-independent dicing
    Attribute "visibility" "int diffuse" 1   # make objects visible to rays
    Attribute "visibility" "int specular" 1   # make objects visible to rays

    # Bright green wall
    AttributeBegin
      Color [0 1.5 0]
      Surface "constant"
      Polygon "P" [ -1 1 -1  -1 1 1  -1 -1 1  -1 -1 -1 ]
    AttributeEnd

    # Wall
    AttributeBegin
      Surface "bake_indidiff" "filename" "wall.ptc"
        "displaychannels" "_indirectdiffuse" "samples" 1024
      Polygon "P" [ -1 1 1  1 1 1  1 -1.1 1  -1 -1.1 1 ]
    AttributeEnd

    # Floor
    AttributeBegin
      Surface "bake_indidiff" "filename" "floor.ptc"
        "displaychannels" "_indirectdiffuse" "samples" 1024
      Polygon "P" [ -0.999 -1 1  0.999 -1 1  0.999 -1 -0.999  -0.999 -1 -0.999]
    AttributeEnd

    # "Hero character": cylinder, cap, and sphere
    AttributeBegin
      Attribute "irradiance" "maxpixeldist" 5.0
      Translate -0.3 -1 0   # this is the local coord sys of the "hero"
      CoordinateSystem "hero_coord_sys0"
      Surface "bake_indidiff" "filename" "hero.ptc"
        "displaychannels" "_indirectdiffuse" "coordsys" "hero_coord_sys0"
        "samples" 1024
      AttributeBegin
        Translate 0 0.3 0
        Scale 0.3 0.3 0.3
        ReadArchive "nurbscylinder.rib"
      AttributeEnd
      AttributeBegin
        Translate 0 0.6 0
        Rotate -90 1 0 0
        Disk 0 0.3 360
      AttributeEnd
      AttributeBegin
        Translate 0 0.9 0
        Sphere 0.3 -0.3 0.3 360
      AttributeEnd
    AttributeEnd

  WorldEnd
FrameEnd
```

The images below are the rendered image along with the three generated point cloud files.

|  |  |
|---|---|
| ![](baking_indirdiff0.gif) **Rendered Image** | ![](floor_icf.gif) **floor.icf** |
| ![](wall_icf.gif) **wall.icf** | ![](hero_icf.gif) **hero.icf** |

Next we have to create a brick map representation of the irradiance values in the point clouds. This is done, again, with the `brickmake` utility:

```
brickmake wall.ptc wall.bkm
brickmake hero.ptc hero.bkm
```

Finally we are ready to reuse the baked irradiance values. Here is a shader that calls the `texture3d()` function.

```
surface
read_indidiff(string filename = "", coordsys = "")
{
  normal Nn = normalize(N);
  color indidiff = 0;

  // Read indirect diffuse from brick map file (in 'coordsys' space)
  texture3d(filename, P, Nn, "coordsystem", coordsys,
            "_indirectdiffuse", indidiff);

  // Set Ci and Oi
  Ci = indidiff * Cs * Os;
  Oi = Os;
}
```

It is simple to write a similar shader using Pref points (for the deformed cylinder).

The following is the scene description for re-rendering the scene from a different camera viewpoint and with the "hero" moved away from the bright green patch. We reuse the baked irradiance on the wall and "hero" but cannot reuse the irradiance on the floor since the dark spot would be in the wrong place.

```
FrameBegin 3

  Format 300 300 1
  PixelSamples 4 4
  ShadingInterpolation "smooth"
  Display "read_indidiff" "it" "rgba"
  Projection "perspective" "fov" 30
  Translate 0 0 5
  Rotate -20 1 0 0

  DisplayChannel "color _indirectdiffuse"

  WorldBegin

    Attribute "visibility" "int diffuse" 1
    Attribute "visibility" "int specular" 1

    # Bright green wall
    AttributeBegin
      Color [0 1.5 0]
      Surface "constant"
      Polygon "P" [ -1 1 -1  -1 1 1  -1 -1 1  -1 -1 -1 ]
    AttributeEnd

    # Wall
    AttributeBegin
      Surface "read_indidiff" "filename" "wall.bkm"
      Polygon "P" [ -1 1 1  1 1 1  1 -1.1 1  -1 -1.1 1 ]
    AttributeEnd

    # Floor -- no reuse here
    AttributeBegin
      Surface "bake_indidiff" "filename" "floor.ptc"
        "displaychannels" "_indirectdiffuse" "samples" 1024
      Polygon "P" [ -1 -1 1  1 -1 1  1 -1 -1  -1 -1 -1 ]
    AttributeEnd

    # Cylinder + cap + sphere
    AttributeBegin
      Translate 0.3 -1 0
      CoordinateSystem "hero_coord_sys3"
      Surface "read_indidiff" "filename" "hero.bkm"
        "coordsys" "hero_coord_sys3"
      AttributeBegin
        Surface "read_indidiff_Pref" "filename" "hero.bkm"
          "coordsys" "hero_coord_sys3"
        Translate 0 0.3 0
        Scale 0.3 0.3 0.3
        ReadArchive "nurbscylinder_deformed.rib"
      AttributeEnd
      AttributeBegin
        Translate 0 0.6 0
        Rotate -90 1 0 0
        Disk 0 0.3 360
      AttributeEnd
      AttributeBegin
        Translate 0 0.9 0
        Sphere 0.3 -0.3 0.3 360
      AttributeEnd
    AttributeEnd

  WorldEnd
FrameEnd
```

Here is the resulting image:

![images/figures.globillum/baking_indirdiff.gif](baking_indirdiff.gif)

**Reuse of baked irradiance**

Note that the green irradiance on the "hero" is actually too bright and wraps around the cylinder and sphere too far, since he is now much further away from the bright green patch than when the irradiance was computed. It is a matter of judgment whether this is acceptable. A simple adjustment is to decrease the weight of the irradiance on the "hero". The amount that the green illumination wraps around the cylinder and sphere would still be wrong, but that may be less objectionable than the incorrect brightness.

#### 8.3   Baking Occlusion for a Camera Fly-through {#baking-occlusion-for-a-camera-fly-through}

If we want to render an animation where the camera flies over a scene or zooms in or out, we need different densities of occlusion/irradiance data in different parts of the scene. This can be accomplished by generating point cloud files for a few key frames, and then creating a single brick map from all of the point cloud files (using `brickmake`).

Here is an example of three occlusion files computed for three different camera positions in a dragon scene.

|  |
|---|
| ![](dragons1_ocf.gif) **Occlusion for keyframe 1 (dragons1.ptc)** |
| ![](dragons2_ocf.gif) **Occlusion for keyframe 2 (dragons2.ptc)** |
| ![](dragons3_ocf.gif) **Occlusion for keyframe 3 (dragons3.ptc)** |

These occlusion point cloud files can then be merged into one brick map using the `brickmake` program:

```
brickmake dragons1.ptc dragons2.ptc dragons3.ptc dragonsall.bkm
```

In the combined file, the occlusion data are dense where they need to be, and sparse elsewhere. An entire animation can be rendered with this combined occlusion brick map. Rendering the frames is fast, since no new occlusion is computed; it is just looked up in the brick map file.

The same approach can be used for baking irradiance for a fly-through.

- **Note**

  > Point cloud files can be quite big. However, gzip compression works really well on these files: the file sizes are typically reduced by 75-90%. `prman`, `brickmake`, and `ptviewer` can read gzipped files directly.

------------------------------------------------------------------------

### 9   Frequently Asked Questions {#frequently-asked-questions}

**Q:** *Which global illumination method do you recommend?*

> **A:** We used to recommend using multi-pass methods such as baking the direct illumination or photon mapping. But with the multiresolution radiosity cache introduced in PRMan 16.0 it is just as efficient, and much easier, to just increase the max diffuse depth as described [above](#multiple-bounces-of-color-bleeding).

**Q:** *The ambient occlusion (or indirect diffuse illumination) looks splotchy. What parameters can I change to make this go away?*

> **A:** First increase the number of samples until it doesn't seem to decrease the splotches. Then decrease the "maxvariation" parameter until the splotches disappear. (Optional last step: try to decrease the number of samples a bit to see if the splotches reappear.)

**Q:** *I'm computing ambient occlusion (or indirect diffuse illumination) on a displaced surface. The ambient occlusion (or indirect diffuse illumination) looks really strange and splotchy. Is there something I need to do?*

> **A:** Make sure that the attribute "trace" "displacements" is on. (The default is "off".) The `occlusion()` and `indirectdiffuse()` functions use ray tracing, and if the objects are displaced, the ray tracing needs to take the displacements into account. (This does not apply if you are just reading baked occlusion or irradiance from a brick map - in that case ray tracing is not used.)

**Q:** *My point cloud files are really huge. Is there any way to make them smaller?*

> **A:** Gzip compression works really well on these files; the file sizes are typically reduced by 75-90%. `prman`, `brickmake`, and `ptviewer` can read gzipped files directly.

**Q:** *When rendering baked ambient occlusion or indirect diffuse illumination using* `texture3d()`, *are the attributes "irradiance" "maxerror" and "irradiance" "maxpixeldist" used for anything?*

> **A:** No. Since all occlusion and indirect diffuse information is read from the brick map file, maxerror and maxpixeldist are ignored.

**Q:** *What is the difference between a caustic photon map and a global photon map?*

> **A:** The caustic photon map only contains photons that hit a diffuse surface coming from a specular surface. The global photon map contains all photons that hit a diffuse surface (no matter where they came from). So if both maps are generated at the same time for a given scene, the photons in the caustic photon map are a subset of the photons in the global photon map.

**Q:** *I'm using a global photon map, but my picture shows no indirect illumination. Why?*

> **A:** First check that the global photon map has the right name and actually has photons in it. Inspect the photon map with `sho` or `ptviewer`. Also make sure that the surfaces where the indirect illumination should come from have a globalmap attribute. Note that photons from point and spot lights inherently have a square falloff. So if the lights you use for direct illumination have linear or no falloff, the indirect illumination can be very dim compared to the direct illumination.

------------------------------------------------------------------------

### 10   More Information {#more-information}

More information about ambient occlusion can be found in:

- Hayden Landis.

  *Production-ready global illumination.*

  In SIGGRAPH 2002 Course Note 16, pages 87-102.

More information about the photon map method can be found in:

- Henrik Wann Jensen.

  *Realistic Image Synthesis using Photon Mapping.*

  A K Peters, 2001.

- Henrik Wann Jensen, Frank Suykens, Per Christensen, and Toshi Kato.

  *A Practical Guide to Global Illumination using Photon Mapping.*

  SIGGRAPH 2002 Course Note 43.

- Per Christensen and Dana Batali.

  *An Irradiance Atlas for Global Illumination in Complex Production Scenes.*

  Rendering Techniques '04 (Proceedings of the Eurographics Symposium on Rendering 2004), pp. 133-141.

Information about PRMan's ray tracing functionality can be found in the [Ray-Traced Shading](/references/pixars-renderman/rispec-33/appnotes/prman-20/ray-traced-shading/) application note. More details about PRMan's 3D baking approach can be found in the [Baking 3D Textures](/references/pixars-renderman/rispec-33/appnotes/prman-20/baking3d/) application note. PRMan's caustic rendering (which also uses the photon map method) is described in the [Caustics](/references/pixars-renderman/rispec-33/appnotes/prman-20/caustics/) application note.

------------------------------------------------------------------------

### 11   Known Limitations {#known-limitations}

- Photon tracing can not be done in parallel at this time.
- Photon tracing can not be done using `netrender` at this time.
