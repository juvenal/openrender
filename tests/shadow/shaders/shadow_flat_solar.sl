/* GitHub #276: a distant light with no shadow of its own, the light a surface-side probe runs under. */
light shadow_flat_solar(vector dir = vector (0, 0, 1))
{
    solar(dir, 0) { Cl = 1; }
}
