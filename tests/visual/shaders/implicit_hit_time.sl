/* GitHub #119: an implicit surface's ray hit carries the ray's time. Ci is (time, 0, 0). */
surface implicit_hit_time()
{
    Ci = color(time, 0, 0);
    Oi = 1;
}
