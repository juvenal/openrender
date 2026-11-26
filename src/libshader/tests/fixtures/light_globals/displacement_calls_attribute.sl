/* spec 059 fixture (LibShader_LightGlobalsScope): attribute (mask 0, a message builtin) in a displacement compiles */
displacement displacement_calls_attribute()
{
    float v = 0;
    attribute("user:light_globals", v);
    P += N * v * 0;
}
