/*
 * GitHub #503: array elements as the destination of option(), attribute() and rendererinfo(). The scene says Format 4 4 1 and ShadingRate 1, so
 * option("Format", v[1]) = (4, 4, 1), attribute("ShadingRate", f[1]) = 1; rendererinfo("renderer", s[1]) replaces the start string "unset".
 * Ci = (xcomp(v[1]) / 4, f[1] + f[0], s[1] != "unset" and s[0] == "unset") = (1, 1 + 0, 1).
 */
surface out503_info ()
{
    vector v[2] = {vector(0, 0, 0), vector(0, 0, 0)};
    float f[2] = {0, 0};
    string s[2] = {"unset", "unset"};
    float r1 = option("Format", v[1]);
    float r2 = attribute("ShadingRate", f[1]);
    float r3 = rendererinfo("renderer", s[1]);
    float named = 0;
    if (s[1] != "unset" && s[0] == "unset")
        named = 1;
    Ci = color(xcomp(v[1]) / 4 * r1, (f[1] + f[0]) * r2, named * r3);
    Oi = Os;
}
