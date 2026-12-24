/*
 * cell_hidden_trace_surface(): GitHub #279. A reflection traced from every shaded point, the way spec 026's replay_trace shader does (one ray, then four
 * rays in a cone): a hit on the inside of a closed object shades this shader again, so every vertex that traces inward multiplies the rays by five at each level.
 */
surface
cell_hidden_trace_surface() {
    normal Nn = normalize(N);
    vector Nf = faceforward(Nn, I);
    vector R = reflect(normalize(I), Nf);
    color c1 = trace(P, R);
    color c2 = trace(P, R, "samples", 4, "samplecone", 0.08, "bias", 0.05, "maxdist", 50);
    Ci = c1 + c2;
    Oi = 1;
}
