/* Spec 052 (libRSLShade) Phase 8 probe: rays. With no tracer every one is a miss. Ci = trace(P, N), Oi = transmission(P, P + N). */
surface rsls_probe_trace()
{
    Ci = trace(P, normalize(N));
    Oi = transmission(P, P + normalize(N));
}
