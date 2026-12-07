/* The same in an imager shader. */
imager imager_outside()
{
    Ci = shadow("raytrace", point(0, 0, 0));
}
