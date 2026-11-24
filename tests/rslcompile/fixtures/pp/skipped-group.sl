/* O-24 fixture: nothing inside a skipped group is reported (the object is written, exit 0, no diagnostic, after Phase 2).
   Today the "# 5" line reports an error: the hand-written expectation, not pp_diagnostics.txt, is what the test asserts. */
#if 0
#error x
#include "nosuch.h"
#foo
# 5
#endif
surface skippedgroup()
{
    Ci = 1;
    Oi = 1;
}
