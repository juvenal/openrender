/* Spec 060 (US2, scenario of the volume step): an Exterior volume shader whose illuminance(P) runs the lights of the spawning surface. The axis-less form
 * gives the light N = (0, 0, 1) and the whole-sphere cone (both backends), so solar() and solar(axis, PI) take -normalize(Ns) = (0, 0, -1): rule 4.
 * Ci gains (sum of Cl, the same, number of lights / 4). */
volume shadow_cone_volume()
{
    float s = 0, n = 0;
    illuminance(P) {
        s += comp(Cl, 0);
        n += 1;
    }
    Ci += color(s, s, n / 4);
}
