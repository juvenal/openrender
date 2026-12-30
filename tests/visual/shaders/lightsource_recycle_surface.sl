/* GitHub #326: the second illuminance loop has another axis and cone, so the lights run again and reuse the shaded-light entries of the
 * first run. Each iteration multiplies the light's Cl by the light's own k, read with lightsource(). With (c, k) = (1, 1) and (10, 2)
 * both sums are 1 * 1 + 10 * 2 = 21 if every entry names the light whose Cl it holds; an entry that names the other light gives
 * 1 * 2 + 10 * 1 = 12. The axis -N and the angle 3.1 accept every point (a loop that keeps no light recycles nothing). */
surface lightsource_recycle_surface()
{
    float kk = 0;
    float first = 0;
    float second = 0;
    illuminance(P) { lightsource("k", kk); first += comp(Cl, 0) * kk; }
    illuminance(P, -N, 3.1) { lightsource("k", kk); second += comp(Cl, 0) * kk; }
    Ci = color(first, second, 0);
    Oi = 1;
}
