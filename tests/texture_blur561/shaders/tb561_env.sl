/* GitHub #561: environment() with "sblur" and "tblur" (and "blur"): the parameters bind, no "Unknown parameter" (the map is the stripes image, read as an environment map). */
surface tb561_env(uniform string map = ""; uniform float b = 0, sb = -1, tb = -1)
{
    Ci = environment(map, vector(0.3, 0.2, 1), "blur", b, "sblur", sb, "tblur", tb);
    Oi = 1;
}
