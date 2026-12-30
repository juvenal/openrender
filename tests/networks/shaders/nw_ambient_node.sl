/* GitHub #490 test shader (tests/networks). A pattern node that calls ambient(): its lighting gate is closed, so its own ambient() is black and
 * c = (0.25, 0, 0). The terminal's ambient() must not be affected (the node's call used to mark the ambient lights as run). */
surface nw_ambient_node(output varying color c = 0)
{
    color a = ambient();
    c = color(0.25, 0, comp(a, 1));
}
