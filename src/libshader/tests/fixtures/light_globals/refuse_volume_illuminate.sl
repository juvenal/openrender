/* spec 059 fixture (LibShader_LightGlobalsScope): illuminate in a volume shader is refused */
volume refuse_volume_illuminate()
{
    illuminate(P) { Ci = color(1, 1, 1); }
    Oi = Oi;
}
