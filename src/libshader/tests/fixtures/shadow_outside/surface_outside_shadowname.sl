/* The deprecated traced name warns too, and the message carries the name as it is written. */
surface surface_outside_shadowname()
{
    float s = shadow("shadow", P);
    Ci = s;
    Oi = 1;
}
