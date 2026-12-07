/* Spec 034 test shader (tests/networks). A node with a parameter named and typed like a declared AOV: a scene that declares
 * DisplayChannel "float aov_f" and names this node's aov_f as a reference gets the R4 refusal (a declared AOV cannot be a reference). */
surface nw_aov(varying float aov_f = 0; output varying float f = 0)
{
    f = aov_f;
}
