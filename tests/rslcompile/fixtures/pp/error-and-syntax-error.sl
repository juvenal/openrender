/* FR-032 fixture: an active #error followed by a syntax error (exit 3 today, 2 after). */
#error pp fixture: error before a syntax error
surface errorsyntax()
{
    Ci = 1
    Oi = 1;
}
