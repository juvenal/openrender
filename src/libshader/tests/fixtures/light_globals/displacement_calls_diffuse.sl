/* spec 059 fixture (LibShader_LightGlobalsScope): diffuse called from a displacement is refused */
displacement displacement_calls_diffuse()
{
    color c = diffuse(N);
    P += N * comp(c, 0) * 0;
}
