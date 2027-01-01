/* GitHub #536: a gather() nested in the hit block or the else block of another gather(), plain variables only. Every gather has its own output and counters.
 * Ci = (outer hits + 10 * outer misses, inner hits, inner misses) unless the variant says otherwise. The outer gather looks along +z (the sheet of the scene
 * at z = 3 is hit by every ray, or no sheet: every ray misses), the inner one along (0, 0, idirz): +1 hits the sheet, -1 hits nothing (the disk's own side).
 * odirz is the outer direction (-1: every outer ray misses).
 * variant 0: both gathers have an else block, the inner one is in the hit block of the outer one
 * variant 1: no else block anywhere
 * variant 2: the inner gather is in the else block of the outer one
 * variant 3: two inner gathers one after the other in the hit block: Ci = (outer hits, first inner hits, second inner hits)
 * variant 4: three levels in hit blocks: Ci = (outer hits, middle hits, innermost hits)
 * variant 5: the inner gather has a count of 0 (no pass: neither block runs)
 * variant 6: no nesting (a control): Ci = (outer hits + 10 * outer misses, 0, 0) */
surface gnest536(float samples = 2; float isamples = 3; float idirz = 1; float odirz = 1; float variant = 0)
{
    color c1 = 0, c2 = 0, c3 = 0;
    float oh = 0, om = 0, ih = 0, im = 0, jh = 0;
    if (variant == 0) {
        gather("illuminance", P, vector(0, 0, odirz), 0, samples, "surface:Ci", c1) {
            oh += 1;
            gather("illuminance", P, vector(0, 0, idirz), 0, isamples, "surface:Ci", c2) {
                ih += 1;
            } else {
                im += 1;
            }
        } else {
            om += 1;
        }
        Ci = color(oh + 10 * om, ih, im);
    } else if (variant == 1) {
        gather("illuminance", P, vector(0, 0, odirz), 0, samples, "surface:Ci", c1) {
            oh += 1;
            gather("illuminance", P, vector(0, 0, idirz), 0, isamples, "surface:Ci", c2) {
                ih += 1;
            }
        }
        Ci = color(oh, ih, 0);
    } else if (variant == 2) {
        gather("illuminance", P, vector(0, 0, odirz), 0, samples, "surface:Ci", c1) {
            oh += 1;
        } else {
            om += 1;
            gather("illuminance", P, vector(0, 0, idirz), 0, isamples, "surface:Ci", c2) {
                ih += 1;
            } else {
                im += 1;
            }
        }
        Ci = color(oh + 10 * om, ih, im);
    } else if (variant == 3) {
        gather("illuminance", P, vector(0, 0, odirz), 0, samples, "surface:Ci", c1) {
            oh += 1;
            gather("illuminance", P, vector(0, 0, idirz), 0, isamples, "surface:Ci", c2) {
                ih += 1;
            }
            gather("illuminance", P, vector(0, 0, idirz), 0, isamples, "surface:Ci", c3) {
                jh += 1;
            }
        }
        Ci = color(oh, ih, jh);
    } else if (variant == 4) {
        gather("illuminance", P, vector(0, 0, odirz), 0, samples, "surface:Ci", c1) {
            oh += 1;
            gather("illuminance", P, vector(0, 0, idirz), 0, isamples, "surface:Ci", c2) {
                ih += 1;
                gather("illuminance", P, vector(0, 0, idirz), 0, samples, "surface:Ci", c3) {
                    jh += 1;
                }
            }
        }
        Ci = color(oh, ih, jh);
    } else if (variant == 5) {
        gather("illuminance", P, vector(0, 0, odirz), 0, samples, "surface:Ci", c1) {
            oh += 1;
            gather("illuminance", P, vector(0, 0, idirz), 0, 0, "surface:Ci", c2) {
                ih += 1;
            } else {
                im += 1;
            }
        }
        Ci = color(oh, ih, im);
    } else {
        gather("illuminance", P, vector(0, 0, odirz), 0, samples, "surface:Ci", c1) {
            oh += 1;
        } else {
            om += 1;
        }
        Ci = color(oh + 10 * om, 0, 0);
    }
    Oi = 1;
}
