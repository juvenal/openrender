/* Inside illuminance: no warning. */
surface surface_inside()
{
    float s = 0;
    illuminance(P) {
        s += shadow("raytrace", P);
    }
    Ci = s;
    Oi = 1;
}
