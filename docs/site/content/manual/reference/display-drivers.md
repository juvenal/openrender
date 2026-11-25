---
title: "Display drivers"
---

A display driver is a loadable module that receives the rendered tiles and shows or saves them. A frame can have several displays (`Display "+name" ...`), and any global or user-declared variable can be an output; if no shader sets the variable, the output is undefined. `Quantize` applies to the most recently declared display only.

## Drivers

`file` (also `tiff`, `shadow`, `zfile`)
: Writes TIFF. `"string compression"` selects `"LZW"`, `"JPEG"`, `"Deflate"` or `"none"`; LZW can be missing from some libtiff builds. `Quantize "rgba" 0 0 0 0` writes a 32-bit floating-point (HDR) TIFF.

`framebuffer`
: Shows the image in a window over a checkerboard background.

`rgbe`
: Writes a Radiance HDR picture: always high dynamic range, uncompressed.

`openexr`
: Writes OpenEXR (high dynamic range, compressed).

`tsm`
: A [transparency shadow map](/manual/reference/transparency-shadow-maps), built into the renderer. It stores an opacity function per pixel, can be filtered, and can carry motion blur, depth of field and coloured or transparent shadows. The output mode is ignored; `"float threshold"` compresses it within a bounded opacity error.

    ```
    Display "name" "tsm" "mode" "float threshold" [t]
    ```
