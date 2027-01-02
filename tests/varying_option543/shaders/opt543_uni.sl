/* GitHub #543: a varying expression as the value of an option RISpec 3.2 Table 15.1 makes uniform ("width", "swidth"). It compiles, as a plain varying variable does; the
 * lookup then warns once that the parameter was expected to be uniform (CTextureLookup::bind, expectUniform). */
surface opt543_uni(varying float r = 1)
{
    float v = texture("checkers.tif", s, t, "width", r * 2 * s, "swidth", r * s);
    Ci = color(v, v, v);
    Oi = 1;
}
