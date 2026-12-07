/* Spec 060 (FR-007): a surface that sums a traced shadow() over the passes of a bound area light (spec 057): one pass per emitter sample, and on each the
 * traced call ends at the sampled emitter point. Ci is (mean shadow, the same from the colour form's red, passes / 256): 0.5 where an occluder covers
 * half of the emitter. */
surface shadow_area_probe()
{
    float s = 0, n = 0;
    color c = 0;
    illuminance(P) {
        s += shadow("raytrace", P);
        c += shadow("raytrace", P);
        n += 1;
    }
    Ci = color(s / n, comp(c, 0) / n, n / 256);
    Oi = 1;
}
