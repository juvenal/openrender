/* GitHub #146 test imager (tests/imager/shaders): calcnormal run with no shaded object. Ci is the result; the preset value shows whether the call ran. */
imager ni_calcnormal()
{
Ci = color(calculatenormal(P));
}
