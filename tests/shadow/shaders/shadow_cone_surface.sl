/* Spec 060 (US2): the receiver of the cone scenes, with a real axis: Ci is the sum over illuminance(P, Nf, angle) of Cl * max(0, Nf . L), with L the unit
 * vector toward the light and Nf the normal facing the camera, so a light at 90 degrees counts 0 even where the (single-precision) hemisphere cone keeps it
 * (cos((float)PI / 2) is a hair below 0). The cone `angle` is the receiver's own. */
surface shadow_cone_surface(float angle = 1.5707963)
{
    normal Nf = faceforward(normalize(N), I);
    color sum = 0;
    illuminance(P, Nf, angle) {
        sum += Cl * max(0, Nf . normalize(L));
    }
    Ci = sum;
    Oi = 1;
}
