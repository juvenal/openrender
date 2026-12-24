/*
 * cell_ambient_probe_surface(): GitHub #294. Ci is the ambient() sum, so an ambient light that writes a value into Cl (cell_ambient_default_light) shows it in the pixel.
 */
surface
cell_ambient_probe_surface() {
    Ci = Os * ambient();
    Oi = Os;
}
