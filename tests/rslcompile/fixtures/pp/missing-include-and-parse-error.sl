/* FR-032 fixture: an unopenable #include whose function the shader calls, so the parser fails too (exit 3 today, 2 after). */
#include "nosuch.h"
surface missingincludeparse()
{
    Ci = nosuchfunction(1);
    Oi = 1;
}
