/* Spec 034 test shader (tests/networks). A lit consumer: Ci = Kd * diffuse(Nf). The isolation test of the lights: a node that runs light loops must leave
 * these lights to the terminal, which lights as it would without the node. */
surface nw_surface_lit(varying float Kd = 0)
{
    normal Nf = faceforward(normalize(N), I);
    Ci = Kd * diffuse(Nf);
    Oi = 1;
}
