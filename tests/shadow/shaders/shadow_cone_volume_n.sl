/* Spec 060 (US2, rule 2 of contracts/solar.md): an Exterior volume shader whose illuminance uses the cone form, illuminance(P, N, PI / 2). In an Interior or Exterior
 * step the global N is exactly (0, 0, 0) (spec 059, gotcha 48), so the light sees Ns = 0 and solar(axis, angle) and solar() take the axis, not a head-on direction.
 * The cone cos((float)PI / 2) is a hair below 0, so a light along any direction is kept. Ci gains (sum of Cl, the same, number of lights / 4). */
volume shadow_cone_volume_n()
{
    float s = 0, n = 0;
    illuminance(P, N, PI / 2) {
        s += comp(Cl, 0);
        n += 1;
    }
    Ci += color(s, s, n / 4);
}
