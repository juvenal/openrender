/* Spec 059 probe surface: Ci is the sum of Cl over one illuminance form, chosen by `form`:
 *   0 illuminance(cat, P, N, PI/2)   the category with a cone (the interpreter ignored its category before this spec)
 *   1 illuminance(cat, P)            unchanged
 *   2 illuminance(P, N, PI/2)        unchanged (no category)
 *   3 illuminance(P)                 unchanged
 * The lights are those of lightcategory-scenes.cmake: red with category "a", green with "b", blue with the shader default "a", all distant
 * lights shining along +z at a surface whose faceforwarded normal faces the viewer, so the cone includes every light. cat "a" gives
 * red + blue, "-a" gives green, and forms 2 and 3 give the three lights (1, 1, 1). */
surface lg_surface_cat_cone(string cat = ""; float form = 0)
{
    normal Nf = faceforward(normalize(N), I);
    color s = 0;
    if (form == 0) {
        illuminance(cat, P, Nf, PI / 2) { s += Cl; }
    }
    else if (form == 1) {
        illuminance(cat, P) { s += Cl; }
    }
    else if (form == 2) {
        illuminance(P, Nf, PI / 2) { s += Cl; }
    }
    else {
        illuminance(P) { s += Cl; }
    }
    Ci = s;
    Oi = 1;
}
