/*
 * GitHub #407: a colour element (three floats are copied back) and the neighbour that must stay as it was.
 * ca = {(0.5, 0.5, 0.5), (1, 1, 1)}, putc(ca[1]) writes (0.25, 0.5, 0.75): Ci = ca[1] + (ca[0] - (0.5, 0.5, 0.5)) = (0.25, 0.5, 0.75): ca[0] must not change.
 */
void putc(output color c)
{
    c = color(0.25, 0.5, 0.75);
}

surface out_elem_color ()
{
    color ca[2] = {color(0.5, 0.5, 0.5), color(1, 1, 1)};
    putc(ca[1]);
    Ci = ca[1] + (ca[0] - color(0.5, 0.5, 0.5));
    Oi = Os;
}
