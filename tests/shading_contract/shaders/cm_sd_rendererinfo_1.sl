/* GitHub #504 probe (generated). rendererinfo() with each stored name into destination group 1. Ci, Oi hold, per destination, the sum over the stored names (k) of (result + 2 * written) * 4^k. */
surface cm_sd_rendererinfo_1()
{
    float r = 0;
    float c0 = 0;
    float c1 = 0;
    float c2 = 0;
    float c3 = 0;
    float c4 = 0;
    float c5 = 0;
    {
        uniform float d[2] = {-4,-4};
        float code = 0;
        d[0] = -4; d[1] = -4;
        r = rendererinfo("renderer", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4)) ? 1 : 0)) * 1;
        d[0] = -4; d[1] = -4;
        r = rendererinfo("version", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4)) ? 1 : 0)) * 4;
        c0 = code;
    }
    {
        uniform float d[3] = {-4,-4,-4};
        float code = 0;
        d[0] = -4; d[1] = -4; d[2] = -4;
        r = rendererinfo("renderer", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4)) ? 1 : 0)) * 1;
        d[0] = -4; d[1] = -4; d[2] = -4;
        r = rendererinfo("version", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4)) ? 1 : 0)) * 4;
        c1 = code;
    }
    {
        uniform float d[4] = {-4,-4,-4,-4};
        float code = 0;
        d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4;
        r = rendererinfo("renderer", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4 || d[3] != -4)) ? 1 : 0)) * 1;
        d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4;
        r = rendererinfo("version", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4 || d[3] != -4)) ? 1 : 0)) * 4;
        c2 = code;
    }
    {
        uniform string d[2] = {"unset","unset"};
        float code = 0;
        d[0] = "unset"; d[1] = "unset";
        r = rendererinfo("renderer", d);
        code += (r + 2 * (((d[0] != "unset" || d[1] != "unset")) ? 1 : 0)) * 1;
        d[0] = "unset"; d[1] = "unset";
        r = rendererinfo("version", d);
        code += (r + 2 * (((d[0] != "unset" || d[1] != "unset")) ? 1 : 0)) * 4;
        c3 = code;
    }
    Ci = color(c0, c1, c2);
    Oi = color(c3, c4, 0);
}
