/* RSL 2.0 fixture (Compiler_Detection): a class shader on line 3. */

class fixture_class(float Kd = 0.5)
{
    public void surface(output color Ci; output color Oi)
    {
        Ci = Kd;
        Oi = 1;
    }
}
