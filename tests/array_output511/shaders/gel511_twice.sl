/* GitHub #511 (compile only): two gathers. The first makes the uniform array "ca" varying with one warning, the second finds it varying already and is
 * silent; "cb" is a second uniform array: one more warning. */
surface gel511_twice()
{
    uniform color ca[2];
    uniform color cb[2];
    float hits = 0;
    gather("illuminance", P, N, PI / 2, 4, "surface:Ci", ca[0], "surface:Ci", ca[1]) {
        hits += 1;
    }
    gather("illuminance", P, N, PI / 2, 4, "surface:Ci", ca[1]) {
        hits += 1;
    } else {
        hits += 2;
    }
    gather("illuminance", P, N, PI / 2, 4, "surface:Ci", cb[1]) {
        hits += 1;
    }
    Ci = ca[0] + cb[1] * hits;
    Oi = 1;
}
