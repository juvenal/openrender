/* Spec 060 (US5): a light that calls visibility(). */
light cell_visibility_light(float intensity = 1)
{
    solar(vector(0, 0, 1), 0) {
        Cl = intensity * visibility(Ps, Ps + vector(0, 0, 1));
    }
}
