/* Compiler_MetadataEqualsReader: a light with a point default and an output parameter. */
light forms_light(float intensity = 1;
                  color lightcolor = 1;
                  point from = point "shader" (0, 0, 0);
                  output float seen = 0;)
{
    illuminate(from) {
        Cl = intensity * lightcolor;
    }
}
