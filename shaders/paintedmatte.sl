/**
 * paintedmatte(): surface shader
 *
 * openRender: RenderMan compliant renderer
 */

surface
paintedmatte (float Ka = 1,
                    Kd = 1;
              string texname = "") {

    normal Nf = faceforward(normalize(N), I);

    Ci = Cs;
    if (texname != "") {
        Ci *= texture(texname);
    }

    Oi = Os;
    Ci = Os * (Ci * (Ka * ambient() + Kd * diffuse(Nf)));
}
