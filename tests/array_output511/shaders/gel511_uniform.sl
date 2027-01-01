/* GitHub #511 (compile only): a uniform array element and two uniform plain variables as outputs of one gather(). Each of the three is made varying with one
 * warning (the array's, then the two variables'), at the line of the header. A uniform variable that is initialised before the gather keeps that value in its
 * first lane only: the declaration is compiled before the gather is read. */
surface gel511_uniform()
{
    uniform color ca[2] = {color 7, color 7};
    uniform float len = 7;
    uniform vector dir = vector 7;
    gather("illuminance", P, N, PI / 2, 4, "surface:Ci", ca[1], "ray:length", len, "ray:direction", dir) {
        Ci = ca[1];
    }
    Ci = ca[1] + color(len, xcomp(dir), 0);
    Oi = 1;
}
