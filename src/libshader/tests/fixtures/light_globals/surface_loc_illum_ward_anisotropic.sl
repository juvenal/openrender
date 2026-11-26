#include "loc_illum_ward_anisotropic.slh"
surface surface_loc_illum_ward_anisotropic()
{
    Ci = LocIllumWardAnisotropic(normalize(N), -normalize(I), normalize(dPdu), 0.1, 0.3);
    Oi = Os;
}
