/* GitHub #512: the shape of #511's gel511_uniform run: a uniform array with an initialiser that a gather() output makes varying. The stores of the
 * initialiser were compiled before the array became varying and used a uniform index into it (a crash under .rslo). Ci = (hits, misses, ca[1].r): the rays
 * miss, so the array keeps its initial 7 (and ca[0] is untouched, 100 is added otherwise). */
surface tex512_gather(float samples = 4)
{
    uniform color ca[2] = {color 7, color 7};
    float hits = 0, misses = 0;
    gather("illuminance", P, vector(0, 0, 1), 0, samples, "surface:Ci", ca[1]) {
        hits += 1;
    } else {
        misses += 1;
    }
    Ci = color(hits, misses, comp(ca[1], 0) + (comp(ca[0], 0) == 7 ? 0 : 100));
    Oi = 1;
}
