/*
 * cell_space_default_surface(): GitHub #285. The parameter defaults are written in the "object", "shader" and "world" spaces: the origin of each,
 * as a point of the current space. Ci carries the x of each, plus 10 (so the colour stays positive). A default in a moving space must follow it over
 * the shutter, as the same value written with transform() in the body does since #278 (cell_space_surface): the pixel is the time average, not the
 * shutter-open value. The parameters are varying so that every point takes its own time (a uniform one is read at the first point's time).
 */
surface
cell_space_default_surface(varying point Pobject = point "object" (0, 0, 0);
                           varying point Pshader = point "shader" (0, 0, 0);
                           varying point Pworld = point "world" (0, 0, 0)) {
    Ci = Os * color(Pobject[0] + 10, Pshader[0] + 10, Pworld[0] + 10);
    Oi = Os;
}
