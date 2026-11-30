/* near miss, RSL 1: a user function named push, resize or arraylength is not an RSL 2.0 construct. */
float push(float x) { return x; }
float resize(float x) { return x; }
float arraylength(float x) { return x; }
surface nm_user_functions() { Ci = push(1) + resize(1) + arraylength(1); Oi = 1; }
