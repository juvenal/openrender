/* GitHub #543 (compile only): a varying expression as an option value of the builtins that take a parameter list, except gather(): RISpec 3.2 Tables 15.1 and 15.2 make
 * "blur", "sblur", "tblur" and the shadow "bias" varying, and the RISpec 3.3 draft does the same for transmission()'s "samples", "samplecone" and "samplebase". gather() takes
 * only a variable or a constant after an option name, a refusal of its own ("Gather was expecting a variable"): not part of this case. */
surface opt543_many(varying float r = 1)
{
    color c = texture("checkers.tif", s, t, "blur", r * 2, "sblur", r * 0.5, "tblur", r * 0.25, "width", r * 2);
    c += environment("checkers.tif", reflect(I, N), "blur", r * 2);
    float sh = shadow("checkers.tif", P, "bias", r * 0.01, "blur", r * 0.1);
    float o = occlusion(P, N, 16, "maxdist", r * 2, "coneangle", r * 0.5, "bias", r * 0.01);
    color d = indirectdiffuse(P, N, 16, "maxdist", r * 2, "bias", r * 0.01);
    color tr = trace(P, N, "bias", r * 0.01);
    color tm = transmission(P, P + N, "bias", r * 0.01, "samples", r * 4, "samplecone", r * 0.1);
    float fs = filterstep(0.5, s, "width", r * 2);
    color pm = photonmap("nomap.gpm", P, N, "estimator", r * 10);
    Ci = c * sh + o + d + tr + tm + fs + pm;
    Oi = 1;
}
