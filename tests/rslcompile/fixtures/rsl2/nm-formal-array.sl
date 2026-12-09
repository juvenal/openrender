/* near miss, RSL 1 (RISpec 3.2 section 11.6): name[] as a function formal and as a shader instance variable. */
float first(float a[]) { return a[0]; }
surface nm_formal_array(float weights[] = {1, 2, 3}) { Ci = first(weights); Oi = 1; }
