#include "loc_illum_cel_diffuse.slh"
surface surface_loc_illum_cel_diffuse()
{
    Ci = LocIllumCelDiffuse(normalize(N));
    Oi = Os;
}
