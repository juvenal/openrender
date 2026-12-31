/* GitHub #511: "ray:direction" is valid in the hit block and in the else block, and after a gather that has no else block.
 * variant 0: Ci = the direction read in the block that ran (hit or else); variant 1: no else block, read after the gather;
 * variant 2: category "samplepattern" (no ray is traced, the else block runs once per sample): Ci = (sum of dir.z, misses, hits). */
surface gel511_ray(float samples = 4; float variant = 0)
{
    vector va[2] = {vector 7, vector 7};
    float hits = 0, misses = 0, sum = 0;
    if (variant == 0) {
        gather("illuminance", P, vector(0, 0, 1), 0, samples, "ray:direction", va[1]) {
            Ci = color(va[1]);
            hits += 1;
        } else {
            Ci = color(va[1]);
            misses += 1;
        }
    } else if (variant == 1) {
        gather("illuminance", P, vector(0, 0, 1), 0, samples, "ray:direction", va[1]) {
            hits += 1;
        }
        Ci = color(va[1]);
    } else {
        gather("samplepattern", P, vector(0, 0, 1), 0, samples, "ray:direction", va[1]) {
            hits += 1;
        } else {
            sum += zcomp(va[1]);
            misses += 1;
        }
        Ci = color(sum, misses, hits);
    }
    Oi = 1;
}
