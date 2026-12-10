surface ptocclude(string filename = ""; float maxsolidangle = 0.05)
{
    normal Ns = faceforward(normalize(N), I);
    float occ = occlusion(P, Ns, 0, "pointbased", 1, "filename", filename,
                          "maxsolidangle", maxsolidangle);
    Ci = (1 - occ) * Cs * Os;
    Oi = Os;
}
