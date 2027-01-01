/* GitHub #504 probe (generated). option() with each stored name into destination group 1. Ci, Oi hold, per destination, the sum over the stored names (k) of (result + 2 * written) * 4^k. */
surface cm_sd_option_1()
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
        r = option("FrameAspectRatio", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4)) ? 1 : 0)) * 1;
        d[0] = -4; d[1] = -4;
        r = option("Format", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4)) ? 1 : 0)) * 4;
        d[0] = -4; d[1] = -4;
        r = option("CropWindow", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4)) ? 1 : 0)) * 16;
        d[0] = -4; d[1] = -4;
        r = option("Shutter", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4)) ? 1 : 0)) * 64;
        d[0] = -4; d[1] = -4;
        r = option("sampling:sampler", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4)) ? 1 : 0)) * 256;
        c0 = code;
    }
    {
        uniform float d[3] = {-4,-4,-4};
        float code = 0;
        d[0] = -4; d[1] = -4; d[2] = -4;
        r = option("FrameAspectRatio", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4)) ? 1 : 0)) * 1;
        d[0] = -4; d[1] = -4; d[2] = -4;
        r = option("Format", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4)) ? 1 : 0)) * 4;
        d[0] = -4; d[1] = -4; d[2] = -4;
        r = option("CropWindow", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4)) ? 1 : 0)) * 16;
        d[0] = -4; d[1] = -4; d[2] = -4;
        r = option("Shutter", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4)) ? 1 : 0)) * 64;
        d[0] = -4; d[1] = -4; d[2] = -4;
        r = option("sampling:sampler", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4)) ? 1 : 0)) * 256;
        c1 = code;
    }
    {
        uniform float d[4] = {-4,-4,-4,-4};
        float code = 0;
        d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4;
        r = option("FrameAspectRatio", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4 || d[3] != -4)) ? 1 : 0)) * 1;
        d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4;
        r = option("Format", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4 || d[3] != -4)) ? 1 : 0)) * 4;
        d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4;
        r = option("CropWindow", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4 || d[3] != -4)) ? 1 : 0)) * 16;
        d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4;
        r = option("Shutter", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4 || d[3] != -4)) ? 1 : 0)) * 64;
        d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4;
        r = option("sampling:sampler", d);
        code += (r + 2 * (((d[0] != -4 || d[1] != -4 || d[2] != -4 || d[3] != -4)) ? 1 : 0)) * 256;
        c2 = code;
    }
    {
        uniform string d[2] = {"unset","unset"};
        float code = 0;
        d[0] = "unset"; d[1] = "unset";
        r = option("FrameAspectRatio", d);
        code += (r + 2 * (((d[0] != "unset" || d[1] != "unset")) ? 1 : 0)) * 1;
        d[0] = "unset"; d[1] = "unset";
        r = option("Format", d);
        code += (r + 2 * (((d[0] != "unset" || d[1] != "unset")) ? 1 : 0)) * 4;
        d[0] = "unset"; d[1] = "unset";
        r = option("CropWindow", d);
        code += (r + 2 * (((d[0] != "unset" || d[1] != "unset")) ? 1 : 0)) * 16;
        d[0] = "unset"; d[1] = "unset";
        r = option("Shutter", d);
        code += (r + 2 * (((d[0] != "unset" || d[1] != "unset")) ? 1 : 0)) * 64;
        d[0] = "unset"; d[1] = "unset";
        r = option("sampling:sampler", d);
        code += (r + 2 * (((d[0] != "unset" || d[1] != "unset")) ? 1 : 0)) * 256;
        c3 = code;
    }
    Ci = color(c0, c1, c2);
    Oi = color(c3, c4, 0);
}
