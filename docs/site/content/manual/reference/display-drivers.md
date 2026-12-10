---
title: "Display drivers"
---

A display driver is a loadable module that receives the rendered tiles and shows or saves them. A frame can have several displays (`Display "+name" ...`), and any global or user-declared variable can be an output; if no shader sets the variable, the output is undefined. `Quantize "rgba"` and `Quantize "z"` set the quantizers of every colour and depth display; `Quantize "custom"` applies to the most recently declared display only.

## Drivers

`file` (also `tiff`, `png`, `shadow`, `zfile`)
: Writes TIFF, or PNG (see below). `"string compression"` selects `"LZW"`, `"JPEG"`, `"Deflate"` or `"none"` for TIFF; LZW can be missing from some libtiff builds. `Quantize "rgba" 0 0 0 0` writes a 32-bit floating-point (HDR) TIFF.

`framebuffer`
: Shows the image in a window over a checkerboard background (see below).

`rgbe`
: Writes a Radiance HDR picture: always high dynamic range, uncompressed.

`openexr`
: Writes OpenEXR (high dynamic range, compressed). Built only when OpenEXR is found.

`oiio`
: Writes TIFF, PNG, OpenEXR or RGBE through OpenImageIO, in a build configured with `OPENRENDER_ENABLE_OIIO` (see below).

`tsm`
: A [transparency shadow map](/manual/reference/transparency-shadow-maps), built into the renderer. It stores an opacity function per pixel, can be filtered, and can carry motion blur, depth of field and coloured or transparent shadows. The output mode is ignored; `"float threshold"` compresses it within a bounded opacity error.

    ```
    Display "name" "tsm" "mode" "float threshold" [t]
    ```

## PNG from the `file` driver

The `file` driver writes PNG when the display type is `"png"`, or when the file name ends in `.png`, unless a `"string type" "tiff"` parameter asks for TIFF:

```
Display "out.png" "file" "rgba"
Display "out.tif" "png" "rgba"
```

The first line writes PNG because of the name, the second because of the type.

- PNG holds 8 or 16 bits per sample: 16 bits when the quantize maximum is above 255, 8 bits otherwise. A display left unquantized (floating point) is written as 8 bits.
- 16-bit samples are written in the wrong byte order, so other programs read them byte-swapped (GitHub #181). The `oiio` driver writes them correctly.
- When PNG cannot hold the display (more than 4 samples, or a quantize maximum above 65535), the driver writes a TIFF instead, under the same `.png` name.

## The `oiio` driver

```
Display "beauty.exr" "oiio" "rgba"
```

The format comes from a `"string type"` parameter (`"tiff"`, `"png"`, `"openexr"` or `"rgbe"`), or else from the file name's extension (`.tif`, `.tiff`, `.png`, `.exr`, `.hdr`, `.pic`). With neither, it is an error and nothing is written.

The samples are the same as those of the built-in drivers: `Quantize`, dither, gamma and `"compression"` work the same way. Only the file is written by OpenImageIO. RGBE needs 3 or 4 samples and drops the alpha. PNG holds at most 16 bits per sample: a larger quantize maximum is an error, not a TIFF.

## Framebuffer windows

`framebuffer` shows the image while it renders. `orender -d` sends every display of a scene to the framebuffer instead of its own driver.

On macOS and Linux the driver starts a separate window program, `orender-fb`, and sends it the tiles. Later renders reuse a running `orender-fb`, and each render opens its own window. The window title shows `Rendering - <name> @ <start time>`, then `Rendering Completed - <name> @ <start time> [<duration>]` once the frame is done. The window stays open after the render until you close it.

- Linux: the window uses Wayland when `WAYLAND_DISPLAY` is set and the helper was built with Wayland, and X11 otherwise. With libdecor the Wayland window gets title-bar decorations (GNOME draws none itself). `q` or `Esc` closes the window.
- macOS: the helper is a native application.
- Windows: the driver draws into a window of its own, with no helper.

Closing the window does not stop the render. A display that is lost is not an error: the render goes on and the other displays are written.

### When no window appears

The driver reports why it has no window and renders without it:

- `openRender: framebuffer display unavailable — could not spawn orender-fb (<path>): <reason>`: the helper was not found. When `ORENDERHOME` is set, the driver runs `$ORENDERHOME/bin/orender-fb`; otherwise it looks next to the renderer, then on `PATH`.
- `openRender: framebuffer display unavailable — socket connect timed out (<path>)`: the helper started but did not answer within 5 seconds.

The helper itself prints nothing to the terminal. On Wayland it needs `XDG_RUNTIME_DIR`, where it creates the shared-memory image the compositor reads; without it no window can open.

## Writing your own driver

A display driver is a module that exports a small function table. The interface, its version rules, the parameters the renderer passes, and a complete example driver are on the [Plug-in ABI](/manual/reference/plugin-abi) page.
