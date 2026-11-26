/* spec 059 fixture (LibShader_LightGlobalsScope): illuminance in a volume shader compiles (the atmosphere volume) */
volume volume_illuminance_atmosphere()
{
    illuminance(P) { Ci += Cl * length(L); }
    Oi = Oi;
}
