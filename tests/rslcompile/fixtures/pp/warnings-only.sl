/* FR-032 fixture: only preprocessor warnings (compiles, exit 0, an object, today and after).
   A comment that contains a /* second opener, and a macro called with too many arguments. */
#define ONE(a) (a)
surface warningsonly()
{
    Ci = ONE(1, 2);
    Oi = 1;
}
