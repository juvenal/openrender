/* GitHub #276: a point light with no shadow of its own, the light a surface-side probe runs under. */
light shadow_flat_point(point from = point (0, 0, -3))
{
    illuminate(from) { Cl = 1; }
}
