#include "read_L_direct.slh"
displacement displacement_calls_read_L_direct()
{
    vector v = read_L_direct();
    P += N * length(v) * 0;
}
