/* Spec 052 (libRSLShade) Phase 9 test light: a point light with an opacity (Ol), a category and the two flags a light may declare. Not a shipped shader. */
light rsls_light_point(float intensity = 1; color lightcolor = 1; point from = point "shader" (0, 0, 0); float olv = 1; float nondiffuse = 0; float nonspecular = 0; string __category = "";
                       output varying float __nondiffuse = 0; output varying float __nonspecular = 0)
{
    __nondiffuse = nondiffuse;
    __nonspecular = nonspecular;
    illuminate(from) {
        Cl = intensity * lightcolor / (L . L);
        Ol = color(olv, olv * 0.5, olv * 0.25);
    }
}
