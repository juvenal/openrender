/*
 * GitHub #14 and #403: fmt is used only as the format of printf(), which keeps it in the instruction's result slot. The
 * code that gives it to printf (the broadcast of a uniform string to a varying temporary, because s is varying) must stay.
 */
surface void_printf () {
    string fmt = "value %f\n";
    printf(fmt, s);
    Ci = 1;
    Oi = Os;
}
