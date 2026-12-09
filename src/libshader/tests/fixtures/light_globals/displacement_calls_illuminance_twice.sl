/* spec 059 fixture (LibShader_LightGlobalsScope): a function with illuminance called twice from a displacement: one error */
float illuminance_helper()
{
    float h = 0;
    extern point P;
    illuminance(P) { h += 1; }
    return h;
}

displacement displacement_calls_illuminance_twice()
{
    float a = illuminance_helper();
    float b = illuminance_helper();
    P += N * (a + b) * 0;
}
