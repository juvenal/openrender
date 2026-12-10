---
title: "Dispersion"
date: 2025-12-10
---

Dispersion is light split into its colours by a refracting object, as by a prism. openRender produces it in the photon pass: each photon carries one wavelength, and a dielectric object bends it with an index of refraction that depends on that wavelength. The spectrum reaches a diffuse surface through its caustic map.

The full example, a prism and a glass ball over a floor, is in the [Dispersion](/manual/reference/global-illumination#dispersion) section of the Global illumination page, with its scene `gi_dispersion.rib`. Two settings make it work.

## One wavelength per photon

```
Hider "photon" "int emit" [2000000] "int samplespectrum" [1]
```

The `Hider` statement passes its parameters on to `Option "hider"`, so `Option "hider" "int samplespectrum" [1]`, as `gi_dispersion.rib` writes it, does the same. Without it, every photon is traced at the middle of the spectrum.

## An index for each end of the spectrum

```
Attribute "photon" "string shadingmodel" ["dielectric"] "float[2] iorrange" [1.4 1.8]
```

The first value is the index at the red end of the spectrum and the second the index at the blue end; a photon's index is interpolated between them by its wavelength. In ordinary glass blue bends more than red, so the second value is the larger. With `samplespectrum` off, every photon gets the midpoint of the two.

Only the `"dielectric"` model reads `iorrange`. `"float ior"` sets both values to the same index, and the `"glass"` and `"water"` models use one fixed index, so none of these disperses.
