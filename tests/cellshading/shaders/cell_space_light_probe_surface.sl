/*
 * cell_space_light_probe_surface(): GitHub #285. Ci is the sum of the Cl of the lights that reach the point, so a light that writes a
 * value into Cl (cell_space_default_light) shows it in the pixel.
 */
surface
cell_space_light_probe_surface() {
    color C = 0;
    illuminance(P) {
        C += Cl;
    }
    Ci = Os * C;
    Oi = Os;
}
