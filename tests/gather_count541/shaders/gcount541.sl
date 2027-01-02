/* GitHub #541: gather() inside a branch where point 0 is inactive (u is 0 at the patch's first corner, so `u > thresh` is false there).
 * Ci = (misses, hits, 0): a gather of `samples` passes gives misses = samples with no sheet behind the patch and hits = samples with one.
 * variant 0: the count is the shader parameter (uniform); variant 1: the count is computed in the branch (varying: samples + 0 * u).
 * The two variants sit in a nested `if` so the .rslo and the .slo both see one shader. */
surface gcount541(float samples = 3; float thresh = 0.2; float variant = 0)
{
    color c = 0;
    float hits = 0, misses = 0;
    if (u > thresh) {
        if (variant == 0) {
            gather("illuminance", P, vector(0, 0, 1), 0, samples, "surface:Ci", c) {
                hits += 1;
            } else {
                misses += 1;
            }
        } else {
            gather("illuminance", P, vector(0, 0, 1), 0, samples + 0 * u, "surface:Ci", c) {
                hits += 1;
            } else {
                misses += 1;
            }
        }
    }
    Ci = color(misses, hits, 0);
    Oi = 1;
}
