/* the traced shadow() names no time global: its PARAMETER_TIME comes from the builtin's row, which the stored mask keeps */
surface shadow_only() { float s = 0; illuminance(P) { s += shadow("raytrace", P); } Ci = color(s, 0, 0); Oi = 1; }
