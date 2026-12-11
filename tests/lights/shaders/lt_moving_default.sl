/*
 * lt_moving_default(): light shader (spec 041, LightAdapter_MovingDefaults)
 *
 * A light whose position is a parameter default written in the "shader" space: the origin of the light's own space, as a point of the current space. Cl carries the x of it,
 * plus 10, in every channel (the same shader as tests/cellshading's cell_space_default_light, GitHub #285). Under camera motion the light's space moves over the shutter and the
 * default must follow it: the adapter has to refresh the moving defaults itself, as iterateLights does. The parameter is varying so that every point takes its own time.
 */
light
lt_moving_default(varying point Plight = point "shader" (0, 0, 0);) {
    illuminate(Plight) {
        Cl = color(Plight[0] + 10, Plight[0] + 10, Plight[0] + 10);
    }
}
