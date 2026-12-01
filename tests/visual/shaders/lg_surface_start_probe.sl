/* Spec 059 probe surface: the classic lights' Cl summed in an illuminance loop, then ambient(). The loop leaves L, Cl and Ol of the last
 * classic light in the shading state, and the ambient lights that ambient() then runs must start clean (L = 0, Cl = 0, Ol = 1), whatever
 * the loop left. Ci is the sum of the two parts. */
surface lg_surface_start_probe()
{
    color sum = 0;
    illuminance(P) {
        sum += Cl;
    }
    color amb = ambient();
    Ci = sum + amb;
    Oi = 1;
}
