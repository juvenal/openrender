/* GitHub #490 test shader (tests/networks). The control of nw_ambient_node: a node with no ambient() call. */
surface nw_ambient_plain_node(output varying color c = 0)
{
    c = color(0.25, 0, 0);
}
