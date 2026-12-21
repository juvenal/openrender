/*
 * GitHub #403 audit: texture3d() writes the value of a ("channel", value) pair through an operand. v is given the constant 0
 * before the call and the literal 0 is used after it; the compiled code must load that 0 and not copy it from v.
 */
surface void_texture3d () {
    float v = 0;
    float ok = texture3d("void403.bkm", P, N, "_ch", v);
    float z = 0;
    Ci = color(v, z, ok);
    Oi = Os;
}
