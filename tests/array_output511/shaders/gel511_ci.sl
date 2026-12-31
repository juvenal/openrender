/* GitHub #511: surface:Ci written into an element of a uniform color array. Ci = (hits, misses, ca[1].r), and 100 is added to the third
 * channel when ca[0] was disturbed. The array starts at 7. gel511_ci_ctl is the same with a plain variable. */
surface gel511_ci(float samples = 4)
{
    color ca[2] = {color 7, color 7};
    float hits = 0, misses = 0;
    gather("illuminance", P, vector(0, 0, 1), 0, samples, "surface:Ci", ca[1]) {
        hits += 1;
    } else {
        misses += 1;
    }
    Ci = color(hits, misses, comp(ca[1], 0) + (comp(ca[0], 0) == 7 ? 0 : 100));
    Oi = 1;
}
