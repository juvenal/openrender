/* GitHub #121 contract-test shader (tests/shading_contract). rendererinfo() against the real renderer: "version" (four floats) asked for as a float. The destination is one float with guards around it: the call returns 0 and writes nothing (RISpec 3.2 section 15.8). The guards are filled by option("FrameAspectRatio") and compared with a fresh read of it, so that the compiler can not fold them to constants; they stand on both sides of each destination, because the order of the locals in memory is the compiler's. Ci = (the call's result: 0, 0, guards intact: 8); Oi = (destination untouched: 1, 0, 0). */
surface cm_fd_rendererinfo()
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

    float r1 = rendererinfo("version", d1);

    float chk = -1;
    option("FrameAspectRatio", chk);
    float guards = ((b1a == chk) ? 1 : 0) + ((b1b == chk) ? 1 : 0) + ((b1c == chk) ? 1 : 0) + ((b1d == chk) ? 1 : 0) + ((a1a == chk) ? 1 : 0) + ((a1b == chk) ? 1 : 0) + ((a1c == chk) ? 1 : 0) + ((a1d == chk) ? 1 : 0);
    float u1 = (d1 == -4) ? 1 : 0;

    Ci = color(r1, 0, guards);
    Oi = color(u1, 0, 0);
}
