/*
 * GitHub #403 audit: setcomp() writes through its first argument (an "o=Vff" prototype) and a constant given to the
 * vector before the call must not be believed after it. Ci = (V.x, V.y, 0) with V = (0, 0, 0)
 * and V[1] = 0.5 set by setcomp(); the literal 0 after the call is a 0.
 */
surface void_setcomp (float mode = 0) {
    vector V = vector(0, 0, 0);
    setcomp(V, 1, 0.5);
    Ci = color(comp(V, 0), comp(V, 1), 0);
    Oi = Os;
}
