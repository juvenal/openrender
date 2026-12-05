/* Spec 060 (US5): a light that calls transmission(). */
light cell_transmission_light(float intensity = 1)
{
    solar(vector(0, 0, 1), 0) {
        Cl = intensity * transmission(Ps, Ps + vector(0, 0, 1));
    }
}
