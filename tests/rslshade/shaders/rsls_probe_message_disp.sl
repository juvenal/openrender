/* Spec 052 (libRSLShade) Phase 8 probe: a displacement that asks the surface of its object for a float parameter and moves P by (ok, v, 0).
 *   v starts as -5 and stays so when the answer is not found.
 */
displacement rsls_probe_message_disp(string name = "Kd")
{
    float v = -5;
    float ok = surface(name, v);
    P += vector(ok, v, 0);
}
