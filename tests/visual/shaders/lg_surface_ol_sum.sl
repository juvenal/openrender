/* Spec 059 probe surface. Ci is the sum over the lights of Cl * Ol, each read on that light's own illuminance pass:
 * a light's Ol is the opacity it set (RISpec 3.2, table 12.1), and one light's value never shows on another's pass. With the three
 * lights of lg_light_ol_* of weights 1, 2 and 4 the sum is (4.25, 3.5, 3.25); the powers of two make a leak between lights change it.
 * The surface reads Ol 0 on the starting tree. */
surface lg_surface_ol_sum()
{
    color sum = 0;
    illuminance(P) {
        sum += Cl * Ol;
    }
    Ci = sum;
    Oi = 1;
}
