/* Spec 034 test shader (tests/networks). A pattern node whose parameter defaults are written in named spaces (GitHub #285 through a network): the
 * origin of each space, as a point of the current space. The colour output carries the x of each, plus 10 (so the colour stays positive), as
 * cell_space_default_surface does for a plain Surface. A default in a moving space must follow it over the shutter. The parameters are varying
 * so that every point takes its own time. */
surface nw_space_default(varying point Pobject = point "object" (0, 0, 0);
                         varying point Pshader = point "shader" (0, 0, 0);
                         varying point Pworld = point "world" (0, 0, 0);
                         output varying color c = 0)
{
    c = color(Pobject[0] + 10, Pshader[0] + 10, Pworld[0] + 10);
}
