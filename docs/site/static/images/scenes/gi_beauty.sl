surface gi_beauty(float Kd = 0.8; float samples = 64)
{
    normal Nf = faceforward(normalize(N), I);
    Ci = Kd * Cs * (diffuse(Nf) + indirectdiffuse(P, Nf, samples));
    Oi = 1;
}
