/* A light shader: its traced shadow() has a light state of its own, no warning. */
light light_traced(point from = point(0, 0, -3))
{
    illuminate(from) {
        Cl = 1 - shadow("raytrace", Ps);
    }
}
