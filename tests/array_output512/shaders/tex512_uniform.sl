/* GitHub #512: an element of a UNIFORM array as the output of a texture3d() makes the array varying (a compile warning), so the value is written. Ci = (ua[0], ok, 0).
 * Pass 1 (bake = 1) writes the point cloud, pass 2 (bake = 0) reads it. */
surface tex512_uniform(uniform float bake = 0)
{
    float a = 0.25;
    uniform float ua[2] = {7, 7};
    float ok = 0;
    if (bake != 0)
        ok = bake3d("tex512_uniform.ptc", "_a", P, N, "_a", a);
    else
        ok = texture3d("tex512_uniform.ptc", P, N, "_a", ua[0]);
    Ci = color(ua[0], ok, 0);
    Oi = 1;
}
