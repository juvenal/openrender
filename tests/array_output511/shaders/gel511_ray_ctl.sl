/* The control of gel511_ray: plain variables (variant 0: the block that ran, 1: no else block, 2: samplepattern). */
surface gel511_ray_ctl(float samples = 4; float variant = 0)
{
    vector v = vector 7;
    float hits = 0, misses = 0, sum = 0;
    if (variant == 0) {
        gather("illuminance", P, vector(0, 0, 1), 0, samples, "ray:direction", v) {
            Ci = color(v);
            hits += 1;
        } else {
            Ci = color(v);
            misses += 1;
        }
    } else if (variant == 1) {
        gather("illuminance", P, vector(0, 0, 1), 0, samples, "ray:direction", v) {
            hits += 1;
        }
        Ci = color(v);
    } else {
        gather("samplepattern", P, vector(0, 0, 1), 0, samples, "ray:direction", v) {
            hits += 1;
        } else {
            sum += zcomp(v);
            misses += 1;
        }
        Ci = color(sum, misses, hits);
    }
    Oi = 1;
}
