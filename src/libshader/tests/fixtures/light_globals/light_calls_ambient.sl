/* spec 059 fixture (LibShader_LightGlobalsScope): ambient in a light is refused (the corrected mask) */
light light_calls_ambient()
{
    Cl = ambient();
}
