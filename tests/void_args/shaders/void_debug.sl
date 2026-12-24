/*
 * GitHub #403: A is used only as the argument of debug(). The assignment of A must stay in the compiled shader.
 */
surface void_debug () {
    vector A;
    A = normalize(I);
    debug(A);
    Ci = 1;
    Oi = Os;
}
