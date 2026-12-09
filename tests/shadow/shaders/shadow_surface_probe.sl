/* GitHub #276, spec 060 (decision 1): a ray-traced shadow() called by a surface, inside illuminance, traces from the point toward the light
 * (the end of its ray is the light's position, or past the world bound for a distant light), as a light's own call does: 1 where an occluder
 * stands between the point and the light, 0 where nothing does (an occluder on the far side of the surface casts no shadow on it). The probe
 * sums over the lights. Ci is (float form, color form red, number of lights / 4): the third channel proves the loop ran. */
surface shadow_surface_probe()
{
    float s = 0, n = 0;
    color c = 0;
    illuminance(P) {
        s += shadow("raytrace", P);
        c += shadow("raytrace", P);
        n += 1;
    }
    Ci = color(s, comp(c, 0), n / 4);
    Oi = 1;
}
