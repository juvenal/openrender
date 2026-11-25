---
title: "Global illumination"
---

openRender computes global illumination with photon maps and an irradiance cache, through the shadeops `photonmap()`, `indirectdiffuse()` and `occlusion()`.

## Photon maps

Photon maps are computed in a separate pass with the `photon` hider; `"emit"` sets the number of photons. `Attribute "photon" "globalmap"` saves a global photon map for the objects in scope, and `"causticmap"` a caustic map; different objects can name different maps. The caustic map stores only photons whose previous bounce was specular.

```
Hider "photon" "int emit" [1000000]
WorldBegin
Attribute "photon" "string globalmap" ["global.gpm"]
...
WorldEnd
```

A shader reads a saved map with

```
color photonmap(string map, point P [, normal N], ...)
```

| Option | Default | Meaning |
|---|---|---|
| `uniform float "estimator"` | `Attribute "photon" "estimator"` of the shaded object (100) | the number of nearest photons the estimate uses |
| `string "lookuptype"` | `"irradiance"` | the only value accepted; any other is an error |

Any other option name is an error ("Unknown parameter"). `N` is accepted but not used: the estimate takes the nearest photons around `P` whatever side they arrived from.

Caustics are made by looking up the caustic map directly, which needs many photons (see [Caustics](#caustics)). The global map is meant for the secondary bounce: when the irradiance cache computes a new sample, the global photon map of the hit object supplies the next bounce.

{{< figs >}}
{{< fig src="images/GI_photonmap.png" caption="A global photon map, looked up directly with photonmap()" >}}
{{< fig src="images/GI_photon_indirect.png" caption="indirectdiffuse() using the photon map for the secondary bounce (.slo shaders)" >}}
{{< /figs >}}

## Caustics

A caustic is light that a reflecting or refracting object focuses onto a diffuse one. The objects that focus the light need a photon shading model, set with `Attribute "photon" "string shadingmodel"`:

- `"glass"`: reflects and refracts, with an index of refraction of 1.5.
- `"water"`: the same, with an index of 1.33.
- `"dielectric"`: the same, with the index of `"float ior"`, or one per wavelength from `"float[2] iorrange"` (see [Dispersion](#dispersion)).
- `"chrome"`: a mirror; photons are only reflected.
- `"matte"` (the default) scatters photons diffusely.
- `"transparent"` is meant to let photons through, attenuated by the object's opacity, but at present it ends a photon's path, as `"translucent"` (not implemented) does.

The glass, water and dielectric models tint the photons they transmit by the surface colour, and chrome the photons it reflects. A receiving object names its map with `Attribute "photon" "string causticmap"`. A photon is stored there when it reaches the object right after a specular bounce, and its path ends. The receiver's surface shader in the beauty pass looks the map up with `photonmap()`. The map is shown directly, with no final gather, so it needs many photons: the image below uses 2,000,000.

`Attribute "trace" "int maxspeculardepth"` limits a photon's specular bounces (default 2). A photon crossing a solid uses two, one to enter and one to leave; raise the limit if light should also reflect inside the object.

### Closed objects with outward normals

The photon hider decides from the sign of the surface normal whether a photon enters or leaves a refracting object, and the shipped `glass` shader decides the same way. A refracting object must therefore be closed, with its normals pointing out of it. A `Sphere` already does, and so does the `teapot` model in `geometry/` since GitHub #228. Where a model's normals point inward, wrap it in `ReverseOrientation`. With inward normals the photons bend the wrong way and the caustic comes out faint and spread, with no error. Scenes written before GitHub #211 was corrected may rely on reversed normals, because the photon hider used to take the reciprocal index.

{{< figs >}}
{{< fig src="images/GI_caustic.png" caption="A glass ball on a checkered floor, lit from behind: the caustic map shows the light it focuses as a bright spot inside its shadow" >}}
{{< /figs >}}

## Dispersion

`Option "hider" "int samplespectrum" [1]` gives each photon one wavelength of the visible spectrum. The `"dielectric"` model then refracts it with an index interpolated between the two values of `"iorrange"`: the first at the red end, the second at the blue end. `"ior"` sets both values to one index, and the glass and water models use one index for every wavelength, so they do not disperse.

Only the photon pass disperses. The `glass` shader traces with one index, so in the image below the prism itself shows no colour, and the spectrum reaches the floor through the caustic map. A wide beam overlaps its colours back into white, so the prism is lit by a narrow spotlight from far away.

{{< figs >}}
{{< fig src="images/GI_dispersion.png" caption="A glass prism with iorrange [1.4 1.8] splits a narrow beam into two spectra on the floor; a glass ball beside it focuses a second spotlight" >}}
{{< /figs >}}

## Irradiance and occlusion

```
color indirectdiffuse(point P, normal N, float numSamples, ...)
float occlusion(point P, normal N, float numSamples, ...)
```

Both either interpolate nearby cached samples or compute a new one. A new sample traces `numSamples` probe rays over the hemisphere above `N`; no shader runs at the hits.

- `occlusion()` only records which probe rays hit something.
- `indirectdiffuse()` also estimates, at each hit, the global photon map of the object it hit (`Attribute "photon" "globalmap"`), scaled by that object's colour. A hit on an object with no global map adds no light. This photon-map lookup per hit makes `indirectdiffuse()` cost more than `occlusion()`.

Under the interpreter (`.rslo` shaders), `indirectdiffuse()` traces no probe rays at present (GitHub #173); `.slo` shaders do.
{.warn}

A probe ray that hits nothing adds the `"environmentmap"` lookup in its direction, or `"environmentcolor"` when there is no map.

Optional parameters, the same for both calls:

| Option | Default | Meaning |
|---|---|---|
| `"maxerror"` | `Attribute "irradiance" "maxerror"` (0.6) | how far a cached sample may be reused; 0 computes a new sample at every point |
| `"maxpixeldist"` | `Attribute "irradiance" "maxpixeldist"` (20) | caps a sample's reuse radius, counted in micropolygon sizes |
| `"handle"` | `Attribute "irradiance" "handle"` (none) | the cache file |
| `"filemode"` | `Attribute "irradiance" "filemode"` (`"w"`) | how the cache file is used (below) |
| `"coordsystem"` | `"world"` | the space the cache is stored in |
| `"bias"` | `Attribute "trace" "bias"` | the offset of the probe rays' start |
| `"maxdist"` | infinite | the length of the probe rays |
| `"samplebase"` | 1 | the jitter of the probe rays' origins |
| `"label"` | `""` | the label of the probe rays |
| `"coneangle"` | 0 | accepted, but not used: the probes cover the whole hemisphere (GitHub #98) |
| `"environmentmap"` | none | an environment map for the rays that hit nothing |
| `"environmentcolor"` | black | the colour of the rays that hit nothing, when there is no map |
| `"maxBrightness"` | 1 | `indirectdiffuse()` only: a photon-map estimate brighter than this is scaled down to it |
| `"pointbased"`, `"filename"`, `"maxsolidangle"` (0.05) | | the point-based form (see [Point-based GI](/manual/reference/point-based-gi)) |

A varying parameter with any other name is an output. The cache holds three: `"irradiance"` (color), `"occlusion"` (float) and `"environmentdir"` (vector, the average direction of the rays that hit nothing). A name the cache does not hold is an error. A uniform parameter with an unknown name is ignored with a warning.

```
float oc;
color ic = indirectdiffuse(P, N, 256, "occlusion", oc);
```

### Cache files

`"filemode"` (or the attribute) tells the renderer what to do with the file named by `"handle"`:

| Mode | Reads the file | Adds new samples | Writes the file |
|---|---|---|---|
| `"r"` | yes | yes | no |
| `"R"` | yes | no | no |
| `"w"` | no | yes | yes |
| `"rw"` | yes | yes | yes |
| anything else | no | yes | no |

The file is written when the frame ends. With `"R"`, a point that finds no usable cached sample gets no light and full occlusion.

A single pass extrapolates and can show blocky artifacts. A second pass that reuses the cache of the first removes them; the cache file is set with `Attribute "irradiance" "handle"` and `"filemode"` (see [Attributes](/manual/reference/attributes)).

{{< figs >}}
{{< fig src="images/GI_occlusion_pass1.png" caption="First pass: extrapolated cache samples look blocky" >}}
{{< fig src="images/GI_occlusion_pass2.png" caption="Second pass, reusing the cache of the first" >}}
{{< /figs >}}

The shader library has two lights built on these calls: `ambientocclusion` and `ambientindirect`.

{{< figs >}}
{{< fig src="images/GI_occlusion_wood.png" caption="The ambientocclusion light with a ray-traced shadowdistant light" >}}
{{< /figs >}}

## Recreate the caustic images

Each scene computes its photon map with the photon hider in its first frame, and renders the image with the raytrace hider in its second. Both use one shader of their own, `caustic_floor.sl`, which adds the caustic map to the floor's diffuse light:

```
surface caustic_floor(string causticmap = ""; float Kd = 0.8; float freq = 4)
{
    normal Nf = faceforward(normalize(N), I);
    float check = mod(floor(s * freq) + floor(t * freq), 2);
    color base = mix(color(0.75, 0.7, 0.6), color(0.45, 0.4, 0.35), check);
    Ci = Kd * base * (diffuse(Nf) + photonmap(causticmap, P, Nf, "estimator", 100));
    Oi = 1;
}
```

The caustic scene, `gi_caustic.rib`:

```
##RenderMan RIB
# Caustics: a glass ball lit from behind focuses photons onto the floor's caustic map, which the floor shader looks up directly.
# The ball is closed and its normals point out of it, as the glass, water and dielectric photon models need.
FrameBegin 1
  Hider "photon" "int emit" [2000000]
  Format 400 300 1
  Projection "perspective" "fov" 32
  Translate 0 -1 8
  Rotate -25 1 0 0
  WorldBegin
    LightSource "pointlight" 1 "intensity" [40] "from" [1.5 5 4]
    AttributeBegin
      ReverseOrientation
      Attribute "photon" "string causticmap" ["caustic.cpm"]
      Surface "matte"
      Polygon "P" [-8 0 -6  8 0 -6  8 0 10  -8 0 10]
    AttributeEnd
    AttributeBegin
      Attribute "photon" "string shadingmodel" ["glass"]
      Attribute "trace" "int maxspeculardepth" [8]
      Surface "matte"
      Translate 0 0.8 0
      Sphere 0.8 -0.8 0.8 360
    AttributeEnd
  WorldEnd
FrameEnd
FrameBegin 2
  Hider "raytrace"
  Format 400 300 1
  PixelSamples 4 4
  Display "GI_caustic.tif" "file" "rgb"
  Projection "perspective" "fov" 32
  Translate 0 -1 8
  Rotate -25 1 0 0
  WorldBegin
    LightSource "ambientlight" 1 "intensity" [0.05]
    LightSource "shadowpoint" 2 "intensity" [40] "from" [1.5 5 4] "shadowname_px" ["raytrace"]
    Attribute "visibility" "int specular" [1]
    Attribute "visibility" "int transmission" [1]
    AttributeBegin
      ReverseOrientation
      Surface "caustic_floor" "causticmap" ["caustic.cpm"]
      Polygon "P" [-8 0 -6  8 0 -6  8 0 10  -8 0 10] "st" [0 0  1 0  1 1  0 1]
    AttributeEnd
    AttributeBegin
      Color [0.6 0.6 0.65]
      Surface "matte"
      Polygon "P" [-8 0 6  8 0 6  8 6 6  -8 6 6]
    AttributeEnd
    AttributeBegin
      Surface "glass"
      Translate 0 0.8 0
      Sphere 0.8 -0.8 0.8 360
    AttributeEnd
  WorldEnd
FrameEnd
```

The dispersion scene, `gi_dispersion.rib`:

```
##RenderMan RIB
# Dispersion: a narrow, distant spotlight crosses a dielectric prism whose index runs from 1.4 (red) to 1.8 (blue); each of
# the prism's two exit faces spreads its light into a spectrum on the floor. A second spotlight sends a caustic through a glass
# sphere. Both objects are closed, with their normals pointing out of them. Each photon carries one wavelength (samplespectrum).
FrameBegin 1
  Hider "photon" "int emit" [2000000]
  Option "hider" "int samplespectrum" [1]
  Format 400 300 1
  Projection "perspective" "fov" 32
  Translate 0 -1 9
  Rotate -28 1 0 0
  WorldBegin
    # a narrow spot through the prism, from far away so its rays are nearly parallel, and one onto the sphere
    LightSource "spotlight" 1 "intensity" [150] "from" [-1.3 6 14] "to" [-1.3 1 0] "coneangle" [0.015] "conedeltaangle" [0.004]
    LightSource "spotlight" 2 "intensity" [40] "from" [1.1 4 3.5] "to" [1.1 0.8 0.2] "coneangle" [0.2] "conedeltaangle" [0.03]
    AttributeBegin
      ReverseOrientation
      Attribute "photon" "string causticmap" ["dispersion.cpm"]
      Surface "matte"
      Polygon "P" [-8 0 -6  8 0 -6  8 0 20  -8 0 20]
    AttributeEnd
    AttributeBegin
      Attribute "photon" "string shadingmodel" ["dielectric"] "float[2] iorrange" [1.4 1.8]
      Attribute "trace" "int maxspeculardepth" [8]
      Surface "matte"
      Translate -1.3 0 0
      # a triangular glass prism 2 high: its five faces wound so that the normals point out of it
      PointsPolygons [3 3 4 4 4] [2 1 0  4 5 3  1 4 3 0  2 5 4 1  0 3 5 2]
        "P" [-0.6 0 0.5  0.6 0 0.5  0 0 -0.55
             -0.6 2 0.5  0.6 2 0.5  0 2 -0.55]
    AttributeEnd
    AttributeBegin
      Attribute "photon" "string shadingmodel" ["glass"]
      Attribute "trace" "int maxspeculardepth" [8]
      Surface "matte"
      Translate 1.1 0.8 0.2
      Sphere 0.8 -0.8 0.8 360
    AttributeEnd
  WorldEnd
FrameEnd
FrameBegin 2
  Hider "raytrace"
  Format 400 300 1
  PixelSamples 4 4
  Display "GI_dispersion.tif" "file" "rgb"
  Projection "perspective" "fov" 32
  Translate 0 -1 9
  Rotate -28 1 0 0
  WorldBegin
    LightSource "ambientlight" 1 "intensity" [0.08]
    # a dim fill from the camera side, beauty pass only, so the glass objects read
    LightSource "pointlight" 4 "intensity" [40] "from" [-2 5 -6]
    # a narrow spot through the prism, from far away so its rays are nearly parallel, and one onto the sphere
    LightSource "shadowspot" 2 "intensity" [150] "from" [-1.3 6 14] "to" [-1.3 1 0] "coneangle" [0.015] "conedeltaangle" [0.004] "shadowname" ["raytrace"]
    LightSource "shadowspot" 3 "intensity" [40] "from" [1.1 4 3.5] "to" [1.1 0.8 0.2] "coneangle" [0.2] "conedeltaangle" [0.03] "shadowname" ["raytrace"]
    Attribute "visibility" "int specular" [1]
    Attribute "visibility" "int transmission" [1]
    AttributeBegin
      ReverseOrientation
      Surface "caustic_floor" "causticmap" ["dispersion.cpm"] "freq" [0]
      Polygon "P" [-8 0 -6  8 0 -6  8 0 20  -8 0 20] "st" [0 0  1 0  1 1  0 1]
    AttributeEnd
    AttributeBegin
      Color [0.6 0.6 0.65]
      Surface "matte"
      Polygon "P" [-8 0 20  8 0 20  8 8 20  -8 8 20]
    AttributeEnd
    AttributeBegin
      Surface "glass"
      Translate -1.3 0 0
      # a triangular glass prism 2 high: its five faces wound so that the normals point out of it
      PointsPolygons [3 3 4 4 4] [2 1 0  4 5 3  1 4 3 0  2 5 4 1  0 3 5 2]
        "P" [-0.6 0 0.5  0.6 0 0.5  0 0 -0.55
             -0.6 2 0.5  0.6 2 0.5  0 2 -0.55]
    AttributeEnd
    AttributeBegin
      Surface "glass"
      Translate 1.1 0.8 0.2
      Sphere 0.8 -0.8 0.8 360
    AttributeEnd
  WorldEnd
FrameEnd
```

Save the three files in an empty folder. From that folder, with `R` set to the root of a built openRender checkout, compile the shader and render both scenes:

```
R=/path/to/openrender
export SHADERS=".:$R/build/shaders"
export DISPLAYS="$R/build/src/display/file"
$R/build/src/oshader/oshader caustic_floor.sl
$R/build/src/orender/orender gi_caustic.rib
$R/build/src/orender/orender gi_dispersion.rib
```

The photon maps are written to `caustic.cpm` and `dispersion.cpm`, and the images to `GI_caustic.tif` and `GI_dispersion.tif`, in that folder.
