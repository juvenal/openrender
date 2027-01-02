/* GitHub #552: a receiver that reads both light switches, diffuse() (__nondiffuse) and specular() (__nonspecular). */
surface pc552_recv()
{
    normal Nf = faceforward(normalize(N), I);
    vector V = -normalize(I);
    Ci = 0.5 * diffuse(Nf) + specular(Nf, V, 0.2);
    Oi = 1;
}
