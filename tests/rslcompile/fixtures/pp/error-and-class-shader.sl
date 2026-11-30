/* FR-032 fixture: an active #error followed by an RSL 2.0 class shader: the preprocessor errors win (exit 2), not the language refusal (3). */
#error pp fixture: error before a class shader
class classshader(float Kd = 0.5)
{
    public void surface(output color Ci, Oi)
    {
        Ci = Kd;
        Oi = 1;
    }
}
