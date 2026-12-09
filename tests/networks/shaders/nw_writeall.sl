/* Spec 034 test shader (tests/networks). The every-global node: it writes every standard global a surface shader can name (the list of the compiler,
 * src/libshader/compiler/rslo.cpp, checked by Network_Isolation_GlobalList) and reports the s it was given, read before any write, in f. Nothing it
 * writes may reach the batch, another node or the terminal (R3, FR-007). */
surface nw_writeall(output varying float f = 0)
{
    f = s;

    P = point(5, 6, 7);
    N = normal(0, 1, 0);
    Ng = normal(1, 0, 0);
    I = vector(0, 0, 3);
    L = vector(1, 1, 1);
    E = point(2, 2, 2);
    dPdu = vector(9, 9, 9);
    dPdv = vector(8, 8, 8);
    Os = color(0.5, 0.5, 0.5);
    Oi = color(0.3, 0.3, 0.3);
    Cs = color(0.9, 0.9, 0.1);
    Ci = color(0.7, 0.2, 0.1);
    Cl = color(1, 1, 1);
    Ol = color(1, 1, 1);
    u = 0.77;
    v = 0.66;
    du = 0.5;
    dv = 0.25;
    s = 0.123;
    t = 0.321;
    ncomps = 9;
    time = 0.42;
    dtime = 0.84;
    dPdtime = vector(3, 3, 3);
    alpha = 0.11;
}
