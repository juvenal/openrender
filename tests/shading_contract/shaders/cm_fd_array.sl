/* GitHub #121 contract-test shader (tests/shading_contract). option("Format") (three floats) and option("CropWindow") (four floats) asked for through a uniform float[3] and a uniform float[4], each with a guard on both sides: the destination is as large as the stored value, so RISpec 3.2 section 15.8 has the value written and the call return 1, whatever the fix does about a destination that is too small. The guards are filled by option("FrameAspectRatio") and compared with a fresh read of it. Ci = (the two calls' results: 2, Format x, Format z); Oi = (CropWindow w, guards intact: 4, 0). */
surface cm_fd_array()
{
    uniform float gA = 0;
    option("FrameAspectRatio", gA);
    uniform float fmt[3] = {-1, -1, -1};
    uniform float gB = 0;
    option("FrameAspectRatio", gB);
    uniform float gC = 0;
    option("FrameAspectRatio", gC);
    uniform float crop[4] = {-1, -1, -1, -1};
    uniform float gD = 0;
    option("FrameAspectRatio", gD);

    float r1 = option("Format", fmt);
    float r2 = option("CropWindow", crop);

    float chk = -1;
    option("FrameAspectRatio", chk);
    float guards = ((gA == chk) ? 1 : 0) + ((gB == chk) ? 1 : 0) + ((gC == chk) ? 1 : 0) + ((gD == chk) ? 1 : 0);

    Ci = color(r1 + r2, fmt[0], fmt[2]);
    Oi = color(crop[3], guards, 0);
}
