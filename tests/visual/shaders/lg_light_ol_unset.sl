/* Spec 059 probe light. A distant light of gray (w, w, w) that sets no Ol: a light starts with Ol = (1, 1, 1) (RISpec 3.2, section 12.2)
 * and the surface reads that on this light's pass, so Cl * Ol is w * (1, 1, 1). On the starting tree the light starts with Ol = 0. */
light lg_light_ol_unset(float w = 1)
{
    solar(vector(0, 0, 1), 0) {
        Cl = color(w, w, w);
    }
}
