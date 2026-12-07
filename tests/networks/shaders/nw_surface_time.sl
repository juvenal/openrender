/* Spec 034 test shader (tests/networks). A consumer that reads the time global itself (the control of Network_StaticForShading_Time): Ci depends on Kd and time, Oi = 1. */
surface nw_surface_time(varying float Kd = 0)
{
    Ci = color(Kd, time, 0);
    Oi = 1;
}
