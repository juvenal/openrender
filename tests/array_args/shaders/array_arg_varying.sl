/*
 * GitHub #408: a uniform array given to a varying array formal. The formal reads elements 1 and 2 through the varying stride, so the call used to
 * read past the uniform array. Ci = (first, sum, 0) = (0.125, 0.875, 0) at every point.
 */
float sumall(float a[3])
{
    return a[0] + a[1] + a[2];
}

float first(float a[3])
{
    return a[0];
}

surface array_arg_varying ()
{
    uniform float ua[3] = {0.125, 0.25, 0.5};
    Ci = color(first(ua), sumall(ua), 0);
    Oi = Os;
}
