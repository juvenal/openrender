/* Spec 034 test shader (tests/networks). A node that reads time: f = time (the "static for shading" decision reads the union of the layers). */
surface nw_time(output varying float f = 0)
{
    f = time;
}
