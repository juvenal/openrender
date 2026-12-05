surface tg_shadow_only() { float s = 0; illuminance(P) { s += shadow("raytrace", P); } Ci = color(s, 0, 0); Oi = 1; }
