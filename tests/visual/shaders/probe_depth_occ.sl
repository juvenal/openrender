/* GitHub #288: an occlusion() lookup whose cache is on (the scene sets "maxerror") shaded at the maximum ray depth: its probes are
 * refused, so the sample must not be kept as a cache record (probe-maxdepth-scenes.cmake counts the samples taken). */
surface probe_depth_occ()
{
    normal Nf = faceforward(normalize(N), I);
    float o = occlusion(P, Nf, 16);
    Ci = color(o, o, o);
    Oi = Os;
}
