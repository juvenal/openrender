/* Spec 059 probe volume shader: the full-sphere form with a category, illuminance(cat, P), summing Cl * length(L) over the lights of that
 * category (a leading "-" excludes it). */
volume lg_volume_illum_cat(string cat = "")
{
    illuminance(cat, P) {
        Ci += Cl * length(L);
    }
}
