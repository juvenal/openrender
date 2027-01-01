/* GitHub #511: the index changes inside the body. The element is chosen once, when the gather statement begins (as the actual of a
 * call is): every pass writes ca[0] and ca[1] stays 7. Ci = (ca[0].r, ca[1].r, i). */
surface gel511_index_moves(float samples = 4)
{
    color ca[2] = {color 7, color 7};
    float i = 0;
    gather("illuminance", P, vector(0, 0, 1), 0, samples, "surface:Ci", ca[i]) {
        i += 1;
    }
    Ci = color(comp(ca[0], 0), comp(ca[1], 0), i);
    Oi = 1;
}
