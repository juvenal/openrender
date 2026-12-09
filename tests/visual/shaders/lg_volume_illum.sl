/* Spec 059 probe volume shader (an extension beyond RISpec 3.2, section 12.3: illuminance in a volume shader). Compiled once and bound as
 * Interior, Exterior and Atmosphere. Ci gains the sum over the lights that run of Cl * length(L), which is the sum of their Cl because length(L)
 * is 1 on a pass (lg_light_solar_cl). The lights are those of the spawning surface (an Interior or Exterior step) or of the shaded surface
 * (an Atmosphere): with lights of Cl 1 (world), 2 (the surface's attribute block) and 4 (the hit object's block) the sum is 3, and the
 * hit object's light never runs (research M2). With no light on that surface the body does not run and Ci passes through. */
volume lg_volume_illum()
{
    illuminance(P) {
        Ci += Cl * length(L);
    }
}
