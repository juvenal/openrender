surface bake_radiosity(string bakefile = ""; float Kd = 0.8)
{
    normal Nn = normalize(N);
    normal Nf = faceforward(Nn, I);
    float a = area(P, "dicing");
    Ci = Kd * Cs * diffuse(Nf);
    Oi = Os;
    bake3d(bakefile, "_area,_radiosity", P, Nn, "interpolate", 1, "_area", a, "_radiosity", Ci);
}
