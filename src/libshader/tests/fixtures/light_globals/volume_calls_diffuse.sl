/* spec 059 fixture (LibShader_LightGlobalsScope): diffuse in a volume compiles (the corrected mask) */
volume volume_calls_diffuse()
{
    Ci = diffuse(normal(0, 0, 1));
    Oi = Oi;
}
