/* GitHub #511: an element and a plain variable as the same output of ONE call must hold the same value in every pass, in the hit block
 * and in the else block. The cone is wide, so every sample differs. Ci = (err, hits, misses), err = the sum of the differences
 * (the surface:Ci pair only on a hit: in the else block the hit outputs are not written, and the plain variable and the element keep their start). */
surface gel511_pair(float samples = 4)
{
    color ca[2] = {color 7, color 7};
    vector va[2] = {vector 7, vector 7};
    float fa[2] = {7, 7};
    color c = color 7;
    vector dv = vector 7;
    float fl = 7;
    float err = 0, hits = 0, misses = 0;
    gather("illuminance", P, vector(0, 0, 1), 0.4, samples,
           "surface:Ci", c, "surface:Ci", ca[1], "ray:direction", dv, "ray:direction", va[0], "ray:length", fl, "ray:length", fa[1]) {
        err += abs(comp(c, 0) - comp(ca[1], 0)) + length(dv - va[0]) + abs(fl - fa[1]);
        hits += 1;
    } else {
        err += abs(comp(c, 0) - comp(ca[1], 0)) + length(dv - va[0]) + abs(fl - fa[1]);
        misses += 1;
    }
    Ci = color(err, hits, misses);
    Oi = 1;
}
