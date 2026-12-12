/* GitHub #245 contract shader: the one-argument form with a uniform normal operand (a side finding of the issue). */
surface dc_unifn(uniform normal Nu = normal (0, 0, 1))
{
    Ci = diffuse(Nu);
    Oi = 1;
}
