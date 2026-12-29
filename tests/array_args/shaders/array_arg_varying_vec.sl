/*
 * GitHub #408 with a vector array and a float[16] (supertexmap's array_to_mx shape). The uniform arrays go to varying formals;
 * Ci = (v[1].y, m[5], m[15]) = (0.5, 6, 16) at every point.
 */
float pick(float m[16]; float k)
{
    return m[k];
}

float pickv(vector v[2])
{
    return ycomp(v[1]);
}

surface array_arg_varying_vec ()
{
    uniform float um[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    uniform vector uv[2] = {vector(0, 0, 0), vector(0.25, 0.5, 0.75)};
    Ci = color(pickv(uv), pick(um, 5), pick(um, 15));
    Oi = Os;
}
