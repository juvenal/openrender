/* Spec 059 probe light (tests/visual/light-globals-scenes.cmake). A distant light whose Cl is the gray (w, w, w) and whose Ol is the
 * opacity (0.25, 0.5, 0.75), set inside its solar block. A surface that sums Cl * Ol over its lights reads w * (0.25, 0.5, 0.75) from
 * this light (RISpec 3.2 table 12.1: Ol is a light's opacity, seen by the surface on this light's illuminance pass). */
light lg_light_ol_a(float w = 1)
{
    solar(vector(0, 0, 1), 0) {
        Cl = color(w, w, w);
        Ol = color(0.25, 0.5, 0.75);
    }
}
