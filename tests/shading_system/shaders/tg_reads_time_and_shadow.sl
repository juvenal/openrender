surface tg_reads_time_and_shadow() { float s = 0; illuminance(P) { s += shadow("raytrace", P); } Ci = color(s, time, 0); Oi = 1; }
