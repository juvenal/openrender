/* Spec 034 test shader (tests/networks). A node with a uniform output (a uniform value broadcast into a varying input). The output keeps its
 * default 0.25 unless a scene gives it another value; the body writes nothing. */
surface nw_uniform(output uniform float f = 0.25)
{
}
