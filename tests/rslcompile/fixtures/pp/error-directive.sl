/* FR-032 fixture: an active #error (the object is written and the exit status is 0 today). */
#error pp fixture: deliberate error
surface errordirective()
{
    Ci = 1;
    Oi = 1;
}
