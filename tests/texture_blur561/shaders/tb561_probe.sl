/* GitHub #561: texture() of the stripes with the blur options given as the parameters, 16 samples (the blur jitters a sample only when there is more than one).
 * One call, so that every render draws the same samples (the draws are keyed by the shader's identity and the call site): a "sblur" or "tblur" of -1 is "not given",
 * and so is a "blur" of 0. The lookup stays inside [0.25, 0.75], away from the black that a plain TIFF returns outside the unit square. */
surface tb561_probe(uniform string map = ""; uniform float b = 0, sb = -1, tb = -1)
{
    Ci = texture(map, 0.25 + 0.5 * s, 0.25 + 0.5 * t, "samples", 16, "blur", b, "sblur", sb, "tblur", tb);
    Ci = color(floor(comp(Ci, 0) * 1024 + 0.5) / 1024); // whole steps of 1/1024: a blur that moves nothing differs from its twin by a last bit at most
    Oi = 1;
}
