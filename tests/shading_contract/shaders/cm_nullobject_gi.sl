/* GitHub #146 contract-test shader (tests/shading_contract). Run with no current object, as the imager does (FR-027): the lighting builtins read the object's attribute set for its light sources and must not dereference it. With no object they see no light source: Ci = (ambient() + diffuse() + specular() + phong(): 0, 0, 0); Oi = (the number of illuminance passes: 0, 0, 0). The GI builtins, gather() and calculatenormal() are covered by the imager tests (tests/imager/shaders). */
surface cm_nullobject_gi()
{
    normal nf = normal(0, 0, 1);
    vector vi = vector(0, 0, -1);
    color lit = ambient() + diffuse(nf) + specular(nf, vi, 0.1) + phong(nf, vi, 8);

    float passes = 0;
    illuminance(P, nf, PI / 2) {
        passes += 1;
    }

    Ci = lit;
    Oi = color(passes, 0, 0);
}
