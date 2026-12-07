/* Spec 060 (FR-005): a point light that traces its own shadow with many samples, so that the ray footprint decides the value at an occluder's edge.
 * Cl is 1 - shadow(), the light-side half of shadow_footprint_probe's comparison. */
light shadow_footprint_light(point from = point(0, 0, -3); float samples = 1024)
{
    illuminate(from) {
        float s = shadow("raytrace", Ps, "samples", samples);
        Cl = color(1 - s, 1 - s, 1 - s);
    }
}
