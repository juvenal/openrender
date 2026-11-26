/* spec 059 fixture (LibShader_LightGlobalsScope): Du in a light compiles (the corrected mask) */
light light_calls_Du()
{
    illuminate(P) { Cl = color(Du(s), 0, 0); }
}
