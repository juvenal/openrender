surface ptbleed(string filename = ""; float maxdist = 1e15; float maxsolidangle = 0.05)
{
    normal Ns = faceforward(normalize(N), I);
    color irr = indirectdiffuse(P, Ns, 0, "pointbased", 1, "filename", filename,
                                "maxdist", maxdist, "maxsolidangle", maxsolidangle);
    Ci = Cs * irr * Os;
    Oi = Os;
}
