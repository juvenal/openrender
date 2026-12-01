/* spec 059 fixture (LibShader_LightGlobalsScope): illuminance in a volume shader compiles (the exterior volume) */
volume volume_illuminance_exterior()
{
    illuminance(P) { Ci += Cl * length(L); }
    Oi = Oi;
}
