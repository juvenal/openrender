/* FR-032 fixture: an invalid macro redefinition. */
#define VALUE 1
#define VALUE 2
surface invalidredefinition()
{
    Ci = VALUE;
    Oi = 1;
}
