/* spec 059 T020 probe: Du of a value in a transformation shader. No global variable is visible in a
 * transformation shader (rslo.cpp's global table has no SLC_TRANSFORMATION scope), so there is no varying
 * input to differentiate: the probe takes Du of a local. It compiles with the starting oshader because
 * the builtin mask is not enforced; the renderer has no caller for this shader type. */
transformation du_transformation()
{
    float px = 1;
    float d = Du(px);
}
