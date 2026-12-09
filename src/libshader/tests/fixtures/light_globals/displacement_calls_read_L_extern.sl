#include "read_L_extern.slh"
displacement displacement_calls_read_L_extern()
{
    vector v = read_L_extern();
    P += N * length(v) * 0;
}
