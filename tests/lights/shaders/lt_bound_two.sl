/*
 * lt_bound_two(): light shader (spec 041, LightBound_TwoConstructs)
 *
 * A light for AreaLightSource with TWO illuminate constructs that together equal the shipped arealight: where a receiver sees an emitter point inside the cone of `narrow` radians
 * about the emitter's normal, the first construct gives all of arealight's Cl (intensity x emitter cosine / r^2) and the second, which covers the whole hemisphere, gives 0; outside the
 * cone the first construct culls the point and the second gives all of it. So the sum of the entries a point keeps is arealight's Cl at every point, and a sample that kept only the
 * first entry would lose the energy of every point outside the cone (and, inside it, the second entry). The constructs set different Ol (0.25, then 0.5): a point that keeps both
 * has the Ol of the FIRST construct executed (illuminance walks the entries newest first, so it processes that one last and a surface sees its Ol after the loop).
 */
light
lt_bound_two(float intensity = 1;
             color lightcolor = 1;
             float narrow = 0.6;)
{
    N = normalize(N);
    illuminate(P, N, narrow) {
        Cl = intensity * lightcolor * (N.normalize(L)) / (L.L);
        Ol = 0.25;
    }
    illuminate(P, N, PI / 2) {
        float c = N.normalize(L);
        if (c > cos(narrow))
            Cl = 0;
        else
            Cl = intensity * lightcolor * c / (L.L);
        Ol = 0.5;
    }
}
