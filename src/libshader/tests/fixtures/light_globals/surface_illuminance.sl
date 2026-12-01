/* spec 059 fixture (LibShader_LightGlobalsScope): illuminance in a surface shader compiles */
surface surface_illuminance()
{
    Ci = 0;
    illuminance(P, N, PI / 2) { Ci += Cl * (N . normalize(L)); }
    Oi = Os;
}
