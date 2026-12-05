/* The same in a displacement shader. */
displacement displacement_outside()
{
    float s = shadow("raytrace", P);
    P += N * s * 0;
}
