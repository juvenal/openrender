/**
 * lt_two_construct(): light shader (spec 041, Phase 7 test light)
 *
 * Two illuminate constructs in one shader: two saved entries per shading call (the classic adapter's one sample per construct, Phase 8).
 */

light
lt_two_construct(float intensity = 1;
                 color lightcolor = 1;
                 point from1 = point "shader" (0, 0, 0);
                 point from2 = point "shader" (1, 0, 0);)
{
    illuminate(from1) {
        Cl = intensity * lightcolor;
    }
    illuminate(from2) {
        Cl = 0.5 * intensity * lightcolor;
    }
}
