/* GitHub #511: the same into an element of a varying array, and "ray:length" into an element of a varying float array. Ci = (hits, misses,
 * ca[0].r, plus 100 when fa[0] was disturbed, 1000 when ca[1] was, 10000 when fa[1] was NOT written: ray: outputs are written on a hit and on a miss) */
surface gel511_varying(float samples = 4)
{
    varying color ca[2] = {color 7, color 7};
    varying float fa[2] = {1, 1};
    float hits = 0, misses = 0;
    gather("illuminance", P, vector(0, 0, 1), 0, samples, "surface:Ci", ca[0], "ray:length", fa[1]) {
        hits += 1;
    } else {
        misses += 1;
    }
    Ci = color(hits, misses, comp(ca[0], 0) + 100 * (fa[0] == 1 ? 0 : 1) + (comp(ca[1], 0) == 7 ? 0 : 1000) + (fa[1] == 1 ? 10000 : 0));
    Oi = 1;
}
