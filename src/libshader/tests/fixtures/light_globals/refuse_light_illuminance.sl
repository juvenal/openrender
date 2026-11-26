/* spec 059 fixture (LibShader_LightGlobalsScope): illuminance in a light shader is refused */
light refuse_light_illuminance()
{
    illuminance(P) { Cl = color(1, 1, 1); }
}
