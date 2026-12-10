surface caustic_floor(string causticmap = ""; float Kd = 0.8; float freq = 4)
{
    normal Nf = faceforward(normalize(N), I);
    float check = mod(floor(s * freq) + floor(t * freq), 2);
    color base = mix(color(0.75, 0.7, 0.6), color(0.45, 0.4, 0.35), check);
    Ci = Kd * base * (diffuse(Nf) + photonmap(causticmap, P, Nf, "estimator", 100));
    Oi = 1;
}
