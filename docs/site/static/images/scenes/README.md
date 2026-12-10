# Scenes for the site images

Every image under `docs/site/static/images/` was rendered by `orender` from one of these scenes, at the
master commit named below (or, without one, the commit the site design was built from). Compile the `.sl` files with `oshader` (and `oshader --jit
gi_beauty.sl`), then render from this directory with the build tree's shaders and display drivers:

```bash
SHADERS=".:$BUILD/shaders" DISPLAYS="$BUILD/src/display/file" TEXTURES=".:$SRC/textures" GEOMETRIES="$SRC/geometry" \
  ~/.claude/bin/cpujob site-images $BUILD/src/orender/orender <scene>.rib
```

Then convert each `.tif` to `.png` (`sips -s format png`).

| Scene | Images |
|---|---|
| `pointbased_killeroo.rib` | `Pointbased_killeroo` (the `killeroo` model from `geometry/`) |
| `cornell_pointbased.rib` | `Cornell_bake`, `Cornell_pointbased` |
| `reflections.rib` | `RaytraceReflections` (about 25 s) |
| `gi_occlusion.rib` | `GI_occlusion_pass1`, `GI_occlusion_pass2` (the `teapot` model; rendered with master `d67074f6`'s outward-facing `geometry/teapot.rib`, GitHub #228) |
| `gumbo_wood.rib` | `GI_occlusion_wood` (the `gumbo` model on the `wood` shader, ray-traced shadow) |
| `gi_photon.rib` | `GI_photonmap`, `GI_photon_indirect` (frame 3 runs `.slo`: under `.rslo`, `indirectdiffuse()` traces no rays, GitHub #173) |
| `gi_caustic.rib`, `caustic_floor.sl` | `GI_caustic` (a glass ball; rendered at master `71c5e440`, after GitHub #211 was corrected) |
| `gi_dispersion.rib`, `caustic_floor.sl` | `GI_dispersion` (a dielectric prism and a glass ball, `samplespectrum`; rendered at master `71c5e440`) |
| `bake2d.rib` | `bake2d_object`, `2DBake` |
| `csg-drilled-cube.rib` | `csg-drilled-cube` (Solid modelling) |
| `volume-glass-fog.rib` | `volume-glass-fog` (Interior and Exterior shaders) |
| `arealights.rib` | `arealights` (Area lights) |
| `atmosphere.rib` | `atmosphere` (Atmosphere) |
| `nurbs-trim.rib` | `nurbs-trim` (NURBS and trim curves; raytrace, see GitHub #216 for reyes) |
| `subdivision.rib` | `subdivision` (Subdivision surfaces; the `killeroo` model) |
| `blobbies.rib` | `blobbies` (Blobbies) |
| `imager-vignette.rib`, `vignette.sl` | `imager-vignette` (Imager shaders; compile `vignette.sl` first) |
| `raytraced-shadows.rib` | `raytraced-shadow-opaque`, `raytraced-shadow-opacity` (Raytraced shadows tutorial; under `images/scenes/`) |
| `soft-raytraced-shadows.rib`, `softdistant.sl` | `soft-shadow-1-sample`, `soft-shadow-64-samples` (Soft raytraced shadows tutorial; compile `softdistant.sl` first; under `images/scenes/`) |

Three images are window captures of `orender-wire` (it has no image export): `Cornell_ptc` (`cornell.ptc` from
`cornell_pointbased.rib`, the `_radiosity` channel, drawn as discs), `Bake2DPointCloud` (`sphere.ptc` from `bake2d.rib`,
the `BakeCol` channel, drawn as points) and `Cornell_brickmap` (`otexmake -texture3d cornell.ptc cornell.bm`, the
`_radiosity` channel, drawn as boxes). Open the file, pick the channel and draw mode from the Data menu, orbit, then
capture the window with `screencapture -o -l <window id>`.

The scenes' polygons are wound so that their normals point away from the visible side; the scenes wrap them in `ReverseOrientation`,
which matters for the point-based passes (the baked discs face the way the normal does).

The eight feature pages carry their own "Recreate this image" steps; each was checked by running the steps from the page alone in a clean environment, and the images came out byte-identical to these.
