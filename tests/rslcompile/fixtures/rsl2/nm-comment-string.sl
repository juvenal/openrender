/* near miss, RSL 1: class and struct words in comments and strings.
   class commented(float x) { struct fake { float a; }; public float f; float b[]; } */
// public float also_commented() { }
surface nm_comment_string(string label = "class named(float k) struct s { public float f }")
{
    Ci = 1;
    Oi = 1;
}
