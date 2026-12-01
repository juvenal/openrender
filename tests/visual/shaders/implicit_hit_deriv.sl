/* GitHub #119: an implicit surface's ray hit has the ray's footprint as its derivatives. Ci is (length(Du(P) * du),
 * length(Dv(P) * dv), area(P)). */
surface implicit_hit_deriv()
{
    Ci = color(length(Du(P) * du), length(Dv(P) * dv), area(P));
    Oi = 1;
}
