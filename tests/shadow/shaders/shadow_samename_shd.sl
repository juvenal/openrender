/* Spec 060 (FR-026): the control of shadow_samename_ab and _ba for the shadow channel: shadow() alone. */
surface shadow_samename_shd(uniform string map = "map.sm")
{
    float sh = shadow(map, P);
    Ci = color(sh, 0, 0.25);
    Oi = 1;
}
