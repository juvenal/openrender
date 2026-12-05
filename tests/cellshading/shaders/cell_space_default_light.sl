/*
 * cell_space_default_light(): GitHub #285. A light whose position is a parameter default written in the "shader" space: the origin of the light's own
 * space, as a point of the current space. Cl carries the x of it, plus 10, so that a surface that sums the lights (cell_space_light_probe_surface)
 * shows it. Under camera motion the light's space moves over the shutter and the default must follow it. The parameter is varying so that every
 * point takes its own time.
 */
light
cell_space_default_light(varying point Plight = point "shader" (0, 0, 0)) {
    illuminate(Plight) {
        Cl = color(Plight[0] + 10, Plight[0] + 10, Plight[0] + 10);
    }
}
