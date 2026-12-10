---
title: "Application Note #6 — Simulating Reflections in a Flat Surface"
weight: 6
sidebar: references
---

A polished floor, a mirror on a wall, the still surface of a pond: a flat reflector shows the scene as seen from a
second camera on the other side of its plane. openRender can render that reflection in two ways. It can trace it, which
takes one shader and one attribute. Or it can render the reflected scene first, store the result as a texture and have
the mirror look it up, which is how renderers without ray tracing did it and is still useful when the reflection should
be cheap, blurred or edited.

The scene below is the same for both: a grey floor in the plane y = 0, a red sphere floating over it and a blue
cylinder standing on it. The sections show the parts that matter; Appendix A writes the whole reflection-map scene.

## Ray tracing the reflection

The shipped `mirror` shader adds `Kr` times what `environment("raytrace", R)` returns, the colour seen along the
reflected direction. The one thing to remember is that an object shows up in a ray-traced reflection only if it is
visible to specular rays, and by default nothing is:

```
AttributeBegin
    Color [0.6 0.6 0.65]
    Surface "mirror" "float Ks" [0] "float Kr" [0.8]
    Polygon "P" [-3 0 -3  -3 0 3  3 0 3  3 0 -3]
AttributeEnd
Attribute "visibility" "int specular" [1]
# ... the sphere and the cylinder
```

![The floor as a ray-traced mirror](an06-raytraced.png)

