#include "read_L_direct.slh"
surface surface_calls_read_L_direct()
{
    vector v = read_L_direct();
    Ci = Cs * length(v);
    Oi = Os;
}
