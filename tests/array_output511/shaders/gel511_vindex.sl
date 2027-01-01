/* GitHub #511: a varying index. The left half of the image (P.x < 0) writes ca[0], the right half ca[1]. Ci = (ca[0].r, ca[1].r, hits). */
surface gel511_vindex(float samples = 4)
{
    color ca[2] = {color 7, color 7};
    float i = (xcomp(P) > 0) ? 1 : 0;
    float hits = 0;
    gather("illuminance", P, vector(0, 0, 1), 0, samples, "surface:Ci", ca[i]) {
        hits += 1;
    }
    Ci = color(comp(ca[0], 0), comp(ca[1], 0), hits);
    Oi = 1;
}
