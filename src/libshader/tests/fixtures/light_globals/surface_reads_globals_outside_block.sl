/* spec 059 fixture (LibShader_LightGlobalsScope): L, Cl and Ol read outside any block compile silently */
surface surface_reads_globals_outside_block()
{
    Ci = Cl + color(L);
    Oi = Ol;
}
