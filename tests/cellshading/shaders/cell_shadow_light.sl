/* Spec 060 (US5): a light that calls the traced shadow() and nothing else that reads time. */
light cell_shadow_light(float intensity = 1)
{
    solar(vector(0, 0, 1), 0) {
        Cl = intensity * (1 - shadow("raytrace", Ps));
    }
}
