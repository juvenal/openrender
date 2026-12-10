---
title: "Application Note #20 — Writing Atmosphere Shaders"
weight: 20
sidebar: references
---

The standard `fog` and `depthcue` shaders blend each surface towards a background colour by its distance. Richer
atmospheres, such as smoke with varying density or fog that glows inside a spot light's beam and stays dark in the
shadows, have to look at the space along the ray, point by point. This page shows what an atmosphere shader can do in
openRender: march along the ray, ask the lights at each step, and so draw fog lit by a spot light with the shadows of the
objects cut through it.

## What is standard

`Atmosphere`, `Interior` and `Exterior` and the `volume` shader type are RISpec 3.2. A volume shader sees `P` (the end of
the ray segment), `I` (the vector along the segment, pointing at `P`), `E`, `Ci` and `Oi` (the colour and opacity coming
along the ray, which it changes), `time` and `dtime`. RISpec describes `illuminance` as a construct of surface shaders, and
`L`, `Cl` and `Ol` are not among a volume shader's variables. Gathering light from the scene's lights inside a volume shader
was an extension of PhotoRealistic RenderMan, and openRender has the same extension (see below).

In openRender:
- An `Atmosphere` shader runs after the surface shader wherever a camera ray hits an object, with `P` at the hit and `I`
  from the camera to it. See [Atmosphere](/manual/reference/atmosphere) for when it runs and the shipped `fog` and
  `depthcue`.
- `Interior` and `Exterior` shaders run on the rays that surface shaders trace, once per segment. See
  [Interior and exterior shaders](/manual/reference/interior-and-exterior-shaders).

## Marching along the ray

An atmosphere shader can walk from the camera to `P` in steps and accumulate whatever it computes at each step. Space-varying
density works: the shader below makes patchy fog from `noise()` evaluated in world space, so the patches stay put when the
camera moves. The file, `noisyfog.sl`:

```
volume noisyfog(float density = 0.2;
                float stepsize = 0.25;
                float frequency = 1;
                color fogcolor = 1)
{
    float len = length(I);
    vector dir = I / len;
    point origin = P - I;
    float n = clamp(ceil(len / stepsize), 1, 200);
    float dt = len / n;
    float trans = 1, a, i;
    color glow = 0;
    point Pw;

    for (i = 0; i < n; i += 1) {
        Pw = transform("world", origin + (i + 0.5) * dt * dir);
        a = 1 - exp(-density * 2 * noise(Pw * frequency) * dt);
        glow += trans * a * fogcolor;
        trans *= 1 - a;
    }
    Ci = trans * Ci + glow;
    Oi = trans * Oi + (1 - trans);
}
```

- `P - I` is the start of the ray, the camera's position.
- Each step absorbs a fraction `a` of what lies behind it and adds its own colour, weighted by how much of it still reaches
  the camera (`trans`).
- The number of steps sets the cost: every shaded point of every object runs the whole loop. Keep `stepsize` as large as
  the detail of the density allows, and cap the count (`200` here).
- An atmosphere runs only where a camera ray hits an object, so put a backdrop behind the scene if the fog must fill the
  frame.

## Lights inside a volume shader

openRender runs `illuminance` in `Atmosphere`, `Interior` and `Exterior` shaders, beyond RISpec 3.2. Inside the loop `L`,
`Cl` and `Ol` are those of the light being visited, as in a surface shader, and `ambient()`, `diffuse()`, `specular()`,
`phong()` and `lightsource()` work too. The lights are those that light the surface the volume belongs to: for an
`Atmosphere`, the surface the camera ray hit; for an `Interior` or `Exterior`, the surface whose shader traced the ray. A
volume shader with no lights runs the body of the loop zero times.

The lights run at the position given to `illuminance`, so a shader that calls it at each step of a march gets the light
that reaches that step, shadows included. The shader below is `noisyfog` with even density and that one change: each step
asks the lights how much light reaches it and scatters that light towards the camera. The file, `litfog.sl`:

