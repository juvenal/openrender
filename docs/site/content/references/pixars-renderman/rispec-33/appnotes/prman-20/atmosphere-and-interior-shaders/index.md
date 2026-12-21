---
title: "Writing Atmosphere and Interior Shaders"
draft: true
sidebar: references
weight: 49
# Pixar's text, reproduced under permission (not built until the permission is signed: draft).
---

*Pixar Animation Studios, “Writing Atmosphere and Interior Shaders”. RenderMan 20 documentation (PRMan 20.12 set), as archived on the Bournemouth University mirror, <https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/atmosphereAndInteriorShaders.html>, retrieved 21 December 2026.*

---

*March, 1997 (Revised April, 2005)*

- [Introduction](#introduction)
- [General Strategy](#general-strategy)
- [Example Shader: Smoke](#example-shader-smoke)
- [Compensating for Motion "Dragging" in Volume Shaders](#compensating-for-motion-dragging-in-volume-shaders)
- [Interior Volume Shaders](#interior-volume-shaders)
  - [Ray-Traced Interior Volume Shaders](#ray-traced-interior-volume-shaders)
  - [VPInterior Volume Shaders](#vpinterior-volume-shaders)

### Introduction {#introduction}

Starting with PhotoRealistic RenderMan 3.7, it is possible to sample lights from within a volume shader. This allows volume effects such as atmospheric haze, smoke, atmospheric shadows, etc. This Applications Note explains the general strategy for writing shaders to produce these effects, and lists a sample shader which implements a smoky appearance. It has been updated with examples for creating these effects via ray-traced or visible point shading.

------------------------------------------------------------------------

### General Strategy {#general-strategy}

The general idea behind the smoke effects is to *ray march* along the incident ray **I**, sampling illumination and accounting for atmospheric extinction. Typically, this is done with the following algorithm:

```
 /* Choose an appropriate step size for marching along the ray. */
 total_len = length(I)
     current_pos = P;
     while total_len > 0 do:
             /* sample the smoke density and light at current_pos
              * adjust Ci/Oi to add new light and extinguish due to smoke opacity.
              */
             current_pos += stepsize * normalize(-I);
             total_len -= stepsize;
     endwhile
```

Volume shaders of this type can be very expensive. The computational expense is proportional to the number of iterations of the while loop, which is determined by the step size and the length of **I**. Therefore, it is important to choose your stepsize carefully - too large a stepsize will result in banding and quantization artifacts, while too small a stepsize results in very long render times. You will probably need to carefully tune the stepsize on a scene-by-scene basis.

Also remember that atmosphere shaders bind to surfaces, just like surface or displacement shaders. So you must have an object in the background for the atmosphere shader to run. In other words, pixels with no geometry at all "behind" them will not run any atmosphere shaders.

------------------------------------------------------------------------

### Example Shader: Smoke {#example-shader-smoke}

Below is a shader that implements such a ray marching algorithm to simulate smoke. If the light sources in the scene cast shadows, you should be able to see the shadows in the smoke.

```
/**************************************************************************
 * smoke.sl
 *
 * Description:
 *    This is a volume shader for smoke.  Trapezoidal integration is
 *    used to integrate to find scattering and extinction.
 *
 * Parameters:
 *   density - overall smoke density control
 *   integstart, integend - bounds along the viewing ray direction of the
 *          integration of atmospheric effects.
 *   stepsize - step size for integration.  Note that the overall speed
 *          of this shader is inversely proportional to the stepsize.
 *   use_noise - makes the smoke noisy (nonuniform) when nonzero
 *   freq, octaves, smokevary - control the fBm of the noisy smoke
 *   lightscale - multiplier for light scattered toward viewer in volume
 *   debug - if nonzero, copious output will be sent to stderr.
 *
 **************************************************************************/


#define snoise(p) (2*noise(p)-1)


volume
smoke (float density = 60;
       float integstart = 0, integend = 1000;
       float stepsize = 0.1;
       float debug = 0;
       float use_noise = 1;
       color scatter = 1;   /* for sky, try (1, 2.25, 21) */
       float octaves = 3, freq = 1, smokevary = 1;
       float lightscale = 15;
    )
{
  point Worigin = P - I;
  vector incident = vtransform ("shader", I);
  point origin = transform ("shader", Worigin);
  vector IN, WIN;
  float tau;
  color Cv = 0, Ov = 0;           /* net color &; opacity of volume */
  color dC, dO;                   /* differential color &; opacity */
  float ss, dtau, last_dtau;
  color li, last_li, lighttau;
  color scat;
  point PP, PW, Psmoke;
  float smoke, f, i;

  float end = min (length (incident), integend) - 0.0001;

  /* Integrate forwards from the start point */
  float d = integstart + random()*stepsize;
  if (d < end) {
      IN = normalize (incident);
      WIN = vtransform ("shader", "current", IN);
      dtau = 0;
      li = 0;
      ss = min (stepsize, end-d);
      d += ss;

      while (d <= end) {
          PP = origin + d*IN;
          PW = Worigin + d*WIN;
          last_dtau = dtau;
          last_li = li;

          li = 0;
          illuminance (PW, vector(0,0,1), PI) { li += Cl; }
          if (use_noise != 0) {
              Psmoke = PP*freq;
              smoke = snoise (Psmoke);
              /* Optimize: one octave only if not lit */
              if (comp(li,0)+comp(li,1)+comp(li,2) > 0.01) {
                  f = 1;
                  for (i=1;  i < octaves;  i+=1) {
                       f *= 0.5;  Psmoke *= 2;
                       smoke += f*snoise(Psmoke);
                  }
              }
              dtau = density * smoothstep(-1,1,smokevary*smoke);
          } else dtau = density;

        /* Our goal now is to find dC and dO, the color and opacity
         * of the portion of the volume covered by this step.
         */
        tau = .5 * ss * (dtau + last_dtau);
        lighttau = .5 * ss * (li*dtau + last_li*last_dtau);

        scat = -tau * scatter;
        dO = 1 - color (exp(comp(scat,0)), exp(comp(scat,1)), exp(comp(scat,2)));
        dC = lighttau * dO;

        /* Now we adjust Cv/Ov to account for dC and dO */
        Cv += (1-Ov)*dC;
        Ov += (1-Ov)*dO;

        ss = max (min (ss, end-d), 0.005);
        d += ss;
        }
    }

  Ci = lightscale*Cv + (1-Ov)*Ci;
  Oi = Ov + (1-Ov)*Oi;
}
```

The image below was produced with this very shader.

![images/figures.20/smokeball.jpg](smokeball.jpg)

------------------------------------------------------------------------

### Compensating for Motion "Dragging" in Volume Shaders {#compensating-for-motion-dragging-in-volume-shaders}

One particular problem with volume shaders can be the appearance of motion "dragging" when using motion blur on objects in scenes with volume or atmosphere shaders.

![images/figures.rayintro/vpdrag1.jpg](vpdrag1.jpg)

A standard smokey Atmosphere shader is attached the back wall and floor in this scene. Looks pretty good.

![images/figures.rayintro/vpdrag2.jpg](vpdrag2.jpg)

If we put the back wall (only) in motion, notice how the atmosphere starts to blur too, even though visually we might like the smoke to appear fixed around the ball.

![images/figures.rayintro/vpdrag3.jpg](vpdrag3.jpg)

If the wall is moving really fast, then the dragging "artifact" becomes very apparent.

![images/figures.rayintro/vpdrag4.jpg](vpdrag4.jpg)

In the final picture, the wall is still highly motion-blurred, but now the smoke appears to be still, even though the smoke shader is still attached to the wall. This is accomplished by binding it as a [VPAtmosphere](https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/attributes.html#rivpatmosphere) to delay the shader execution until after all of the motion samples have been displaced to their final positions, rather than executing the shader at shutter-open time and smearing the results.

```
    AttributeBegin
    Attribute "identifier" "name" ["theBackWall"]
    MotionBegin [0 1]
      Translate 0 0 0
      Translate 2 0 0
    MotionEnd
    Surface "texturizer"  "string texturename" ["grid2"]
    VPAtmosphere "smoke"
    Patch "bilinear"  "P" [ 0 1 0   1 1 0  0 0 0   1 0 0 ]
    AttributeEnd
```

------------------------------------------------------------------------

### Interior Volume Shaders {#interior-volume-shaders}

#### Ray-Traced Interior Volume Shaders {#ray-traced-interior-volume-shaders}

<table>
<tbody>
<tr><td>Here's a simple scene.</td>
<td><img alt="images/figures.rayintro/interiorglass1.jpg" src="interiorglass1.jpg" />
</td>
</tr>
<tr><td><p>Here is a simple glass shader attached to the dragon. Refraction rays
are shot from the surface shader using:</p>
<pre>gather(..., &quot;volume:Ci&quot;, rfrc)</pre>
<p>The <tt>&quot;volume:&quot;</tt> directive specifies that the hit surface color should
be modified by any attached volume shaders, if they exist. For this
picture, there are no volume shaders..</p>
</td>
<td><img alt="images/figures.rayintro/interiorglass2.jpg" src="interiorglass2.jpg" />
</td>
</tr>
<tr><td><p>To make this picture the only change was in the RIB file:</p>
<pre>Interior &quot;smoke&quot;</pre>
<p>was attached to the dragon. The interior shader is then automatically
executed when a refraction ray (using <tt>&quot;volume:Ci&quot;</tt>) is traced <em>from</em>
an object that has one attached.</p>
</td>
<td><img alt="images/figures.rayintro/interiorglass3.jpg" src="interiorglass3.jpg" />
</td>
</tr>
</tbody>
</table>

#### VPInterior Volume Shaders {#vpinterior-volume-shaders}

<table>
<tbody>
<tr><td><p>Here's that dragon again. This time <tt>&quot;Opacity .4 .4 .4&quot;</tt> is applied
to it, and it is using the default surface shader.</p>
<p><em>Note that this surface shader makes no ray tracing calls.</em></p>
<p>Getting interior volumetric effects on an arbitrary object like this
used to require the surface shader on the &quot;front&quot; to find the &quot;back&quot;
analytically, as described in the first smoke example above, or by
tracing rays, as described in the second.</p>
</td>
<td><img alt="images/figures.rayintro/interiorvp1.jpg" src="interiorvp1.jpg" />
</td>
</tr>
<tr><td><p>In this second image, only an additional &quot;smoke&quot; <em>VPInterior</em> shader
has been attached to the dragon, the surface shader is still
&quot;defaultsurface&quot;. <a href="https://nccastaff.bournemouth.ac.uk/jmacey/msc/renderman/links/links/RenderMan_20/attributes.html#rivpinterior">Visible point shading</a> delays volume shader execution on this
object until all of the z-samples (front and back &quot;visible points&quot;) are
known.  Visible point shaders are automatically executed, without
requiring changes to the surface shader (like Atmospheres).</p>
<pre>AttributeBegin
Surface &quot;defaultsurface&quot;
VPInterior &quot;smoke&quot;
Opacity .4 .4 .4 # so we can see inside
ReadArchive &quot;dragon.rib&quot;
AttributeEnd</pre>
</td>
<td><img alt="images/figures.rayintro/interiorvp2.jpg" src="interiorvp2.jpg" />
</td>
</tr>
<tr><td>These volumes are computed in 3D, like atmospheres. All volume shaders
operate on an interval, along the vector &quot;<tt>I</tt>&quot;, starting at the
surface near the camera <tt>&quot;(P - I)&quot;</tt> and ending at the next surface
&quot;<tt>P</tt>&quot;.  When there are several VPInterior shaders attached to
different objects, the one associated with the interval origin is used
by default.</td>
<td><img alt="images/figures.rayintro/interiorvp3.jpg" src="interiorvp3.jpg" />
</td>
</tr>
<tr><td><img alt="images/figures.rayintro/interiorvpsph.jpg" src="interiorvpsph.jpg" />
<p>Here's a complete, simplistic example of a smoke-filled sphere using
the same technique. The smoke shader is the one used in the example
above.</p>
<p>Just as with a typical Atmosphere shader, the smoke shader will march
along the &quot;<strong>I</strong>&quot; vector towards a surface point &quot;<strong>P</strong>&quot; selected by
the renderer.  The volume shader modifies the existing <em>Ci</em> and <em>Oi</em>,
already computed by the surface shader at <strong>P</strong>, according to its
volume function.</p>
<img alt="images/figures.rayintro/interiorvpfig.jpg" src="interiorvpfig.jpg" />
<p>The difference here is that the incident vector <strong>I</strong> does not start at
the eye as it would for an Atmosphere, instead it begins with the
frontmost z-sample of the object and ends at the rear z-sample. The
object must be partially transparent (or have culling otherwise
disabled) in order for both the front and back samples to be present
in  the &quot;visible point list.&quot;</p>
</td>
<td><pre>##RenderMan RIB
FrameBegin 1
Format 400 234 1
Display &quot;spheresmoke.tiff&quot; &quot;tiff&quot; &quot;rgba&quot;
PixelSamples 5 5
Projection &quot;perspective&quot; &quot;fov&quot; [38]
Translate 0 -2 13
Rotate -20 1 0 0
WorldBegin
LightSource &quot;pointlight&quot; 1 &quot;from&quot; [3 6 -6]
&quot;float intensity&quot; [100]
AttributeBegin
Attribute &quot;identifier&quot; &quot;name&quot; [&quot;floorwall&quot;]
Surface &quot;paintedplastic&quot;
&quot;texturename&quot; [&quot;grid.tex&quot;]
Color 0.6 0.6 0.9
Scale 40 40 40
Translate -0.5 0 -0.15
Patch &quot;bilinear&quot; &quot;P&quot;
[0 0 1  1 0 1  0 0 0  1 0 0]
Translate 0 0 .25
Rotate -70 1 0 0
Patch &quot;bilinear&quot; &quot;P&quot;
[0 0 1  1 0 1  0 0 0  1 0 0]
AttributeEnd
AttributeBegin
Attribute &quot;identifier&quot; &quot;name&quot; [&quot;smokeball&quot;]
Color 1 1 1
Opacity .1 .1 .1
Surface &quot;defaultsurface&quot;
VPInterior &quot;smoke&quot; &quot;float stepsize&quot; [.25]
&quot;float freq&quot; [1.5] &quot;float octaves&quot; [1]
&quot;float smokevary&quot; [8] &quot;float density&quot; [1]
&quot;float lightscale&quot; [1]
Translate 0 3 -2
Scale 3 3 3
Sphere 1.0 -1.0 1.0 360.0
AttributeEnd
WorldEnd
FrameEnd</pre>
</td>
</tr>
</tbody>
</table>
