/* spec 059 fixture (LibShader_LightGlobalsScope): lightsource in a displacement is refused (the corrected mask) */
displacement displacement_calls_lightsource()
{
    float v = 0;
    float ok = lightsource("intensity", v);
    P += N * ok * 0;
}
