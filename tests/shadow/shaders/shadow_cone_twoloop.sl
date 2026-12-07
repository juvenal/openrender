/* Spec 060 (US2, GitHub #273, research R4): two illuminance loops of different cones over the same lights, so the light the second loop sees must be the one
 * its own cone makes, not the first loop's from the light cache. Ci is (sum of Cl over loop A, the same over loop B, lights of loop A / 4). */
surface shadow_cone_twoloop(float angleA = 0.7853982; float angleB = 3.1415927)
{
    normal Nf = faceforward(normalize(N), I);
    color a = 0, b = 0;
    float n = 0;
    illuminance(P, Nf, angleA) {
        a += Cl;
        n += 1;
    }
    illuminance(P, Nf, angleB) {
        b += Cl;
    }
    Ci = color(comp(a, 0), comp(b, 0), n / 4);
    Oi = 1;
}
