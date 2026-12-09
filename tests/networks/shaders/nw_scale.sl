/* Spec 034 test shader (tests/networks). A pattern node with a varying input x and a uniform input k: f = k * x. */
surface nw_scale(varying float x = 0; uniform float k = 1; output varying float f = 0)
{
    f = k * x;
}
