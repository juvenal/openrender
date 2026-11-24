/* oshader transcript corpus (FR-032): an unopenable #include. Today the compile goes on, writes the object and exits 0. */
#include "nosuch.h"
surface missinc()
{
    Ci = 1;
    Oi = 1;
}
