/* The control of gel511_ci: a plain variable. It must give the same pixels as gel511_ci on every tree. */
surface gel511_ci_ctl(float samples = 4)
{
    color c = color 7;
    float hits = 0, misses = 0;
    gather("illuminance", P, vector(0, 0, 1), 0, samples, "surface:Ci", c) {
        hits += 1;
    } else {
        misses += 1;
    }
    Ci = color(hits, misses, comp(c, 0));
    Oi = 1;
}
