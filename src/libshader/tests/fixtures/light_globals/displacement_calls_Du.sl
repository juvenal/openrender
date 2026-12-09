/* spec 059 fixture (LibShader_LightGlobalsScope): Du in a displacement compiles (the unchanged mask, a positive control) */
displacement displacement_calls_Du()
{
    P += N * Du(s) * 0;
}
