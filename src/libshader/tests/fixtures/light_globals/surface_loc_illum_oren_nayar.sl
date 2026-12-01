#include "loc_illum_oren_nayar.slh"
surface surface_loc_illum_oren_nayar()
{
    Ci = LocIllumOrenNayar(normalize(N), -normalize(I), 0.3);
    Oi = Os;
}
