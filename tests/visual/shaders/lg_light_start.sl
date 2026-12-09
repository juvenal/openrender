/* Spec 059 probe light, a classic (distant) light. It folds the values it starts with into its own Cl: before the solar block
 *   s = Cl + L + Ol * 0.5
 * with Cl and L at 0 and Ol at 1 (RISpec 3.2, section 12.2 and table 12.2) is (0.5, 0.5, 0.5); a stale L or Cl left by an earlier light, or an
 * Ol of 0, changes it. The block then gives Cl = k * s, so a surface that sums Cl reads k * 0.5 per channel from one light. */
light lg_light_start(float k = 1)
{
    color s = Cl + color(comp(L, 0), comp(L, 1), comp(L, 2)) + Ol * 0.5;
    solar(vector(0, 0, 1), 0) {
        Cl = k * s;
    }
}
