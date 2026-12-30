/*
 * GitHub #503: uniform array elements as the output operands of fresnel(). ua = {0, 0}: Ci = (ua[0], ua[1], 0) = (0.04, 0.96, 0) at every point.
 */
surface out503_uniform ()
{
    uniform float ua[2] = {0, 0};
    fresnel(vector(0, 0, -1), vector(0, 0, 1), 1 / 1.5, ua[0], ua[1]);
    Ci = color(ua[0], ua[1], 0);
    Oi = Os;
}
