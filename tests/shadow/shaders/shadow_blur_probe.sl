/* Spec 060 (FR-012, US3): "sblur" and "tblur" on a shadow map lookup. One call site, whose "blur", "sblur" and "tblur" are shader parameters: two
 * scenes that differ only in these values draw the same sample stream, so their images are comparable byte for byte. A "sblur" or "tblur" of -1 is
 * "not given" (the value of "blur" applies to that direction); 0 is a blur of none, even when "blur" is given. Eight filter samples and a wide blur
 * make the value near a shadow edge depend on the jitter. Ci is (value, value, number of lights / 4). */
surface shadow_blur_probe(uniform string map = "raytrace"; uniform float blur = 0; uniform float sblur = -1; uniform float tblur = -1)
{
    float s = 0, n = 0;
    illuminance(P) {
        s += shadow(map, P, "samples", 8, "blur", blur, "sblur", sblur, "tblur", tblur);
        n += 1;
    }
    Ci = color(s, s, n / 4);
    Oi = 1;
}
