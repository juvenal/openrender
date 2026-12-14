/**
 * lt_nocl(): light shader (spec 041, Phase 7 test light)
 *
 * Never sets Cl: the contribution of its construct is the black the globals were cleared to (Phase 8).
 */

light
lt_nocl(point from = point "shader" (0, 0, 0);)
{
    illuminate(from) {
        /* Cl is left as it was cleared */
    }
}
