/* Spec 060 (FR-012, US3): the control of shadow_blur_probe, a shadow map lookup with "blur" and no "sblur" or "tblur". It runs today and must keep running: its pixel
 * at the probed shadow edge is the starting tree's (data-model section 7: a call without the new parameters draws nothing more), and the blur has an effect there
 * (a lookup with a blur of 0 gives another image), so the equality tests of shadow_blur_probe compare images that depend on the blur. */
surface shadow_blur_ctl(uniform string map = "raytrace"; uniform float blur = 0)
{
    float s = 0, n = 0;
    illuminance(P) {
        s += shadow(map, P, "samples", 8, "blur", blur);
        n += 1;
    }
    Ci = color(s, s, n / 4);
    Oi = 1;
}
