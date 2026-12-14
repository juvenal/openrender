/*
 * lt_bound_moving(): light shader (spec 041, LightBound_MovingDefault294)
 *
 * A light for AreaLightSource whose only parameter is a default written in the "shader" space: the origin of the light's own space, as a point of the current space. Cl is the
 * x of it plus 10 in every channel, whatever the emitter point, so the unscaled shader value the service returns is that number. Under camera motion the light's space moves over
 * the shutter: the service reads the default at the point's own shutter fraction, iterateBoundAreaLight at shutter open (GitHub #294, FR-019). The parameter is varying so that every
 * point takes its own time.
 */
light
lt_bound_moving(varying point Pspace = point "shader" (0, 0, 0);) {
    N = normalize(N);
    illuminate(P, N, PI / 2) {
        Cl = color(Pspace[0] + 10, Pspace[0] + 10, Pspace[0] + 10);
    }
}
