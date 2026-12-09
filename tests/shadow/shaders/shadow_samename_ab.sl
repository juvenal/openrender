/* Spec 060 (FR-026, GitHub #104): one file name used by texture() and by shadow() in one frame, the texture first. The shadow map made from the scene is both a
 * baked texture and a shadow map, so the name holds one object of each kind. Ci is (shadow, texture, 1/4); the controls shadow_samename_shd and
 * shadow_samename_tex call one of the two only. */
surface shadow_samename_ab(uniform string map = "map.sm")
{
    float tv = texture(map, s, t);
    float sh = shadow(map, P);
    Ci = color(sh, tv, 0.25);
    Oi = 1;
}
