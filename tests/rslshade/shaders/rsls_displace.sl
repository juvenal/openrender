/* Spec 052 (libRSLShade) test shader: a displacement that moves P along the normal and recomputes it (Shade_Displacement). */
displacement rsls_displace(float Km = 0.05; float freq = 4)
{
    normal Nn = normalize(N);
    P += Nn * (Km * sin(freq * (u + v)));
    N = calculatenormal(P);
}
