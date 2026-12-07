/* GitHub #276: the surface form of a ray-traced shadow is transmission(P, P + L), L pointing toward the light inside illuminance (RISpec
 * 3.2). Ci is (transmission summed over the lights, 0, number of lights / 4): 1 where the way to the light is clear, 0 where it is blocked. */
surface shadow_surface_trans_probe()
{
    color t = 0;
    float n = 0;
    illuminance(P) {
        t += transmission(P, P + L);
        n += 1;
    }
    Ci = color(comp(t, 0), 0, n / 4);
    Oi = 1;
}
