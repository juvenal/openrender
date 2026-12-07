/* Spec 060 (FR-026, GitHub #104): shadow_samename_ab with the two calls in the other order: the shadow map first. */
surface shadow_samename_ba(uniform string map = "map.sm")
{
    float sh = shadow(map, P);
    float tv = texture(map, s, t);
    Ci = color(sh, tv, 0.25);
    Oi = 1;
}
