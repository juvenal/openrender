/* Spec 060 (FR-012, FR-013, FR-018, US3): the whole parameter list of a shadow() call at once: every parameter of RISpec 3.2 Table 15.2 ("blur", "sblur",
 * "tblur", "width", "swidth", "twidth", "samples", "bias", "filter"), the ones transmission() takes ("samples", "samplecone", "samplebase", "label",
 * "subset", "hitmode", "hitsides", "minsamples") and Pixie's ("maxdist", "fill"), and the old spelling "sampleBase". A name the call refuses prints
 * "Unknown parameter" on stderr (the test fails on that text). Every neutral value leaves the call as it would be with no list: blur and the one-sided
 * blurs 0, the widths 1, "bias" the default 0.01, the box filter, "fill" 0. The knobs a test turns are the parameters of the shader: the map (a name,
 * or "raytrace" for the traced form), "samples", "samplecone", "samplebase" (both spellings, the same value) and "maxdist".
 * Ci is (float form, colour form red, number of lights / 4): the third channel proves the loop ran. */
surface shadow_params_probe(uniform string map = "raytrace"; uniform float samples = 1; uniform float samplecone = 0; uniform float samplebase = 1;
                            uniform float maxdist = 1e30)
{
    float s = 0, n = 0;
    color c = 0;
    illuminance(P) {
        s += shadow(map, P, "blur", 0, "sblur", 0, "tblur", 0, "width", 1, "swidth", 1, "twidth", 1, "samples", samples, "bias", 0.01, "filter", "box",
                    "fill", 0, "samplecone", samplecone, "samplebase", samplebase, "sampleBase", samplebase, "maxdist", maxdist, "label", "",
                    "minsamples", 1, "subset", "", "hitmode", "primitive", "hitsides", "front");
        c += shadow(map, P, "blur", 0, "sblur", 0, "tblur", 0, "width", 1, "swidth", 1, "twidth", 1, "samples", samples, "bias", 0.01, "filter", "box",
                    "fill", 0, "samplecone", samplecone, "samplebase", samplebase, "sampleBase", samplebase, "maxdist", maxdist, "label", "",
                    "minsamples", 1, "subset", "", "hitmode", "primitive", "hitsides", "front");
        n += 1;
    }
    Ci = color(s, comp(c, 0), n / 4);
    Oi = 1;
}
