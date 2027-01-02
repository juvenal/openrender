/* GitHub #543: a varying expression as the value of texture()'s "blur" (RISpec 3.2 Table 15.1: varying float). r is a varying parameter and the expression takes a
 * different value for the points left and right of s = 0.5 (no blur, then a blur of 1: texture() blurs only a lookup that takes several samples, so the call says "samples" 16), so a value read with a uniform stride would show in the right-hand
 * pixels. opt543_tex_ctl has the same value in a plain variable and is the control: both give the same pixels in both formats on every hider. One call per shader. */
surface opt543_tex(varying float r = 0.5)
{
    float v = texture("logo.tif", s, t, "samples", 16, "blur", r * 2 * (s > 0.5 ? 1 : 0));
    Ci = color(v, v, v);
    Oi = 1;
}
