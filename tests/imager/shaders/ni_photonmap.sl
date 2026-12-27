/* GitHub #146 test imager (tests/imager/shaders): photonmap run with no shaded object. Ci is the result; the preset value shows whether the call ran. */
imager ni_photonmap()
{
Ci = photonmap("ni_nomap.gpm", P, normal(0, 0, 1));
}
