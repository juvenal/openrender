/* GitHub #202: the category operand of gather(). The probe counts the passes of the hit block and the else block, and checks every ray's
 * "ray:direction" against the cone, for the GatherCategory202_* tests (tests/visual/gathercategory-scenes.cmake):
 *
 *   mode 0   Ci = (hits, misses, bad)   bad counts the passes whose direction is not a unit vector inside the cone of angle `cone` around +z, and
 *                                        adds 100 when no pass left the axis (the directions are all +z)
 *   mode 1   Ci = (mean x, mean y, mean z) of the directions over the passes (the identity tests compare the files byte for byte)
 *
 * The category is a parameter, so the .slo calls op_gatherHeader_v3 (a literal "" or "illuminance" calls _v2: gathercategory202_literal.sl). */
surface gathercategory202_probe(string cat = "illuminance"; float samples = 4; float cone = 0.3; float mode = 0)
{
    vector axis = vector(0, 0, 1);
    vector rd = vector(0, 0, 0);
    vector sum = vector(0, 0, 0);
    color c = color(7, 7, 7);
    float hits = 0, misses = 0, bad = 0, spread = 0;
    gather(cat, P, axis, cone, samples, "surface:Ci", c, "ray:direction", rd) {
        hits += 1;
        sum += rd;
        if (abs(length(rd) - 1) > 0.001 || rd . axis < cos(cone) - 0.0001)
            bad += 1;
        if (rd . axis < 0.99999)
            spread += 1;
    } else {
        misses += 1;
        sum += rd;
        if (abs(length(rd) - 1) > 0.001 || rd . axis < cos(cone) - 0.0001)
            bad += 1;
        if (rd . axis < 0.99999)
            spread += 1;
    }
    if (spread == 0 && hits + misses > 0)
        bad += 100;
    if (mode == 0) {
        Ci = color(hits, misses, bad);
    } else {
        float n = max(hits + misses, 1);
        Ci = color(comp(sum, 0), comp(sum, 1), comp(sum, 2)) / n;
    }
    Oi = 1;
}
