/* GitHub #257: gather() with a sample count of 0 or less (or a fraction that truncates to 0) ran one pass. The probe counts the
 * passes of the hit block and the else block and keeps an output variable, for the GatherZero257_* tests
 * (tests/visual/gatherzero-scenes.cmake):
 *
 *   Ci = (hits, misses, c.r)   hits and misses count the rays whose hit block and else block ran, c starts at 7 and is
 *                              overwritten by "surface:Ci" of a hit, so 7 means no hit block ran
 *
 * The rays leave P along +z in a narrow cone. */
surface gatherzero257_probe(float samples = 0)
{
    color c = color(7, 7, 7);
    float hits = 0, misses = 0;
    gather("illuminance", P, vector(0, 0, 1), 0.1, samples, "surface:Ci", c) {
        hits += 1;
    } else {
        misses += 1;
    }
    Ci = color(hits, misses, comp(c, 0));
    Oi = 1;
}
