/*
 * lt_scales(): light shader (spec 041, LightAdapter_CategoryAndScales)
 *
 * A point light with the three parameters the adapter carries to the integrator unchanged: __category (so the RIB's category list binds), __nondiffuse and __nonspecular (output
 * parameters, as uberlight declares them: the light saves them with its other outputs and the surface's diffuse() and specular() scale by them).
 */
light
lt_scales(float intensity = 1;
          color lightcolor = 1;
          point from = point "shader" (0, 0, 0);
          string __category = "";
          output float __nondiffuse = 0;
          output float __nonspecular = 0;)
{
    illuminate(from) {
        Cl = intensity * lightcolor;
    }
}
