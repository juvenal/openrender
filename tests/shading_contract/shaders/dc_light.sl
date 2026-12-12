/* GitHub #245 contract shader (case_diffuse_cone.cpp): a point light at `from` (shader space, an identity transform in the case) whose Cl is the constant c
 * and whose __nondiffuse (an output variable, read by the engine from the light's saved state) is set from `nondiffuse`. */
light dc_light(point from = point (0, 0, 10); color c = 1; float nondiffuse = 0;
               output varying float __nondiffuse = 0)
{
    __nondiffuse = nondiffuse;
    illuminate(from) {
        Cl = c;
    }
}
