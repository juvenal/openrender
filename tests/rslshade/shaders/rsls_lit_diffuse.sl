/* Spec 052 (libRSLShade) Phase 9 test surface: diffuse(), specular() and ambient(), which a light's __nondiffuse, __nonspecular and ambient-ness change. */
surface rsls_lit_diffuse()
{
    normal Nf = faceforward(normalize(N), I);
    Ci = Cs * (ambient() + diffuse(Nf)) + specular(Nf, normalize(-I), 0.1);
    Oi = Os;
}
