/* spec 059 fixture (LibShader_LightGlobalsScope): solar in a surface shader is refused */
surface refuse_surface_solar()
{
    solar(vector(0, 0, 1), 0) { Cl = color(1, 1, 1); }
    Ci = Cs;
    Oi = Os;
}
