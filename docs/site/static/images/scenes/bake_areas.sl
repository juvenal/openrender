surface bake_areas(string filename = "")
{
    normal Nn = normalize(N);
    float a = area(P, "dicing");
    bake3d(filename, "_area", P, Nn, "interpolate", 1, "_area", a);
    Ci = Cs * Os * (-normalize(I).Nn);
    Oi = Os;
}
