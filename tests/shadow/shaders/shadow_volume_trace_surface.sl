/* Spec 060 (US1, scenario 4): the surface that spawns the segment a volume shader runs on: one trace() along +z (camera space axes are the world's in the
 * probe scenes), away from a light that stands on the -z side. dot(+z, N) > 0 for the disk's N: the Exterior side. */
surface shadow_volume_trace_surface()
{
    Ci = trace(P, vector(0, 0, 1));
    Oi = 1;
}
