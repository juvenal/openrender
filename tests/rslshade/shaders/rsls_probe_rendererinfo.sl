/* Spec 052 (libRSLShade) Phase 8 probe: writes what rendererinfo() returned and what it left in the destination into Ci and Oi.
 *   kind 0: a float destination, 1: a color (triple), 2: a matrix, 3: a string (compared with `expect`).
 *   Ci = (ok, a, b), Oi = (c, d, 1); the destination starts as -5 (a float), (-5, -5, -5), a matrix whose entries are -5, "untouched".
 *   float: a = value; triple: a, b, c = the three; matrix: a, b, c, d = entries (0,0), (1,1), (3,0), (0,3); string: a = (== expect), b = (== "untouched").
 */
surface rsls_probe_rendererinfo(string name = ""; float kind = 0; string expect = "")
{
    float rf = -5;
    color rc = color(-5, -5, -5);
    matrix rm = matrix(-5, -5, -5, -5, -5, -5, -5, -5, -5, -5, -5, -5, -5, -5, -5, -5);
    string rs = "untouched";
    float ok = 0;
    float a = 0, b = 0, c = 0, d = 0;
    if (kind == 0) {
        ok = rendererinfo(name, rf);
        a = rf;
    } else if (kind == 1) {
        ok = rendererinfo(name, rc);
        a = comp(rc, 0);
        b = comp(rc, 1);
        c = comp(rc, 2);
    } else if (kind == 2) {
        ok = rendererinfo(name, rm);
        a = comp(rm, 0, 0);
        b = comp(rm, 1, 1);
        c = comp(rm, 3, 0);
        d = comp(rm, 0, 3);
    } else {
        ok = rendererinfo(name, rs);
        if (rs == expect)
            a = 1;
        if (rs == "untouched")
            b = 1;
    }
    Ci = color(ok, a, b);
    Oi = color(c, d, 1);
}
