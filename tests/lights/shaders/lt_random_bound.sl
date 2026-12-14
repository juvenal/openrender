/*
 * lt_random_bound(): light shader (spec 041, LightBound_EmissionOutsideShading)
 *
 * A light for AreaLightSource whose Cl calls random(): arealight's value scaled by 0.5 + 0.5 random(). A bound light's emission run takes its random() draws from the keys the caller
 * gives it (the subpath root), never from the points of a shading call, so the same keys give the same Cl inside a shading call, outside one and from any thread.
 */
light
lt_random_bound(float intensity = 1;
                color lightcolor = 1;)
{
    N = normalize(N);
    illuminate(P, N, PI / 2) {
        Cl = intensity * lightcolor * (N.normalize(L)) / (L.L) * (0.5 + 0.5 * random());
    }
}
