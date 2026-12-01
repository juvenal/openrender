#include "loc_illum_glossy.slh"
surface surface_loc_illum_glossy()
{
    Ci = LocIllumGlossy(normalize(N), -normalize(I), 0.1, 0.5);
    Oi = Os;
}
