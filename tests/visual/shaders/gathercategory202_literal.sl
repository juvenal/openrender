/* GitHub #202: the same as gathercategory202_probe with the literal category "illuminance", which the JIT calls op_gatherHeader_v4 for (op_gatherHeader_v2 is the form of a .slo
 * compiled before #202): Ci = (hits, misses, bad) as in mode 0 of that probe. */
surface gathercategory202_literal(float samples = 4; float cone = 0.3)
{
    vector axis = vector(0, 0, 1);
    vector rd = vector(0, 0, 0);
    color c = color(7, 7, 7);
    float hits = 0, misses = 0, bad = 0, spread = 0;
    gather("illuminance", P, axis, cone, samples, "surface:Ci", c, "ray:direction", rd) {
        hits += 1;
        if (abs(length(rd) - 1) > 0.001 || rd . axis < cos(cone) - 0.0001)
            bad += 1;
        if (rd . axis < 0.99999)
            spread += 1;
    } else {
        misses += 1;
        if (abs(length(rd) - 1) > 0.001 || rd . axis < cos(cone) - 0.0001)
            bad += 1;
        if (rd . axis < 0.99999)
            spread += 1;
    }
    if (spread == 0 && hits + misses > 0)
        bad += 100;
    Ci = color(hits, misses, bad);
    Oi = 1;
}
