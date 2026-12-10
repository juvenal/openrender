/*
 * softdistant: a distant light with a ray-traced shadow that can be blurred
 */
light
softdistant (float intensity = 1;
             color lightcolor = 1;
             point from = point "shader" (0,0,0),
                   to = point "shader" (0,0,1);
             string shadowname = "raytrace";
             float blur = 0;
             float samples = 1) {

    vector dir = to - from;

    solar (dir, 0) {
        color vis = 1;
        if (shadowname != "")
            vis = 1 - shadow(shadowname, Ps, "blur", blur, "samples", samples);
        Cl = vis * intensity * lightcolor;
    }
}
