/* Spec 060 (FR-026): the control of shadow_samename_ab and _ba for the texture channel: texture() alone. */
surface shadow_samename_tex(uniform string map = "map.sm")
{
    float tv = texture(map, s, t);
    Ci = color(0, tv, 0.25);
    Oi = 1;
}
