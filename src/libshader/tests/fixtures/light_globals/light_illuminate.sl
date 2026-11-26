/* spec 059 fixture (LibShader_LightGlobalsScope): illuminate in a light shader compiles */
light light_illuminate()
{
    illuminate(P) { Cl = color(1, 1, 1); }
}
