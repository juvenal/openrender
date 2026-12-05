/* Spec 060 (FR-017, decision 4): the four-point form shadow(name, P1, P2, P3, P4), float and colour, from a surface. The four points are the corners of a
 * rectangle of size (ex, ey) centred at the WORLD point (cx, cy, 0), in the order of the eight-coordinate texture(): (-,-), (+,-), (-,+), (+,+). They do not depend on
 * the shading point, so every point of the surface traces the same rays and the pixel (interpolated from the grid's vertices) is that call's value. For a traced call
 * the ray starts at the centroid, and the rectangle's extent is the origin footprint. Ci is (float form, colour form red, the mean of the colour form's green and
 * blue): the three agree for a grey occluder. */
surface shadow_four_probe(uniform string map = "raytrace"; uniform float cx = 0; uniform float cy = 0; uniform float ex = 0; uniform float ey = 0;
                          uniform float samples = 1; uniform float samplebase = 1)
{
    float s = 0;
    color c = 0;
    illuminance(P) {
        point p1 = point "world" (cx - ex / 2, cy - ey / 2, 0);
        point p2 = point "world" (cx + ex / 2, cy - ey / 2, 0);
        point p3 = point "world" (cx - ex / 2, cy + ey / 2, 0);
        point p4 = point "world" (cx + ex / 2, cy + ey / 2, 0);
        s += shadow(map, p1, p2, p3, p4, "samples", samples, "samplebase", samplebase);
        c += shadow(map, p1, p2, p3, p4, "samples", samples, "samplebase", samplebase);
    }
    Ci = color(s, comp(c, 0), (comp(c, 1) + comp(c, 2)) / 2);
    Oi = 1;
}
