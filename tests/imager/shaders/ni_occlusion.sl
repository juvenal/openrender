/* GitHub #146 test imager (tests/imager/shaders): occlusion run with no shaded object. Ci is the result; the preset value shows whether the call ran. */
imager ni_occlusion()
{
float o = 0.7;
    o = occlusion(P, normal(0, 0, 1), 4);
    Ci = color(o, o, o);
}
