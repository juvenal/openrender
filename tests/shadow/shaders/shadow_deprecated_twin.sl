/* Spec 060 (FR-019): shadow_deprecated_probe with the current spellings, "raytrace" and "samplebase": the same call sites, so the same draws and the same image. No warning. */
surface shadow_deprecated_twin(uniform string name = "raytrace")
{
    float s = 0, n = 0;
    color c = 0;
    illuminance(P) {
        s += shadow(name, P, "samples", 4, "samplebase", 1);
        c += shadow(name, P, "samples", 4, "samplebase", 1);
        n += 1;
    }
    Ci = color(s, comp(c, 0), n / 4);
    Oi = 1;
}
