/*
 * cell_ambient_default_light(): GitHub #294. An ambient light (no illuminate block) whose parameter default is the origin of its own "shader" space, as a point of the
 * current space. Cl carries the x of it, plus 10, so that a surface that calls ambient() (cell_ambient_probe_surface) shows it. Under camera motion the light's space moves
 * over the shutter and the default must follow it, as it does for a light that illuminates (#285). The parameter is varying so that every point takes its own time.
 */
light
cell_ambient_default_light(varying point Plight = point "shader" (0, 0, 0)) {
    Cl = color(Plight[0] + 10, Plight[0] + 10, Plight[0] + 10);
}
