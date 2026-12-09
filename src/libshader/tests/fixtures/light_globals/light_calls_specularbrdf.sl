/* spec 059 fixture (LibShader_LightGlobalsScope): specularbrdf in a light compiles (the corrected mask) */
light light_calls_specularbrdf()
{
    illuminate(P) { Cl = specularbrdf(vector(0, 0, 1), normal(0, 0, 1), vector(0, 0, 1), 0.1); }
}
