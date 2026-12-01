/* Spec 059 probe light. A distant light of gray (w, w, w) whose Ol is (0.5, 0.25, 0.125): the third light of the per-light sum, weights
 * 1, 2 and 4 on lg_light_ol_a, lg_light_ol_unset and this one give Cl * Ol summed over the three lights
 *   1 * (0.25, 0.5, 0.75) + 2 * (1, 1, 1) + 4 * (0.5, 0.25, 0.125) = (4.25, 3.5, 3.25),
 * and a light's Ol that leaks into another light's pass changes it. */
light lg_light_ol_b(float w = 1)
{
    solar(vector(0, 0, 1), 0) {
        Cl = color(w, w, w);
        Ol = color(0.5, 0.25, 0.125);
    }
}
