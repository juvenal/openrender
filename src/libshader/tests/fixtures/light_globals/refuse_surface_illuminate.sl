/* spec 059 fixture (LibShader_LightGlobalsScope): illuminate in a surface shader is refused */
surface refuse_surface_illuminate()
{
    illuminate(P) { Cl = color(1, 1, 1); }
    Ci = Cs;
    Oi = Os;
}
