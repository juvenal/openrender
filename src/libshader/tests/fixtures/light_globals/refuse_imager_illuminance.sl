/* spec 059 fixture (LibShader_LightGlobalsScope): illuminance in an imager shader is refused */
imager refuse_imager_illuminance()
{
    illuminance(point(0, 0, 0)) { Ci = color(1, 1, 1); }
    Oi = 1;
}
