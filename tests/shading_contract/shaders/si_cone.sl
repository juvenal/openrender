/* GitHub #362 contract-test shader (tests/shading_contract): one traced ray in a cone, so its direction is a keyed draw (dimension 2 of the call's sub-stream). */
surface si_cone()
{
    vector R = reflect(normalize(I), normalize(N));
    color c = trace(P, R, "samples", 1, "samplecone", 0.3);
    Ci = c;
    Oi = 1;
}
