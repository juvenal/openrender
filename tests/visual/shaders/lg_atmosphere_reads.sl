/* Spec 059 probe atmosphere: reads L, Cl and Ol outside any block. An atmosphere starts with all three at 0, whatever the surface's
 * lights left, so Ci is the constant (0.5, 0.25, 0.125) plus the lengths of the three (0). The constant proves the atmosphere ran (a
 * skipped atmosphere is red too). On the starting tree it read the last light's values. */
volume lg_atmosphere_reads()
{
    Ci = color(0.5, 0.25, 0.125) + color(length(L), length(Cl), length(Ol));
    Oi = Oi;
}
