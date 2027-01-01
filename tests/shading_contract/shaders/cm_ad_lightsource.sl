/* GitHub #505 probe (generated). lightsource() into array and wide destinations in an illuminance loop over one light (cm_ad_light): per destination and parameter k, (result + 2 * the outcome the rule gives: every element copied, or nothing written for a refusal) * 4^k. */
surface cm_ad_lightsource()
{
    float r = 0;
    float c0 = 0;
    float c1 = 0;
    float c2 = 0;
    float c3 = 0;
    float c4 = 0;
    float c5 = 0;
    {
        float slot = 0;
        illuminance(P, N, PI / 2) {
            {
                uniform float d[3] = {-4,-4,-4};
                float code = 0;
                d[0] = -4; d[1] = -4; d[2] = -4;
                r = lightsource("pfa3", d);
                code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3) ? 1 : 0)) * 1;
                d[0] = -4; d[1] = -4; d[2] = -4;
                r = lightsource("pc", d);
                code += (r + 2 * ((d[0] == 0.25 && d[1] == 0.5 && d[2] == 0.75) ? 1 : 0)) * 4;
                d[0] = -4; d[1] = -4; d[2] = -4;
                r = lightsource("pf", d);
                code += (r + 2 * ((d[0] != -4 || d[1] != -4 || d[2] != -4) ? 1 : 0)) * 16;
                d[0] = -4; d[1] = -4; d[2] = -4;
                r = lightsource("pfa6", d);
                code += (r + 2 * ((d[0] != -4 || d[1] != -4 || d[2] != -4) ? 1 : 0)) * 64;
                slot += code * 1;
            }
        }
        illuminance(P, N, PI / 2) {
            {
                float d[3] = {-4,-4,-4};
                float code = 0;
                d[0] = -4; d[1] = -4; d[2] = -4;
                r = lightsource("pfa3", d);
                code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3) ? 1 : 0)) * 1;
                d[0] = -4; d[1] = -4; d[2] = -4;
                r = lightsource("pc", d);
                code += (r + 2 * ((d[0] == 0.25 && d[1] == 0.5 && d[2] == 0.75) ? 1 : 0)) * 4;
                d[0] = -4; d[1] = -4; d[2] = -4;
                r = lightsource("pf", d);
                code += (r + 2 * ((d[0] != -4 || d[1] != -4 || d[2] != -4) ? 1 : 0)) * 16;
                d[0] = -4; d[1] = -4; d[2] = -4;
                r = lightsource("pfa6", d);
                code += (r + 2 * ((d[0] != -4 || d[1] != -4 || d[2] != -4) ? 1 : 0)) * 64;
                slot += code * 256;
            }
        }
        illuminance(P, N, PI / 2) {
            {
                uniform float d[6] = {-4,-4,-4,-4,-4,-4};
                float code = 0;
                d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
                r = lightsource("pfa6", d);
                code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6) ? 1 : 0)) * 1;
                d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
                r = lightsource("pca2", d);
                code += (r + 2 * ((d[0] == 0.125 && d[1] == 0.25 && d[2] == 0.375 && d[3] == 0.5 && d[4] == 0.625 && d[5] == 0.75) ? 1 : 0)) * 4;
                slot += code * 65536;
            }
        }
        c0 = slot;
    }
    {
        float slot = 0;
        illuminance(P, N, PI / 2) {
            {
                float d[6] = {-4,-4,-4,-4,-4,-4};
                float code = 0;
                d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
                r = lightsource("pfa6", d);
                code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6) ? 1 : 0)) * 1;
                d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
                r = lightsource("pca2", d);
                code += (r + 2 * ((d[0] == 0.125 && d[1] == 0.25 && d[2] == 0.375 && d[3] == 0.5 && d[4] == 0.625 && d[5] == 0.75) ? 1 : 0)) * 4;
                slot += code * 1;
            }
        }
        illuminance(P, N, PI / 2) {
            {
                uniform color d[2] = {color(-4,-4,-4),color(-4,-4,-4)};
                float code = 0;
                d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
                r = lightsource("pca2", d);
                code += (r + 2 * ((comp(d[0],0) == 0.125 && comp(d[0],1) == 0.25 && comp(d[0],2) == 0.375 && comp(d[1],0) == 0.5 && comp(d[1],1) == 0.625 && comp(d[1],2) == 0.75) ? 1 : 0)) * 1;
                d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
                r = lightsource("pfa6", d);
                code += (r + 2 * ((comp(d[0],0) == 1 && comp(d[0],1) == 2 && comp(d[0],2) == 3 && comp(d[1],0) == 4 && comp(d[1],1) == 5 && comp(d[1],2) == 6) ? 1 : 0)) * 4;
                d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
                r = lightsource("ppa2", d);
                code += (r + 2 * ((comp(d[0],0) == 11 && comp(d[0],1) == 12 && comp(d[0],2) == 13 && comp(d[1],0) == 14 && comp(d[1],1) == 15 && comp(d[1],2) == 16) ? 1 : 0)) * 16;
                d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
                r = lightsource("pfa3", d);
                code += (r + 2 * ((comp(d[0],0) != -4 || comp(d[0],1) != -4 || comp(d[0],2) != -4 || comp(d[1],0) != -4 || comp(d[1],1) != -4 || comp(d[1],2) != -4) ? 1 : 0)) * 64;
                slot += code * 16;
            }
        }
        illuminance(P, N, PI / 2) {
            {
                color d[2] = {color(-4,-4,-4),color(-4,-4,-4)};
                float code = 0;
                d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
                r = lightsource("pca2", d);
                code += (r + 2 * ((comp(d[0],0) == 0.125 && comp(d[0],1) == 0.25 && comp(d[0],2) == 0.375 && comp(d[1],0) == 0.5 && comp(d[1],1) == 0.625 && comp(d[1],2) == 0.75) ? 1 : 0)) * 1;
                d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
                r = lightsource("pfa6", d);
                code += (r + 2 * ((comp(d[0],0) == 1 && comp(d[0],1) == 2 && comp(d[0],2) == 3 && comp(d[1],0) == 4 && comp(d[1],1) == 5 && comp(d[1],2) == 6) ? 1 : 0)) * 4;
                d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
                r = lightsource("ppa2", d);
                code += (r + 2 * ((comp(d[0],0) == 11 && comp(d[0],1) == 12 && comp(d[0],2) == 13 && comp(d[1],0) == 14 && comp(d[1],1) == 15 && comp(d[1],2) == 16) ? 1 : 0)) * 16;
                d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
                r = lightsource("pfa3", d);
                code += (r + 2 * ((comp(d[0],0) != -4 || comp(d[0],1) != -4 || comp(d[0],2) != -4 || comp(d[1],0) != -4 || comp(d[1],1) != -4 || comp(d[1],2) != -4) ? 1 : 0)) * 64;
                slot += code * 4096;
            }
        }
        illuminance(P, N, PI / 2) {
            {
                uniform string d[2] = {"unset","unset"};
                float code = 0;
                d[0] = "unset"; d[1] = "unset";
                r = lightsource("psa2", d);
                code += (r + 2 * ((d[0] == "a" && d[1] == "b") ? 1 : 0)) * 1;
                slot += code * 1048576;
            }
        }
        c1 = slot;
    }
    {
        float slot = 0;
        illuminance(P, N, PI / 2) {
            {
                uniform float d[16] = {-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4};
                float code = 0;
                d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4; d[6] = -4; d[7] = -4; d[8] = -4; d[9] = -4; d[10] = -4; d[11] = -4; d[12] = -4; d[13] = -4; d[14] = -4; d[15] = -4;
                r = lightsource("pm", d);
                code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6 && d[6] == 7 && d[7] == 8 && d[8] == 9 && d[9] == 10 && d[10] == 11 && d[11] == 12 && d[12] == 13 && d[13] == 14 && d[14] == 15 && d[15] == 16) ? 1 : 0)) * 1;
                d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4; d[6] = -4; d[7] = -4; d[8] = -4; d[9] = -4; d[10] = -4; d[11] = -4; d[12] = -4; d[13] = -4; d[14] = -4; d[15] = -4;
                r = lightsource("pfa16", d);
                code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6 && d[6] == 7 && d[7] == 8 && d[8] == 9 && d[9] == 10 && d[10] == 11 && d[11] == 12 && d[12] == 13 && d[13] == 14 && d[14] == 15 && d[15] == 16) ? 1 : 0)) * 4;
                slot += code * 1;
            }
        }
        illuminance(P, N, PI / 2) {
            {
                float d[16] = {-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4};
                float code = 0;
                d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4; d[6] = -4; d[7] = -4; d[8] = -4; d[9] = -4; d[10] = -4; d[11] = -4; d[12] = -4; d[13] = -4; d[14] = -4; d[15] = -4;
                r = lightsource("pm", d);
                code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6 && d[6] == 7 && d[7] == 8 && d[8] == 9 && d[9] == 10 && d[10] == 11 && d[11] == 12 && d[12] == 13 && d[13] == 14 && d[14] == 15 && d[15] == 16) ? 1 : 0)) * 1;
                d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4; d[6] = -4; d[7] = -4; d[8] = -4; d[9] = -4; d[10] = -4; d[11] = -4; d[12] = -4; d[13] = -4; d[14] = -4; d[15] = -4;
                r = lightsource("pfa16", d);
                code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6 && d[6] == 7 && d[7] == 8 && d[8] == 9 && d[9] == 10 && d[10] == 11 && d[11] == 12 && d[12] == 13 && d[13] == 14 && d[14] == 15 && d[15] == 16) ? 1 : 0)) * 4;
                slot += code * 16;
            }
        }
        illuminance(P, N, PI / 2) {
            {
                uniform color d = color(-4,-4,-4);
                float code = 0;
                d = color(-4,-4,-4);
                r = lightsource("pc", d);
                code += (r + 2 * ((comp(d,0) == 0.25 && comp(d,1) == 0.5 && comp(d,2) == 0.75) ? 1 : 0)) * 1;
                d = color(-4,-4,-4);
                r = lightsource("pfa3", d);
                code += (r + 2 * ((comp(d,0) == 1 && comp(d,1) == 2 && comp(d,2) == 3) ? 1 : 0)) * 4;
                slot += code * 256;
            }
        }
        illuminance(P, N, PI / 2) {
            {
                color d = color(-4,-4,-4);
                float code = 0;
                d = color(-4,-4,-4);
                r = lightsource("pc", d);
                code += (r + 2 * ((comp(d,0) == 0.25 && comp(d,1) == 0.5 && comp(d,2) == 0.75) ? 1 : 0)) * 1;
                d = color(-4,-4,-4);
                r = lightsource("pfa3", d);
                code += (r + 2 * ((comp(d,0) == 1 && comp(d,1) == 2 && comp(d,2) == 3) ? 1 : 0)) * 4;
                slot += code * 4096;
            }
        }
        c2 = slot;
    }
    Ci = color(c0, c1, c2);
    Oi = color(c3, c4, c5);
}
