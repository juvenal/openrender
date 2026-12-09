/* GitHub #276: a distant light that traces its own shadow inside the solar block, like shadowdistant with a ray-traced shadow. Cl is
 * 1 - shadow(): 0 where an occluder stands between the point and the light, 1 where nothing does. The ray must reach across the whole
 * world bound whatever the scale of the scene and whatever the length of the axis. */
light shadow_solar_light(vector dir = vector (0, 0, 1))
{
    solar(dir, 0) {
        float s = shadow("raytrace", Ps);
        Cl = color(1 - s, 1 - s, 1 - s);
    }
}
