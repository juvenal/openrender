/* Spec 060 (FR-019, decision 5, US4): the two deprecated spellings of a traced shadow(), inside illuminance: the map name "shadow" (the parameter, a name the
 * renderer takes for a traced call) and "sampleBase". Both keep working (the image is the one of shadow_deprecated_twin, which writes "raytrace" and "samplebase")
 * and each prints one warning per shader, however many calls and points there are. Ci is (float form, colour form red, number of lights / 4). */
surface shadow_deprecated_probe(uniform string name = "shadow")
{
    float s = 0, n = 0;
    color c = 0;
    illuminance(P) {
        s += shadow(name, P, "samples", 4, "sampleBase", 1);
        c += shadow(name, P, "samples", 4, "sampleBase", 1);
        n += 1;
    }
    Ci = color(s, comp(c, 0), n / 4);
    Oi = 1;
}
