/* GitHub #121 contract-test shader (tests/shading_contract). A producer: a surface whose parameters are wider than a float (a color, a float[20]) and than a string (a string[2]), next to the float they are asked for through. */
surface cm_fd_producer_surface(float cmfloat = 2.5; color cmcol = color(0.25, 0.5, 0.75);
                               float cmarr[20] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20}; string cmsarr[2] = {"a", "b"})
{
    Ci = color(cmfloat, 0, 0);
    Oi = 1;
}