```
volume litfog(float density = 0.15;
              float stepsize = 0.2;
              color scatter = 1)
{
    float len = length(I);
    vector dir = I / len;
    point origin = P - I;
    float n = clamp(ceil(len / stepsize), 1, 200);
    float dt = len / n;
    float trans = 1, a = 1 - exp(-density * dt), i;
    color glow = 0, Li;
    point Pstep;

    for (i = 0; i < n; i += 1) {
        Pstep = origin + (i + 0.5) * dt * dir;
        Li = 0;
        illuminance(Pstep) {
            Li += Cl;
        }
        glow += trans * a * scatter * Li;
        trans *= 1 - a;
    }
    Ci = trans * Ci + glow;
    Oi = trans * Oi + (1 - trans);
}
```

The scene is the one of [Application Note #15](/references/pixars-renderman/application-notes/an-15/), with the floor
left out so that the beam shows against the background, a black backdrop 15 units in front of the camera for the
atmosphere to run on, and

```
Atmosphere "litfog" "float density" [0.15] "float stepsize" [0.2]
```

before the geometry. The `mapspot` light traces its shadows (`"string shadowname" ["raytrace"]`), and the sphere and the
post carry `Attribute "visibility" "int transmission" [1]`, so they cut dark shafts through the lit fog.

![A sphere and a post in a spot light's beam, seen against a black backdrop through fog; the beam glows, and the sphere and the post cast dark shafts through it.](litfog.png)

- The cost is the number of steps times the number of lights, plus one shadow ray per step and light when the light
  traces its shadows, for every point the camera sees. `stepsize` and the cap on the number of steps (200 here) set it.
- Fog in front of the beam absorbs light as well as scattering it: a large `density` darkens the whole picture before the
  beam shows. Raise `scatter` instead to make the beam brighter.
- Write the loop as `illuminance(position)`, with no axis and angle: that is the form to use in an `Interior` or `Exterior`
  shader. The cone forms test the light against the shader's `N`. In an `Atmosphere` that is the hit surface's normal, so
  they select lights as they would in its surface shader. In an `Interior` or `Exterior` shader `N` is 0, and the result is
  meaningless: `illuminance(P, N, PI/4)` selects no light and `illuminance(P, N, PI/2)` selects every light.
- After the loop `L`, `Cl` and `Ol` hold the last light's values; read them only inside the loop.

## Lit fog with transparent cards

Lit fog can also be built from geometry, with a surface shader doing the gathering: a stack of transparent cards that face
the camera, each a thin slice of the fog. It needs no volume shader and no backdrop, and a point costs one shading per
card in front of it instead of a march. Each card's shader asks the lights how much light reaches its point, scatters that
light evenly, and is as opaque as one slice of fog of that thickness. Where a light's shadow falls through the stack, the
cards are dark; where its beam passes, they glow. The file, `fogcard.sl`:

```
surface fogcard(float density = 0.15;
                float spacing = 0.4;
                color scatter = 1)
{
    float a = 1 - exp(-density * spacing);
    color Li = 0;

    illuminance(P) {
        Li += Cl;
    }
    Oi = a;
    Ci = Oi * scatter * Li;
}
```

The cards are placed in camera space, 0.4 units apart from 4 to 14 units in front of the camera, each a little larger than
the view at its distance:

```
AttributeBegin
  CoordSysTransform "camera"
  Surface "fogcard" "float density" [0.15] "float spacing" [0.4]
  Polygon "P" [-2.135 -1.601 4.00  -2.135 1.601 4.00  2.135 1.601 4.00  2.135 -1.601 4.00]
  Polygon "P" [-2.349 -1.762 4.40  -2.349 1.762 4.40  2.349 1.762 4.40  2.349 -1.762 4.40]
  ...
AttributeEnd
```

The rest of the scene is the one of [Application Note #15](/references/pixars-renderman/application-notes/an-15/): its
`mapspot` light with ray-traced shadows lights a sphere and a post, which carry `Attribute "visibility" "int transmission"
[1]` so they shadow the fog. The cards carry no such attribute, so they do not shadow each other or the scene.

![A sphere and a post in a spot light's beam; the fog glows inside the cone and the sphere's shadow cuts a dark shaft through it.](fogcards.png)

- The spacing of the cards is the step size of the march. Too few cards can show as bands; more cards cost more shading.
- The cards cross the objects, and the hider sorts each card's pieces in front of or behind them, so the fog thins
  correctly where objects are near the camera.
- The light's shadow method decides the shafts: ray-traced shadows (as here) or a shadow map
  (see [Application Note #15](/references/pixars-renderman/application-notes/an-15/)).

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-20" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-20" "RISpec 3.3 draft" >}}
