/*
 * vignette.sl -- imager: a vertical gradient behind the image, then a vignette.
 *
 * P is the pixel's raster position (x, y, 0), with (0.5, 0.5) at the centre of
 * the top-left pixel. The image size is passed in, so the shader needs no query.
 */
imager
vignette (color topcolor = color(0.20, 0.35, 0.65);
          color bottomcolor = color(0.85, 0.75, 0.60);
          float xresolution = 640;
          float yresolution = 480;
          float strength = 0.6)
{
    float sx = P[0] / xresolution;
    float sy = P[1] / yresolution;
    color bg = mix(topcolor, bottomcolor, sy);
    float dx = sx - 0.5;
    float dy = sy - 0.5;
    float r2 = 2 * (dx * dx + dy * dy);

    Ci = Ci + (1 - alpha) * bg;
    Ci = Ci * (1 - strength * r2);
    Oi = 1;
    alpha = 1;
}
