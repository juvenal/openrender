surface colinkprobe(float Kd = 0.5)
{
    normal Nf = faceforward(normalize(N), I);
    Ci = Kd * diffuse(Nf);
    Oi = Os;
}
