/* Spec 060 (FR-017): the four-point map form equals the one-point form when it is given the corners the one-point form derives
 * (libshader::environmentCorners): P -/+ Du(P) * (du / 2) -/+ Dv(P) * (dv / 2), in its operation order, and its corner order (-,-), (+,-), (-,+), (+,+).
 * One filter sample and no blur, so the lookup is deterministic and the two call sites draw nothing that differs. Ci is (one-point, four-point, 1/4). */
surface shadow_four_map_probe(uniform string map = "raytrace")
{
    vector a = Du(P) * (du / 2);
    vector b = Dv(P) * (dv / 2);
    point p1 = P - a - b;
    point p2 = P + a - b;
    point p3 = P - a + b;
    point p4 = P + a + b;
    float one = shadow(map, P);
    float four = shadow(map, p1, p2, p3, p4);
    Ci = color(one, four, 0.25);
    Oi = 1;
}
