/* GitHub #511 (compile only: a gather nested in the hit block of another does not run on master, with plain variables as well, .rslo exits 11 and .slo gives wrong values). Each gather has its own element: ca[0] and ca[1]. */
surface gel511_nested(float samples = 2)
{
    color ca[2] = {color 7, color 7};
    float hits = 0, inner = 0;
    gather("illuminance", P, vector(0, 0, 1), 0, samples, "surface:Ci", ca[0]) {
        hits += 1;
        gather("illuminance", P, vector(0, 0, 1), 0, samples, "surface:Ci", ca[1]) {
            inner += 1;
        }
    }
    Ci = color(comp(ca[0], 0), comp(ca[1], 0), hits * 10 + inner);
    Oi = 1;
}
