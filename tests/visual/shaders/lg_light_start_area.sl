/* Spec 059 probe light for AreaLightSource: the start-of-run values folded into Cl before the illuminate block, as lg_light_start does,
 *   s = Cl + L + Ol * 0.5 = (0.5, 0.5, 0.5)
 * and Cl = s inside it, with no emitter cosine and no 1/r^2 (the renderer adds none, spec 057). The renderer scales each of the n runs'
 * Cl by V / (n p_A) = 4 / n for an unoccluded emitter of area 4, so the n runs sum to 2 per channel; Ol is not scaled (an opacity is not
 * energy), so each run's Ol seen by the surface is 1. */
light lg_light_start_area()
{
    color s = Cl + color(comp(L, 0), comp(L, 1), comp(L, 2)) + Ol * 0.5;
    N = normalize(N);
    illuminate(P, N, PI / 2) {
        Cl = s;
    }
}
