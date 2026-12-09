/* Spec 034 test shader (tests/networks). The isolation node: it writes every standard global a surface shader can write and runs the
 * lighting, gather and occlusion builtins, then reports the s it was given (read before any write) in f. The consumer must see none of it:
 * a network of this node is bit for bit chain2's image (no global write and no light escapes the node). */
surface nw_globals(output varying float f = 0)
{
    float s0 = s;
    color acc = 0;
    color g = 0;

    f = s0;

    Ci = color(0.7, 0.2, 0.1);
    Oi = color(0.3, 0.3, 0.3);
    N = normal(0, 1, 0);
    P = point(5, 5, 5);
    s = 0.123;
    t = 0.321;
    u = 0.5;
    v = 0.5;
    Cs = color(0.9, 0.9, 0.1);
    Os = color(0.5, 0.5, 0.5);
    L = vector(1, 1, 1);
    Cl = color(1, 1, 1);
    Ol = color(1, 1, 1);

    illuminance(P)
        acc += Cl;
    acc += diffuse(N);
    acc += ambient();
    acc += occlusion(P, N, 4);
    gather("illuminance", P, N, 0, 1, "surface:Ci", g) {
        acc += g;
    }
    else {
        acc += g;
    }
    Ci = acc;
}
