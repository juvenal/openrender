/* Spec 060 (FR-017): the four-point traced form from a light, the light-side half of shadow_four_probe: the rectangle of size (ex, ey) centred at the world point
 * (cx, cy, 0). The ray starts at the centroid and ends at the light's position (Ps - L). Cl is 1 - shadow(). */
light shadow_four_light(point from = point(0, 0, -3); float cx = 0; float cy = 0; float ex = 0; float ey = 0; float samples = 1; float samplebase = 1)
{
    illuminate(from) {
        point p1 = point "world" (cx - ex / 2, cy - ey / 2, 0);
        point p2 = point "world" (cx + ex / 2, cy - ey / 2, 0);
        point p3 = point "world" (cx - ex / 2, cy + ey / 2, 0);
        point p4 = point "world" (cx + ex / 2, cy + ey / 2, 0);
        float s = shadow("raytrace", p1, p2, p3, p4, "samples", samples, "samplebase", samplebase);
        Cl = color(1 - s, 1 - s, 1 - s);
    }
}
