/* GitHub #504 probe (generated). rendererinfo() with each stored name into destination group 0. Ci, Oi hold, per destination, the sum over the stored names (k) of (result + 2 * written) * 4^k. */
surface cm_sd_rendererinfo_0()
{
    float r = 0;
    float c0 = 0;
    float c1 = 0;
    float c2 = 0;
    float c3 = 0;
    float c4 = 0;
    float c5 = 0;
    {
        float d = -4;
        float code = 0;
        d = -4;
        r = rendererinfo("renderer", d);
        code += (r + 2 * (((d != -4)) ? 1 : 0)) * 1;
        d = -4;
        r = rendererinfo("version", d);
        code += (r + 2 * (((d != -4)) ? 1 : 0)) * 4;
        c0 = code;
    }
    {
        color d = color(-4,-4,-4);
        float code = 0;
        d = color(-4,-4,-4);
        r = rendererinfo("renderer", d);
        code += (r + 2 * (((comp(d,0) != -4 || comp(d,1) != -4 || comp(d,2) != -4)) ? 1 : 0)) * 1;
        d = color(-4,-4,-4);
        r = rendererinfo("version", d);
        code += (r + 2 * (((comp(d,0) != -4 || comp(d,1) != -4 || comp(d,2) != -4)) ? 1 : 0)) * 4;
        c1 = code;
    }
    {
        point d = point(-4,-4,-4);
        float code = 0;
        d = point(-4,-4,-4);
        r = rendererinfo("renderer", d);
        code += (r + 2 * (((comp(d,0) != -4 || comp(d,1) != -4 || comp(d,2) != -4)) ? 1 : 0)) * 1;
        d = point(-4,-4,-4);
        r = rendererinfo("version", d);
        code += (r + 2 * (((comp(d,0) != -4 || comp(d,1) != -4 || comp(d,2) != -4)) ? 1 : 0)) * 4;
        c2 = code;
    }
    {
        matrix d = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
        float code = 0;
        d = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
        r = rendererinfo("renderer", d);
        code += (r + 2 * (((comp(d,0,0) != -4 || comp(d,1,1) != -4 || comp(d,3,3) != -4 || comp(d,3,2) != -4 || comp(d,0,1) != -4)) ? 1 : 0)) * 1;
        d = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
        r = rendererinfo("version", d);
        code += (r + 2 * (((comp(d,0,0) != -4 || comp(d,1,1) != -4 || comp(d,3,3) != -4 || comp(d,3,2) != -4 || comp(d,0,1) != -4)) ? 1 : 0)) * 4;
        c3 = code;
    }
    {
        string d = "unset";
        float code = 0;
        d = "unset";
        r = rendererinfo("renderer", d);
        code += (r + 2 * (((d != "unset")) ? 1 : 0)) * 1;
        d = "unset";
        r = rendererinfo("version", d);
        code += (r + 2 * (((d != "unset")) ? 1 : 0)) * 4;
        c4 = code;
    }
    Ci = color(c0, c1, c2);
    Oi = color(c3, c4, 0);
}
