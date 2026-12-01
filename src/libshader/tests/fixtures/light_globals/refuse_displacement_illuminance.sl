/* spec 059 fixture (LibShader_LightGlobalsScope): illuminance in a displacement shader is refused */
displacement refuse_displacement_illuminance()
{
    float h = 0;
    illuminance(P) { h += 1; }
    P += N * h * 0;
}
