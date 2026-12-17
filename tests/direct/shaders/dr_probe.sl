/*
 * dr_probe(): surface shader (spec 042, Phase 3, Direct_Hits_SecondaryHit_raytrace)
 *
 * A classic Surface whose colour is what one traced ray finds along `dir` from the shading point: trace(), environment("raytrace") or a one-sample gather() with a
 * cone angle of 0. It runs no illuminance, so a Bxdf object it hits is the only thing lit in the scene: its colour reaches the image through the hit.
 */
surface
dr_probe(string mode = "trace";
         vector dir = vector(0, 0, 1);)
{
    color c = 0;
    if (mode == "trace") {
        c = trace(P, dir);
    }
    else if (mode == "environment") {
        c = environment("raytrace", dir);
    }
    else if (mode == "gather") {
        color s = 0;
        gather("illuminance", P, dir, 0, 1, "surface:Ci", s) {
            c = s;
        }
    }
    Ci = c;
    Oi = 1;
}
