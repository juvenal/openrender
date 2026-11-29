/* Spec 059 probe volume shader: the cone forms read the state's N (ruling Q2, research M3). form 0 is illuminance(P, N, PI/4), form 1 is
 * illuminance(P, N, PI/2); Ci gains the sum of Cl * length(L) over the lights they select.
 *   Interior or Exterior step: N is 0 there (the step zeroes every global), a light is culled when dot(N, L) > -cos(angle) * |L| = 0 > -cos(angle) * |L|,
 *     true exactly when cos(angle) > 0: PI/4 selects no light (sum 0), PI/2 selects every light (the single-precision PI/2 is slightly above
 *     pi/2, so cos is about -4.4e-8): a rounding artefact that the probe pins as measured.
 *   Atmosphere: N is the surface's; a surface that faces the lights (lights on its normal axis) is in both cones, sum as in the surface. */
volume lg_volume_cone(float form = 0)
{
    if (form == 0) {
        illuminance(P, N, PI / 4) {
            Ci += Cl * length(L);
        }
    }
    else {
        illuminance(P, N, PI / 2) {
            Ci += Cl * length(L);
        }
    }
}
