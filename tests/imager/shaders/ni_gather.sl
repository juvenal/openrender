/* GitHub #146 test imager (tests/imager/shaders): gather run with no shaded object. Ci is the result; the preset value shows whether the call ran. */
imager ni_gather()
{
float n = 0;
    color hit = 0;
    gather("illuminance", P, vector(0, 0, 1), 0.5, 4, "surface:Ci", hit) {
        n += 1;
    }
    Ci = color(n, n, n);
}
