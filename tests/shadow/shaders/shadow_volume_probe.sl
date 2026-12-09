/* Spec 060 (US1, scenario 4): an Exterior volume shader whose illuminance (spec 059's extension beyond RISpec 3.2) calls a traced shadow(). The lights are
 * those of the spawning surface; the step runs at the end of the segment, so Ps is that point and the ray ends at the light's position, as a surface's does.
 * Ci gains (shadow summed over the lights, the same, number of lights / 4) on the colour the hit returned. */
volume shadow_volume_probe()
{
    float s = 0, n = 0;
    illuminance(P) {
        s += shadow("raytrace", P);
        n += 1;
    }
    Ci += color(s, s, n / 4);
}
