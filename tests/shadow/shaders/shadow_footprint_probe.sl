/* Spec 060 (FR-005): the surface-side half of the comparison with shadow_footprint_light. Over the same geometry the light's traced shadow() (read back
 * through Cl) and the surface's own (inside illuminance) must agree: Ci is (|surface - light|, surface, light). The two calls are different call sites, so
 * their samples are different draws of the same distribution: the test reads channel 0 only and allows the sampling noise of 1024 samples. */
surface shadow_footprint_probe(float samples = 1024)
{
    float s = 0, sl = 0;
    illuminance(P) {
        s += shadow("raytrace", P, "samples", samples);
        sl += 1 - comp(Cl, 0);
    }
    Ci = color(abs(s - sl), s, sl);
    Oi = 1;
}
