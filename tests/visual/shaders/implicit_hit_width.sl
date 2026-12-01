/* GitHub #119: an implicit surface's ray hit has du and dv from the ray's footprint, and no global parametrisation: u, v, s and
 * t are 0. Ci is (du, dv, u + v + s + t). */
surface implicit_hit_width()
{
    Ci = color(du, dv, u + v + s + t);
    Oi = 1;
}
