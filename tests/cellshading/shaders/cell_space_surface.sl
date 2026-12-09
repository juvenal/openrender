/*
 * cell_space_surface(): GitHub #278. Ci carries the x coordinate of the shaded point in the "object", "shader" and "world" spaces
 * (each plus 10, so the colour stays positive): a pattern in a moving space must move with it, so the pixel of a shutter that
 * sweeps a plane across it is the time average of that coordinate, not its shutter-open value.
 */
surface
cell_space_surface() {
    point Po = transform("object", P);
    point Psh = transform("shader", P);
    point Pw = transform("world", P);
    Ci = Os * color(Po[0] + 10, Psh[0] + 10, Pw[0] + 10);
    Oi = Os;
}