This works on every camera hider (reyes, zbuffer and raytrace), the reflection is correct for any mirror shape and it shows the objects behind the camera,
which a map rendered from the camera position cannot. Its cost is a ray per shaded point, more with `"samples"` (see
[Raytraced shadows and reflections](/manual/reference/raytraced-shadows-and-reflections) and
[Visibility](/manual/reference/attributes#visibility)).

## A reflection map

For a flat mirror, the reflected view needs no second camera position. Mirroring the whole world through the plane of
the mirror and rendering it from the same camera gives, pixel for pixel, what the mirror shows: the reflection of the
point a pixel sees on the floor lands on that same pixel. The method has three steps.

**1. Render the mirrored scene.** Take the scene, leave out the mirror itself and everything behind it, and put a
mirroring transformation at the start of the world. For the plane y = 0 that is `Scale 1 -1 1`. For another plane,
concatenate the matrix that reflects through it. openRender notices that the transformation turns the scene inside out
and keeps the surfaces facing the right way. Lights declared after the mirroring are mirrored with the objects, as they
should be. The example writes RGBA, so a shader can also read from channel 3 of the texture where the reflection is
empty; the shader below uses only the colour:

```
FrameBegin 1
  Format 320 240 1
  PixelSamples 2 2
  Display "an06-reflection.tif" "file" "rgba"
  Projection "perspective" "fov" [40]
  Translate 0 0 7
  Rotate -20 1 0 0
  WorldBegin
    Scale 1 -1 1
    # ... the lights, the sphere and the cylinder, but no floor
  WorldEnd
FrameEnd
```

![The mirrored scene, rendered from the main camera](an06-reflection.png)

**2. Make a texture.** `MakeTexture` between the two frames (or `otexmake` on the command line) turns the image into a
texture:

```
MakeTexture "an06-reflection.tif" "an06-reflection.tex" "clamp" "clamp" "gaussian" 1 1
```

**3. Look it up from the mirror.** The mirror's shader projects the point it shades into the image and reads the texture
there. It needs the camera's field of view and frame aspect ratio to do it, so they are parameters, and they must match
the camera of step 1. The shader, `flatmirror.sl`:

```
surface
flatmirror (float Ka = 1, Kd = 0.1, Kr = 0.8;
            string reflname = "";
            float fov = 40, frameaspect = 1.333333)
{
    normal Nf = faceforward(normalize(N), I);
    color refl = 0;

    if (reflname != "") {
        point Pc = transform("camera", P);
        float d = 1 / tan(radians(fov) / 2);
        float sx = d * xcomp(Pc) / zcomp(Pc);
        float sy = d * ycomp(Pc) / zcomp(Pc);
        float ss, tt;

        /* The default screen window: the longer side spans -aspect..aspect,
           the shorter one -1..1 */
        if (frameaspect >= 1) {
            ss = (sx + frameaspect) / (2 * frameaspect);
            tt = (1 - sy) / 2;
        } else {
            ss = (sx + 1) / 2;
            tt = (1 / frameaspect - sy) * frameaspect / 2;
        }
        refl = color texture(reflname, ss, tt);
    }

    Oi = Os;
    Ci = Os * (Cs * (Ka * ambient() + Kd * diffuse(Nf)) + Kr * refl);
}
```

Compile it with `oshader flatmirror.sl` and bind it to the floor in the second frame:

```
Surface "flatmirror" "string reflname" ["an06-reflection.tex"] "float fov" [40] "float frameaspect" [1.333333]
Polygon "P" [-3 0 -3  -3 0 3  3 0 3  3 0 -3]
```

![The floor reading the reflection map](an06-mapped.png)

{.warn}
In a shader, openRender's `"NDC"`, `"raster"` and `"screen"` spaces are at present the same as `"camera"`:
`transform("NDC", P)` returns the camera-space point. That is why `flatmirror` projects the point itself. The shipped
`shinymetal` and `shinyplastic` shaders read a reflection map of this kind when their `envspace` parameter is `"NDC"`,
and that path does not work until the spaces are fixed (GitHub #253).

### What to watch

- **Use the same camera.** The map is only right for the camera it was rendered with: the same `Format`, `Projection`,
  `ScreenWindow` and camera transformation, and the same `fov` and `frameaspect` in the shader. `flatmirror` assumes the
  default screen window; a scene with its own `ScreenWindow` needs the shader changed to match.
- **Cut what crosses the plane.** Anything that lies partly below the mirror would show through it in the mirrored
  pass. Leave such parts out of the first pass. `ClippingPlane` is no help here: openRender applies it only to the rays
  that shaders trace, never to what the camera sees (GitHub #260).
- **Blur and resolution.** The texture lookup filters the map, and a `"blur"` parameter added to the `texture()` call
  softens the reflection for a satin finish. A map at the image's own resolution matches the image pixel for pixel.
- **Rippled surfaces.** A map can still serve a mirror that is almost flat, such as water: offset `ss` and `tt` by a
  noise pattern before the lookup. It cannot serve a curved mirror; trace those.

## Appendix A: a program that writes the scene

This C program writes the two passes of the reflection-map method into `flat-mirror.rib`, which `orender` then renders.
Calling `RiBegin(RI_NULL)` instead would render them directly (see
[Application Note #4](/references/pixars-renderman/application-notes/an-04/)).

```
#include <ri.h>

static void lights(void)
{
    RtFloat ambient = 0.15, key = 0.9;
    RtPoint from = {2, 4, -3}, to = {0, 0, 0};

    RiLightSource("ambientlight", "float intensity", &ambient, RI_NULL);
    RiLightSource("distantlight", "point from", from, "point to", to,
                  "float intensity", &key, RI_NULL);
}

static void objects(void)
{
    RtColor red = {0.8, 0.2, 0.15}, blue = {0.2, 0.35, 0.8};

    RiAttributeBegin();
        RiColor(red);
        RiSurface("plastic", RI_NULL);
        RiTranslate(-0.9, 0.8, 0.3);
        RiSphere(0.6, -0.6, 0.6, 360, RI_NULL);
    RiAttributeEnd();
    RiAttributeBegin();
        RiColor(blue);
        RiSurface("plastic", RI_NULL);
        RiTranslate(0.9, 0, -0.2);
        RiRotate(-90, 1, 0, 0);
        RiCylinder(0.35, 0, 1.4, 360, RI_NULL);
        RiDisk(1.4, 0.35, 360, RI_NULL);
    RiAttributeEnd();
}

static void camera(RtInt frame, const char *image, RtToken mode)
{
    RtFloat fov = 40;

    RiFrameBegin(frame);
    RiFormat(320, 240, 1);
    RiPixelSamples(2, 2);
    RiDisplay(image, RI_FILE, mode, RI_NULL);
    RiProjection(RI_PERSPECTIVE, "fov", &fov, RI_NULL);
    RiTranslate(0, 0, 7);
    RiRotate(-20, 1, 0, 0);
}

int main(void)
{
    RtColor grey = {0.6, 0.6, 0.65};
    RtPoint ground[4] = {{-3, 0, -3}, {-3, 0, 3}, {3, 0, 3}, {3, 0, -3}};
    RtString reflname = "an06-reflection.tex";
    RtFloat fov = 40, aspect = 320.0f / 240.0f;

    RiBegin("flat-mirror.rib");

    /* Pass 1: the world mirrored through y = 0, without the floor */
    camera(1, "an06-reflection.tif", RI_RGBA);
    RiWorldBegin();
        RiScale(1, -1, 1);
        lights();
        objects();
    RiWorldEnd();
    RiFrameEnd();

    RiMakeTexture("an06-reflection.tif", "an06-reflection.tex", RI_CLAMP, RI_CLAMP,
                  RiGaussianFilter, 1, 1, RI_NULL);

    /* Pass 2: the floor reads the reflection */
    camera(2, "an06-mapped.tif", RI_RGB);
    RiWorldBegin();
        lights();
        RiAttributeBegin();
            RiColor(grey);
            RiSurface("flatmirror", "string reflname", &reflname,
                      "float fov", &fov, "float frameaspect", &aspect, RI_NULL);
            RiPolygon(4, RI_P, (RtPointer)ground, RI_NULL);
        RiAttributeEnd();
        objects();
    RiWorldEnd();
    RiFrameEnd();

    RiEnd();
    return 0;
}
```

The RIB it writes is the first two frames of the scene the images on this page were rendered from; the third frame of
that scene is the ray-traced version.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-06" "RISpec 3.2.1" "/references/pixars-renderman/rispec-32/appnotes/an-06a" "its appendix A (3.2.1)" "/references/pixars-renderman/rispec-33/appnotes/an-06" "RISpec 3.3 draft" "/references/pixars-renderman/rispec-33/appnotes/an-06a" "its appendix A (3.3 draft)" >}}
