/**
 * lt_category_light(): light shader (spec 041, LightService_Eligibility_*)
 *
 * A point light that declares __category, so the RIB's "string __category" binds (the shipped lights do not declare it) and the instance gets a category list.
 * Its illuminate block always runs, so a light that iterateLights runs always leaves an entry in the state's light list.
 */

light
lt_category_light(float intensity = 1;
                  color lightcolor = 1;
                  point from = point "shader" (0, 0, 0);
                  string __category = "";)
{
    illuminate(from) {
        Cl = intensity * lightcolor;
    }
}
