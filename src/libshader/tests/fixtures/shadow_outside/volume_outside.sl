/* The same in a volume shader. */
volume volume_outside()
{
    float s = shadow("raytrace", P);
    Ci = s;
}
