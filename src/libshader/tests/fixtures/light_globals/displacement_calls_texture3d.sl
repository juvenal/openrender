/* spec 059 fixture (LibShader_LightGlobalsScope): texture3d (mask 0) in a displacement compiles */
displacement displacement_calls_texture3d()
{
    float ok = texture3d("light_globals_fixture.ptc", P, N);
    P += N * ok * 0;
}
