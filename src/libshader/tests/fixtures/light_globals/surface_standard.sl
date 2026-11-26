#include "standard.slh"
surface surface_standard()
{
    Ci = diffuse(normalize(N)) + specular(normalize(N), -normalize(I), 0.1);
    Oi = Os;
}
