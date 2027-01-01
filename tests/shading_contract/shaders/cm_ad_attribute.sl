/* GitHub #505 probe (generated). attribute() into array and wide destinations: for each destination and matching stored name k (four per digit pair), (result + 2 * every element copied) * 4^k, packed 11 digits to a slot. */
surface cm_ad_attribute()
{
    float r = 0;
    uniform float ru = 0;
    float c0 = 0;
    float c1 = 0;
    float c2 = 0;
    float c3 = 0;
    float c4 = 0;
    float c5 = 0;
    {
        float slot = 0;
        {
            uniform float d[3] = {-4,-4,-4};
            float code = 0;
            d[0] = -4; d[1] = -4; d[2] = -4;
            ru = attribute("user:pfa3", d);
            code += (ru + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3) ? 1 : 0)) * 1;
            d[0] = -4; d[1] = -4; d[2] = -4;
            ru = attribute("user:pc", d);
            code += (ru + 2 * ((d[0] == 0.25 && d[1] == 0.5 && d[2] == 0.75) ? 1 : 0)) * 4;
            d[0] = -4; d[1] = -4; d[2] = -4;
            ru = attribute("user:pp", d);
            code += (ru + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3) ? 1 : 0)) * 16;
            d[0] = -4; d[1] = -4; d[2] = -4;
            ru = attribute("user:pv", d);
            code += (ru + 2 * ((d[0] == 4 && d[1] == 5 && d[2] == 6) ? 1 : 0)) * 64;
            d[0] = -4; d[1] = -4; d[2] = -4;
            ru = attribute("user:pn", d);
            code += (ru + 2 * ((d[0] == 7 && d[1] == 8 && d[2] == 9) ? 1 : 0)) * 256;
            slot += code * 1;
        }
        {
            float d[3] = {-4,-4,-4};
            float code = 0;
            d[0] = -4; d[1] = -4; d[2] = -4;
            r = attribute("user:pfa3", d);
            code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3) ? 1 : 0)) * 1;
            d[0] = -4; d[1] = -4; d[2] = -4;
            r = attribute("user:pc", d);
            code += (r + 2 * ((d[0] == 0.25 && d[1] == 0.5 && d[2] == 0.75) ? 1 : 0)) * 4;
            d[0] = -4; d[1] = -4; d[2] = -4;
            r = attribute("user:pp", d);
            code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3) ? 1 : 0)) * 16;
            d[0] = -4; d[1] = -4; d[2] = -4;
            r = attribute("user:pv", d);
            code += (r + 2 * ((d[0] == 4 && d[1] == 5 && d[2] == 6) ? 1 : 0)) * 64;
            d[0] = -4; d[1] = -4; d[2] = -4;
            r = attribute("user:pn", d);
            code += (r + 2 * ((d[0] == 7 && d[1] == 8 && d[2] == 9) ? 1 : 0)) * 256;
            slot += code * 1024;
        }
        {
            uniform float d[2] = {-4,-4};
            float code = 0;
            d[0] = -4; d[1] = -4;
            ru = attribute("user:pfa2", d);
            code += (ru + 2 * ((d[0] == 1 && d[1] == 2) ? 1 : 0)) * 1;
            slot += code * 1048576;
        }
        c0 = slot;
    }
    {
        float slot = 0;
        {
            float d[2] = {-4,-4};
            float code = 0;
            d[0] = -4; d[1] = -4;
            r = attribute("user:pfa2", d);
            code += (r + 2 * ((d[0] == 1 && d[1] == 2) ? 1 : 0)) * 1;
            slot += code * 1;
        }
        {
            uniform float d[6] = {-4,-4,-4,-4,-4,-4};
            float code = 0;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
            ru = attribute("user:pfa6", d);
            code += (ru + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6) ? 1 : 0)) * 1;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
            ru = attribute("user:pca2", d);
            code += (ru + 2 * ((d[0] == 0.125 && d[1] == 0.25 && d[2] == 0.375 && d[3] == 0.5 && d[4] == 0.625 && d[5] == 0.75) ? 1 : 0)) * 4;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
            ru = attribute("user:ppa2", d);
            code += (ru + 2 * ((d[0] == 11 && d[1] == 12 && d[2] == 13 && d[3] == 14 && d[4] == 15 && d[5] == 16) ? 1 : 0)) * 16;
            slot += code * 4;
        }
        {
            float d[6] = {-4,-4,-4,-4,-4,-4};
            float code = 0;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
            r = attribute("user:pfa6", d);
            code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6) ? 1 : 0)) * 1;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
            r = attribute("user:pca2", d);
            code += (r + 2 * ((d[0] == 0.125 && d[1] == 0.25 && d[2] == 0.375 && d[3] == 0.5 && d[4] == 0.625 && d[5] == 0.75) ? 1 : 0)) * 4;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4;
            r = attribute("user:ppa2", d);
            code += (r + 2 * ((d[0] == 11 && d[1] == 12 && d[2] == 13 && d[3] == 14 && d[4] == 15 && d[5] == 16) ? 1 : 0)) * 16;
            slot += code * 256;
        }
        {
            uniform float d[16] = {-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4};
            float code = 0;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4; d[6] = -4; d[7] = -4; d[8] = -4; d[9] = -4; d[10] = -4; d[11] = -4; d[12] = -4; d[13] = -4; d[14] = -4; d[15] = -4;
            ru = attribute("user:pm", d);
            code += (ru + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6 && d[6] == 7 && d[7] == 8 && d[8] == 9 && d[9] == 10 && d[10] == 11 && d[11] == 12 && d[12] == 13 && d[13] == 14 && d[14] == 15 && d[15] == 16) ? 1 : 0)) * 1;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4; d[6] = -4; d[7] = -4; d[8] = -4; d[9] = -4; d[10] = -4; d[11] = -4; d[12] = -4; d[13] = -4; d[14] = -4; d[15] = -4;
            ru = attribute("user:pfa16", d);
            code += (ru + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6 && d[6] == 7 && d[7] == 8 && d[8] == 9 && d[9] == 10 && d[10] == 11 && d[11] == 12 && d[12] == 13 && d[13] == 14 && d[14] == 15 && d[15] == 16) ? 1 : 0)) * 4;
            slot += code * 16384;
        }
        {
            float d[16] = {-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4};
            float code = 0;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4; d[6] = -4; d[7] = -4; d[8] = -4; d[9] = -4; d[10] = -4; d[11] = -4; d[12] = -4; d[13] = -4; d[14] = -4; d[15] = -4;
            r = attribute("user:pm", d);
            code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6 && d[6] == 7 && d[7] == 8 && d[8] == 9 && d[9] == 10 && d[10] == 11 && d[11] == 12 && d[12] == 13 && d[13] == 14 && d[14] == 15 && d[15] == 16) ? 1 : 0)) * 1;
            d[0] = -4; d[1] = -4; d[2] = -4; d[3] = -4; d[4] = -4; d[5] = -4; d[6] = -4; d[7] = -4; d[8] = -4; d[9] = -4; d[10] = -4; d[11] = -4; d[12] = -4; d[13] = -4; d[14] = -4; d[15] = -4;
            r = attribute("user:pfa16", d);
            code += (r + 2 * ((d[0] == 1 && d[1] == 2 && d[2] == 3 && d[3] == 4 && d[4] == 5 && d[5] == 6 && d[6] == 7 && d[7] == 8 && d[8] == 9 && d[9] == 10 && d[10] == 11 && d[11] == 12 && d[12] == 13 && d[13] == 14 && d[14] == 15 && d[15] == 16) ? 1 : 0)) * 4;
            slot += code * 262144;
        }
        c1 = slot;
    }
    {
        float slot = 0;
        {
            uniform color d[2] = {color(-4,-4,-4),color(-4,-4,-4)};
            float code = 0;
            d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
            ru = attribute("user:pca2", d);
            code += (ru + 2 * ((comp(d[0],0) == 0.125 && comp(d[0],1) == 0.25 && comp(d[0],2) == 0.375 && comp(d[1],0) == 0.5 && comp(d[1],1) == 0.625 && comp(d[1],2) == 0.75) ? 1 : 0)) * 1;
            d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
            ru = attribute("user:pfa6", d);
            code += (ru + 2 * ((comp(d[0],0) == 1 && comp(d[0],1) == 2 && comp(d[0],2) == 3 && comp(d[1],0) == 4 && comp(d[1],1) == 5 && comp(d[1],2) == 6) ? 1 : 0)) * 4;
            d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
            ru = attribute("user:ppa2", d);
            code += (ru + 2 * ((comp(d[0],0) == 11 && comp(d[0],1) == 12 && comp(d[0],2) == 13 && comp(d[1],0) == 14 && comp(d[1],1) == 15 && comp(d[1],2) == 16) ? 1 : 0)) * 16;
            slot += code * 1;
        }
        {
            color d[2] = {color(-4,-4,-4),color(-4,-4,-4)};
            float code = 0;
            d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
            r = attribute("user:pca2", d);
            code += (r + 2 * ((comp(d[0],0) == 0.125 && comp(d[0],1) == 0.25 && comp(d[0],2) == 0.375 && comp(d[1],0) == 0.5 && comp(d[1],1) == 0.625 && comp(d[1],2) == 0.75) ? 1 : 0)) * 1;
            d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
            r = attribute("user:pfa6", d);
            code += (r + 2 * ((comp(d[0],0) == 1 && comp(d[0],1) == 2 && comp(d[0],2) == 3 && comp(d[1],0) == 4 && comp(d[1],1) == 5 && comp(d[1],2) == 6) ? 1 : 0)) * 4;
            d[0] = color(-4,-4,-4); d[1] = color(-4,-4,-4);
            r = attribute("user:ppa2", d);
            code += (r + 2 * ((comp(d[0],0) == 11 && comp(d[0],1) == 12 && comp(d[0],2) == 13 && comp(d[1],0) == 14 && comp(d[1],1) == 15 && comp(d[1],2) == 16) ? 1 : 0)) * 16;
            slot += code * 64;
        }
        {
            uniform point d[2] = {point(-4,-4,-4),point(-4,-4,-4)};
            float code = 0;
            d[0] = point(-4,-4,-4); d[1] = point(-4,-4,-4);
            ru = attribute("user:ppa2", d);
            code += (ru + 2 * ((comp(d[0],0) == 11 && comp(d[0],1) == 12 && comp(d[0],2) == 13 && comp(d[1],0) == 14 && comp(d[1],1) == 15 && comp(d[1],2) == 16) ? 1 : 0)) * 1;
            d[0] = point(-4,-4,-4); d[1] = point(-4,-4,-4);
            ru = attribute("user:pca2", d);
            code += (ru + 2 * ((comp(d[0],0) == 0.125 && comp(d[0],1) == 0.25 && comp(d[0],2) == 0.375 && comp(d[1],0) == 0.5 && comp(d[1],1) == 0.625 && comp(d[1],2) == 0.75) ? 1 : 0)) * 4;
            d[0] = point(-4,-4,-4); d[1] = point(-4,-4,-4);
            ru = attribute("user:pfa6", d);
            code += (ru + 2 * ((comp(d[0],0) == 1 && comp(d[0],1) == 2 && comp(d[0],2) == 3 && comp(d[1],0) == 4 && comp(d[1],1) == 5 && comp(d[1],2) == 6) ? 1 : 0)) * 16;
            slot += code * 4096;
        }
        c2 = slot;
    }
    {
        float slot = 0;
        {
            point d[2] = {point(-4,-4,-4),point(-4,-4,-4)};
            float code = 0;
            d[0] = point(-4,-4,-4); d[1] = point(-4,-4,-4);
            r = attribute("user:ppa2", d);
            code += (r + 2 * ((comp(d[0],0) == 11 && comp(d[0],1) == 12 && comp(d[0],2) == 13 && comp(d[1],0) == 14 && comp(d[1],1) == 15 && comp(d[1],2) == 16) ? 1 : 0)) * 1;
            d[0] = point(-4,-4,-4); d[1] = point(-4,-4,-4);
            r = attribute("user:pca2", d);
            code += (r + 2 * ((comp(d[0],0) == 0.125 && comp(d[0],1) == 0.25 && comp(d[0],2) == 0.375 && comp(d[1],0) == 0.5 && comp(d[1],1) == 0.625 && comp(d[1],2) == 0.75) ? 1 : 0)) * 4;
            d[0] = point(-4,-4,-4); d[1] = point(-4,-4,-4);
            r = attribute("user:pfa6", d);
            code += (r + 2 * ((comp(d[0],0) == 1 && comp(d[0],1) == 2 && comp(d[0],2) == 3 && comp(d[1],0) == 4 && comp(d[1],1) == 5 && comp(d[1],2) == 6) ? 1 : 0)) * 16;
            slot += code * 1;
        }
        {
            uniform matrix d[2] = {matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4),matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4)};
            float code = 0;
            d[0] = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4); d[1] = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            ru = attribute("user:pma2", d);
            code += (ru + 2 * ((comp(d[0],0,0) == 1 && comp(d[0],1,0) == 2 && comp(d[0],2,0) == 3 && comp(d[0],3,0) == 4 && comp(d[0],0,1) == 5 && comp(d[0],1,1) == 6 && comp(d[0],2,1) == 7 && comp(d[0],3,1) == 8 && comp(d[0],0,2) == 9 && comp(d[0],1,2) == 10 && comp(d[0],2,2) == 11 && comp(d[0],3,2) == 12 && comp(d[0],0,3) == 13 && comp(d[0],1,3) == 14 && comp(d[0],2,3) == 15 && comp(d[0],3,3) == 16 && comp(d[1],0,0) == 17 && comp(d[1],1,0) == 18 && comp(d[1],2,0) == 19 && comp(d[1],3,0) == 20 && comp(d[1],0,1) == 21 && comp(d[1],1,1) == 22 && comp(d[1],2,1) == 23 && comp(d[1],3,1) == 24 && comp(d[1],0,2) == 25 && comp(d[1],1,2) == 26 && comp(d[1],2,2) == 27 && comp(d[1],3,2) == 28 && comp(d[1],0,3) == 29 && comp(d[1],1,3) == 30 && comp(d[1],2,3) == 31 && comp(d[1],3,3) == 32) ? 1 : 0)) * 1;
            d[0] = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4); d[1] = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            ru = attribute("user:pfa32", d);
            code += (ru + 2 * ((comp(d[0],0,0) == 1 && comp(d[0],1,0) == 2 && comp(d[0],2,0) == 3 && comp(d[0],3,0) == 4 && comp(d[0],0,1) == 5 && comp(d[0],1,1) == 6 && comp(d[0],2,1) == 7 && comp(d[0],3,1) == 8 && comp(d[0],0,2) == 9 && comp(d[0],1,2) == 10 && comp(d[0],2,2) == 11 && comp(d[0],3,2) == 12 && comp(d[0],0,3) == 13 && comp(d[0],1,3) == 14 && comp(d[0],2,3) == 15 && comp(d[0],3,3) == 16 && comp(d[1],0,0) == 17 && comp(d[1],1,0) == 18 && comp(d[1],2,0) == 19 && comp(d[1],3,0) == 20 && comp(d[1],0,1) == 21 && comp(d[1],1,1) == 22 && comp(d[1],2,1) == 23 && comp(d[1],3,1) == 24 && comp(d[1],0,2) == 25 && comp(d[1],1,2) == 26 && comp(d[1],2,2) == 27 && comp(d[1],3,2) == 28 && comp(d[1],0,3) == 29 && comp(d[1],1,3) == 30 && comp(d[1],2,3) == 31 && comp(d[1],3,3) == 32) ? 1 : 0)) * 4;
            slot += code * 64;
        }
        {
            matrix d[2] = {matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4),matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4)};
            float code = 0;
            d[0] = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4); d[1] = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            r = attribute("user:pma2", d);
            code += (r + 2 * ((comp(d[0],0,0) == 1 && comp(d[0],1,0) == 2 && comp(d[0],2,0) == 3 && comp(d[0],3,0) == 4 && comp(d[0],0,1) == 5 && comp(d[0],1,1) == 6 && comp(d[0],2,1) == 7 && comp(d[0],3,1) == 8 && comp(d[0],0,2) == 9 && comp(d[0],1,2) == 10 && comp(d[0],2,2) == 11 && comp(d[0],3,2) == 12 && comp(d[0],0,3) == 13 && comp(d[0],1,3) == 14 && comp(d[0],2,3) == 15 && comp(d[0],3,3) == 16 && comp(d[1],0,0) == 17 && comp(d[1],1,0) == 18 && comp(d[1],2,0) == 19 && comp(d[1],3,0) == 20 && comp(d[1],0,1) == 21 && comp(d[1],1,1) == 22 && comp(d[1],2,1) == 23 && comp(d[1],3,1) == 24 && comp(d[1],0,2) == 25 && comp(d[1],1,2) == 26 && comp(d[1],2,2) == 27 && comp(d[1],3,2) == 28 && comp(d[1],0,3) == 29 && comp(d[1],1,3) == 30 && comp(d[1],2,3) == 31 && comp(d[1],3,3) == 32) ? 1 : 0)) * 1;
            d[0] = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4); d[1] = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            r = attribute("user:pfa32", d);
            code += (r + 2 * ((comp(d[0],0,0) == 1 && comp(d[0],1,0) == 2 && comp(d[0],2,0) == 3 && comp(d[0],3,0) == 4 && comp(d[0],0,1) == 5 && comp(d[0],1,1) == 6 && comp(d[0],2,1) == 7 && comp(d[0],3,1) == 8 && comp(d[0],0,2) == 9 && comp(d[0],1,2) == 10 && comp(d[0],2,2) == 11 && comp(d[0],3,2) == 12 && comp(d[0],0,3) == 13 && comp(d[0],1,3) == 14 && comp(d[0],2,3) == 15 && comp(d[0],3,3) == 16 && comp(d[1],0,0) == 17 && comp(d[1],1,0) == 18 && comp(d[1],2,0) == 19 && comp(d[1],3,0) == 20 && comp(d[1],0,1) == 21 && comp(d[1],1,1) == 22 && comp(d[1],2,1) == 23 && comp(d[1],3,1) == 24 && comp(d[1],0,2) == 25 && comp(d[1],1,2) == 26 && comp(d[1],2,2) == 27 && comp(d[1],3,2) == 28 && comp(d[1],0,3) == 29 && comp(d[1],1,3) == 30 && comp(d[1],2,3) == 31 && comp(d[1],3,3) == 32) ? 1 : 0)) * 4;
            slot += code * 1024;
        }
        {
            uniform string d[2] = {"unset","unset"};
            float code = 0;
            d[0] = "unset"; d[1] = "unset";
            ru = attribute("user:psa2", d);
            code += (ru + 2 * ((d[0] == "a" && d[1] == "b") ? 1 : 0)) * 1;
            slot += code * 16384;
        }
        c3 = slot;
    }
    {
        float slot = 0;
        {
            uniform color d = color(-4,-4,-4);
            float code = 0;
            d = color(-4,-4,-4);
            ru = attribute("user:pc", d);
            code += (ru + 2 * ((comp(d,0) == 0.25 && comp(d,1) == 0.5 && comp(d,2) == 0.75) ? 1 : 0)) * 1;
            d = color(-4,-4,-4);
            ru = attribute("user:pp", d);
            code += (ru + 2 * ((comp(d,0) == 1 && comp(d,1) == 2 && comp(d,2) == 3) ? 1 : 0)) * 4;
            d = color(-4,-4,-4);
            ru = attribute("user:pv", d);
            code += (ru + 2 * ((comp(d,0) == 4 && comp(d,1) == 5 && comp(d,2) == 6) ? 1 : 0)) * 16;
            d = color(-4,-4,-4);
            ru = attribute("user:pn", d);
            code += (ru + 2 * ((comp(d,0) == 7 && comp(d,1) == 8 && comp(d,2) == 9) ? 1 : 0)) * 64;
            d = color(-4,-4,-4);
            ru = attribute("user:pfa3", d);
            code += (ru + 2 * ((comp(d,0) == 1 && comp(d,1) == 2 && comp(d,2) == 3) ? 1 : 0)) * 256;
            slot += code * 1;
        }
        {
            color d = color(-4,-4,-4);
            float code = 0;
            d = color(-4,-4,-4);
            r = attribute("user:pc", d);
            code += (r + 2 * ((comp(d,0) == 0.25 && comp(d,1) == 0.5 && comp(d,2) == 0.75) ? 1 : 0)) * 1;
            d = color(-4,-4,-4);
            r = attribute("user:pp", d);
            code += (r + 2 * ((comp(d,0) == 1 && comp(d,1) == 2 && comp(d,2) == 3) ? 1 : 0)) * 4;
            d = color(-4,-4,-4);
            r = attribute("user:pv", d);
            code += (r + 2 * ((comp(d,0) == 4 && comp(d,1) == 5 && comp(d,2) == 6) ? 1 : 0)) * 16;
            d = color(-4,-4,-4);
            r = attribute("user:pn", d);
            code += (r + 2 * ((comp(d,0) == 7 && comp(d,1) == 8 && comp(d,2) == 9) ? 1 : 0)) * 64;
            d = color(-4,-4,-4);
            r = attribute("user:pfa3", d);
            code += (r + 2 * ((comp(d,0) == 1 && comp(d,1) == 2 && comp(d,2) == 3) ? 1 : 0)) * 256;
            slot += code * 1024;
        }
        c4 = slot;
    }
    {
        float slot = 0;
        {
            uniform matrix d = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            float code = 0;
            d = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            ru = attribute("user:pm", d);
            code += (ru + 2 * ((comp(d,0,0) == 1 && comp(d,1,0) == 2 && comp(d,2,0) == 3 && comp(d,3,0) == 4 && comp(d,0,1) == 5 && comp(d,1,1) == 6 && comp(d,2,1) == 7 && comp(d,3,1) == 8 && comp(d,0,2) == 9 && comp(d,1,2) == 10 && comp(d,2,2) == 11 && comp(d,3,2) == 12 && comp(d,0,3) == 13 && comp(d,1,3) == 14 && comp(d,2,3) == 15 && comp(d,3,3) == 16) ? 1 : 0)) * 1;
            d = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            ru = attribute("user:pfa16", d);
            code += (ru + 2 * ((comp(d,0,0) == 1 && comp(d,1,0) == 2 && comp(d,2,0) == 3 && comp(d,3,0) == 4 && comp(d,0,1) == 5 && comp(d,1,1) == 6 && comp(d,2,1) == 7 && comp(d,3,1) == 8 && comp(d,0,2) == 9 && comp(d,1,2) == 10 && comp(d,2,2) == 11 && comp(d,3,2) == 12 && comp(d,0,3) == 13 && comp(d,1,3) == 14 && comp(d,2,3) == 15 && comp(d,3,3) == 16) ? 1 : 0)) * 4;
            slot += code * 1;
        }
        {
            matrix d = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            float code = 0;
            d = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            r = attribute("user:pm", d);
            code += (r + 2 * ((comp(d,0,0) == 1 && comp(d,1,0) == 2 && comp(d,2,0) == 3 && comp(d,3,0) == 4 && comp(d,0,1) == 5 && comp(d,1,1) == 6 && comp(d,2,1) == 7 && comp(d,3,1) == 8 && comp(d,0,2) == 9 && comp(d,1,2) == 10 && comp(d,2,2) == 11 && comp(d,3,2) == 12 && comp(d,0,3) == 13 && comp(d,1,3) == 14 && comp(d,2,3) == 15 && comp(d,3,3) == 16) ? 1 : 0)) * 1;
            d = matrix(-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4,-4);
            r = attribute("user:pfa16", d);
            code += (r + 2 * ((comp(d,0,0) == 1 && comp(d,1,0) == 2 && comp(d,2,0) == 3 && comp(d,3,0) == 4 && comp(d,0,1) == 5 && comp(d,1,1) == 6 && comp(d,2,1) == 7 && comp(d,3,1) == 8 && comp(d,0,2) == 9 && comp(d,1,2) == 10 && comp(d,2,2) == 11 && comp(d,3,2) == 12 && comp(d,0,3) == 13 && comp(d,1,3) == 14 && comp(d,2,3) == 15 && comp(d,3,3) == 16) ? 1 : 0)) * 4;
            slot += code * 16;
        }
        c5 = slot;
    }
    Ci = color(c0, c1, c2);
    Oi = color(c3, c4, c5);
}
