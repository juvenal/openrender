/**
 * painted_grey(): test shader (GitHub #297). paintedplastic with the texture read as a FLOAT, so a one-channel texture colours the
 * surface grey the RISpec 3.2 way. paintedplastic reads `color texture(...)`, and for a texture with one channel RISpec 3.2
 * (table 15.1, "fill") gives the two channels the file does not have the "fill" value, default 0: the colour is (g, 0, 0), a red
 * surface. The parity scenes texture-{png,exr}-{reyes,raytrace}.rib bake a grayscale source on purpose (see their header) and need
 * the grey; this shader gives it with no renderer special case.
 *
 * The lighting is paintedplastic's, line for line (shaders/paintedplastic.sl). Only the texture read differs.
 */
surface
painted_grey (float Ka = 1,
                    Kd = .5,
                    Ks = .5,
                    roughness = .1;
              color specularcolor = 1;
              string texturename = "") {

    Ci = Cs;
    if (texturename != "") {
        Ci *= float texture(texturename);
    }

    normal Nf = faceforward(normalize(N), I);

    Oi = Os;
    Ci = Os * (Ci * (Ka * ambient() + Kd * diffuse(Nf)) +
         specularcolor * Ks * specular(Nf, -normalize(I), roughness));
}
