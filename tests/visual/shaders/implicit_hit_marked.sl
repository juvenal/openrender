/* GitHub #119: a constant colour that tells a shaded hit from the attribute colour (Cs is white). */
surface implicit_hit_marked()
{
    Ci = color(0.25, 0.5, 0.75);
    Oi = 1;
}
