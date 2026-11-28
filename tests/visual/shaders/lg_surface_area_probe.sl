/* Spec 059 probe surface for an AreaLightSource-bound light: one pass of illuminance per sample run (n of them, 16 by default).
 *   red   the sum of Cl over the passes
 *   green the mean of Ol over the passes (the renderer never scales Ol: 1 for lg_light_start_area; 0.25 would be V / (n p_A))
 *   blue  the number of passes n
 * For lg_light_start_area and an emitter of area 4 that is (2, 1, 16). */
surface lg_surface_area_probe()
{
    float sumCl = 0, sumOl = 0, n = 0;
    illuminance(P) {
        sumCl += comp(Cl, 0);
        sumOl += comp(Ol, 0);
        n += 1;
    }
    Ci = color(sumCl, sumOl / max(n, 1), n);
    Oi = 1;
}
