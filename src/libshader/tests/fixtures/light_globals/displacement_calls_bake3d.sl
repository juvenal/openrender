/* spec 059 fixture (LibShader_LightGlobalsScope): bake3d (mask 0) in a displacement compiles */
displacement displacement_calls_bake3d()
{
    float ok = bake3d("light_globals_fixture.ptc", "", P, N);
    P += N * ok * 0;
}
