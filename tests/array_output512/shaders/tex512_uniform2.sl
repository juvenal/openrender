/* GitHub #512: as tex512_uniform, with the array set by assignments (compiled as uniform stores before the channel makes the array varying) instead of an initialiser. Ci = (ua[0], ok, 0).
 * Pass 1 (bake = 1) writes the point cloud, pass 2 (bake = 0) reads it. */
surface tex512_uniform2(uniform float bake = 0)
{
    float a = 0.25;
    uniform float ua[2];
    ua[0] = 7;
    ua[1] = 7;
    float ok = 0;
    if (bake != 0)
        ok = bake3d("tex512_uniform2.ptc", "_a", P, N, "_a", a);
    else
        ok = texture3d("tex512_uniform2.ptc", P, N, "_a", ua[0]);
    Ci = color(ua[0], ok, 0);
    Oi = 1;
}
