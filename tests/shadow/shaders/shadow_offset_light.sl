/* Spec 060 (FR-006): a light whose traced shadow() takes an argument point other than Ps: the point offset along the surface's normal. The ray runs
 * from the argument point to the light's position, so the offset moves its origin and not its far end: Ps - L, never (Ps + offset * N) - L. Cl is
 * 1 - shadow(): 0 where an occluder stands between the origin and the light, 1 where nothing does. */
light shadow_offset_light(point from = point(0, 0, -3); float offset = 0.5)
{
    illuminate(from) {
        float s = shadow("raytrace", Ps + offset * normalize(N));
        Cl = color(1 - s, 1 - s, 1 - s);
    }
}
