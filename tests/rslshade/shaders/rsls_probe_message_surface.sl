/* Spec 052 (libRSLShade) Phase 8 probe: a surface that asks for a parameter of another shader of its object.
 *   kind 0: displacement(name, v), kind 1: atmosphere(name, v) (the library answers "not found" for it).
 *   Ci = (ok, v, 0): v starts as -5 and stays so when the answer is not found.
 */
surface rsls_probe_message_surface(string name = "Km"; float kind = 0)
{
    float v = -5;
    float ok = 0;
    if (kind == 0)
        ok = displacement(name, v);
    else
        ok = atmosphere(name, v);
    Ci = color(ok, v, 0);
    Oi = color(1, 1, 1);
}
