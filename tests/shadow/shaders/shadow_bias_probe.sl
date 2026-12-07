/* Spec 060 (FR-014, decision 2): "bias" on a shadow() call. On a traced call it has no effect (rayintro): the ray's bias is Attribute "trace" "bias",
 * so a call's "bias" of 0 and of 100 give the same pixel. On a map call it is Table 15.2's depth bias of the comparison. The map is a parameter ("raytrace"
 * for the traced form) and so is the call's bias. Ci is (float form, colour form red, number of lights / 4). */
surface shadow_bias_probe(uniform string map = "raytrace"; uniform float cbias = 0.01)
{
    float s = 0, n = 0;
    color c = 0;
    illuminance(P) {
        s += shadow(map, P, "bias", cbias);
        c += shadow(map, P, "bias", cbias);
        n += 1;
    }
    Ci = color(s, comp(c, 0), n / 4);
    Oi = 1;
}
