/* GitHub #261: the default of such a parameter is the channel's value where the shader never assigns it. */
surface aov261_default(output varying color aov261d = color(0.125, 0.25, 0.5))
{
    Ci = Cs;
    Oi = 1;
}
