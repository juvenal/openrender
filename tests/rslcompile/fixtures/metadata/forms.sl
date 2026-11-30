/* Compiler_MetadataEqualsReader: one parameter of each type and default form that the shipped shaders may not cover (a space, arrays, strings,
   matrices, outputs, a varying parameter, no default). */
surface forms(float f = 0.25;
              float fa[3] = {1, 2, 3};
              point p = point "world" (1, 2, 3);
              vector v = vector(4, 5, 6);
              color c = color(0.1, 0.2, 0.3);
              color ca[2] = {color(1, 0, 0), color(0, 1, 0)};
              normal n = normal(0, 0, 1);
              string s = "hello\tworld";
              string sa[2] = {"a", "b"};
              matrix m = 2;
              matrix mm = matrix(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 1, 2, 3, 1);
              output varying float o = 0.5;
              varying color vc = color(0.5, 0.5, 0.5);)
{
    Ci = c + vc;
    Oi = Os;
    o = f;
}
