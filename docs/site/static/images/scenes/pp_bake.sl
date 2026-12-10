surface pp_bake(float Ka = 1, Kd = .5, Ks = .5, roughness = .1; color specularcolor = 1;
                string texturename = ""; string pointcloudname = "")
{
    normal Nf = faceforward(normalize(N), I);
    vector V = -normalize(I);
    color Ct = Cs;
    if (texturename != "") Ct *= color texture(texturename);
    Oi = Os;
    Ci = Os * (Ct * (Ka * ambient() + Kd * diffuse(Nf)) + specularcolor * Ks * specular(Nf, V, roughness));
    point Pbake = point(s, t, 0);
    bake3d(pointcloudname, "BakeCol", Pbake, normal(0), "coordsystem", "current", "BakeCol", Ci);
}
