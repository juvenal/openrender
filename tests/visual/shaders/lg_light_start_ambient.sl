/* Spec 059 probe light, an ambient light (no illuminate or solar block): ambient() sums its Cl. It folds its start-of-run values into Cl:
 *   Cl = k * (Cl + L + Ol * 0.5)
 * with Cl and L at 0 and Ol at 1 this is k * (0.5, 0.5, 0.5). The interpreter's ambient runner did not clear L and Cl before a light
 * (the JIT's did, GitHub #236) and no runner set Ol: after a classic light's illuminance loop an ambient light started with that light's
 * values. */
light lg_light_start_ambient(float k = 1)
{
    Cl = k * (Cl + color(comp(L, 0), comp(L, 1), comp(L, 2)) + Ol * 0.5);
}
