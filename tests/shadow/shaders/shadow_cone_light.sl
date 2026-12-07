/* Spec 060 (US2, FR-009 to FR-011, GitHub #274): a distant light whose cone is a parameter. `form` 0 is solar(dir, angle), 1 is solar() (no arguments).
 * Cl is 1, or with `traced` 1 it is 1 - shadow("raytrace", Ps): the light's own traced shadow, whose ray ends at Ps - L, so a light that gives L a direction
 * and a length can be seen from where an occluder shadows. `dir` zero-length is solar() by the contract. */
light shadow_cone_light(vector dir = vector (0, 0, 1); float angle = 0; float form = 0; float traced = 0)
{
    if (form == 1) {
        solar() {
            float s = 0;
            if (traced != 0)
                s = shadow("raytrace", Ps);
            Cl = color(1 - s, 1 - s, 1 - s);
        }
    }
    else {
        solar(dir, angle) {
            float s = 0;
            if (traced != 0)
                s = shadow("raytrace", Ps);
            Cl = color(1 - s, 1 - s, 1 - s);
        }
    }
}
