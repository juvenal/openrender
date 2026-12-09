/* spec 059 fixture (LibShader_LightGlobalsScope): illuminance in a volume shader compiles (the interior volume) */
volume volume_illuminance_interior()
{
    illuminance(P) { Ci += Cl * length(L); }
    Oi = Oi;
}
