#include "read_L_extern.slh"
surface surface_calls_read_L_extern()
{
    vector v = read_L_extern();
    Ci = Cs * length(v);
    Oi = Os;
}
