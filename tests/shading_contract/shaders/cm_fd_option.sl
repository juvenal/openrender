/* GitHub #121 contract-test shader (tests/shading_contract). option() against the real renderer: "Format" (three floats) and "CropWindow" (four floats) asked for as a float. The destination of each call is one float with guards around it: each call returns 0 and writes nothing (RISpec 3.2 section 15.8). "FrameAspectRatio" (one float) asked for as a float is copied and returns 1. The guards are filled by option("FrameAspectRatio") and compared with a fresh read of it, so that the compiler can not fold them to constants; they stand on both sides of each destination, because the order of the locals in memory is the compiler's. Ci = (refused-call sum: 0, the copied call's result: 1, guards intact: 16); Oi = (destinations untouched: 3, the copied value, 0). */
surface cm_fd_option()
{
    float b1a = 0;
    option("FrameAspectRatio", b1a);
    float b1b = 0;
    option("FrameAspectRatio", b1b);
    float b1c = 0;
    option("FrameAspectRatio", b1c);
    float b1d = 0;
    option("FrameAspectRatio", b1d);
    float d1 = -4;
    float a1a = 0;
    option("FrameAspectRatio", a1a);
    float a1b = 0;
    option("FrameAspectRatio", a1b);
    float a1c = 0;
    option("FrameAspectRatio", a1c);
    float a1d = 0;
    option("FrameAspectRatio", a1d);
    float b2a = 0;
    option("FrameAspectRatio", b2a);
    float b2b = 0;
    option("FrameAspectRatio", b2b);
    float b2c = 0;
    option("FrameAspectRatio", b2c);
    float b2d = 0;
    option("FrameAspectRatio", b2d);
    float d2 = -4;
    float a2a = 0;
    option("FrameAspectRatio", a2a);
    float a2b = 0;
    option("FrameAspectRatio", a2b);
    float a2c = 0;
    option("FrameAspectRatio", a2c);
    float a2d = 0;
    option("FrameAspectRatio", a2d);
    float dok = -5;

    float r1 = option("Format", d1);
    float r2 = option("CropWindow", d2);
    float r4 = option("FrameAspectRatio", dok);

    float chk = -1;
    option("FrameAspectRatio", chk);
    float guards = ((b1a == chk) ? 1 : 0) + ((b1b == chk) ? 1 : 0) + ((b1c == chk) ? 1 : 0) + ((b1d == chk) ? 1 : 0) + ((a1a == chk) ? 1 : 0) + ((a1b == chk) ? 1 : 0) + ((a1c == chk) ? 1 : 0) + ((a1d == chk) ? 1 : 0) + ((b2a == chk) ? 1 : 0) + ((b2b == chk) ? 1 : 0) + ((b2c == chk) ? 1 : 0) + ((b2d == chk) ? 1 : 0) + ((a2a == chk) ? 1 : 0) + ((a2b == chk) ? 1 : 0) + ((a2c == chk) ? 1 : 0) + ((a2d == chk) ? 1 : 0);
    float u1 = (d1 == -4) ? 1 : 0;
    float u2 = (d2 == -4) ? 1 : 0;

    Ci = color(r1 + 2 * r2, r4, guards);
    Oi = color(u1 + 2 * u2, dok, 0);
}
