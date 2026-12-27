/* GitHub #146 test imager (tests/imager/shaders): indirect run with no shaded object. Ci is the result; the preset value shows whether the call ran. */
imager ni_indirect()
{
color c = color(0.7, 0.7, 0.7);
    c = indirectdiffuse(P, normal(0, 0, 1), 4);
    Ci = c;
}
