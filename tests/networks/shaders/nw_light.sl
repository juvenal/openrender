/* Spec 034 test shader (tests/networks). A light shader: the node-type refusal (a Pattern must name a surface-type shader). */
light nw_light(output varying float f = 0)
{
    illuminate(point "shader" (0, 0, 0)) {
        Cl = 1;
    }
}
