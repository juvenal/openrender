/*
 * Spec 042, Phase 7 (T124): the test vehicle of US6 (tasks.md "The vehicle", plan.md decision 7): test Bxdf tables whose `build` returns the tree a test asks for,
 * registered with registerBxdf (the route tests/closures/test_bxdf_statement.cpp and tests/networks/test_bxdf_refusals.cpp use) and bound with `Bxdf "<name>"` in an
 * in-process session. The `cldbl` backend of spec 035 delivers trees only from closure-capable Surface shaders, and under `direct` a Surface object takes the fallback
 * colour path (FR-018, FR-020), so it cannot feed `direct` the trees US6 needs. No file under tests/closures is edited.
 *
 * The names and what they build (weights carry no Os: the consumer applies Oi; the diffuse weight is Kd * Cs, as the built-in `diffuse`'s):
 *
 *   dr_edf            color emittance (default 0.2 0.4 0.6)       uniform_edf(emittance), weight 1; no lobe
 *   dr_diffuse_edf    float Kd (0.8), color emittance (0.1 0.2 0.3)  diffuse(Kd * Cs) + uniform_edf(emittance)
 *   dr_half_present   float Kd (0.8)                              diffuse(Kd * Cs) + transparent(0.5 0.5 0.5): presence 0.5
 *   dr_holdout_full   float Kd (0.8)                              diffuse(Kd * Cs) + holdout(1 1 1): the channel mean is exactly 1.0f
 *   dr_holdout_half   float Kd (0.8)                              diffuse(Kd * Cs) + holdout(0.5 0.5 0.5): holdout 0.5
 */
#ifndef TESTS_DIRECT_TREE_VEHICLE_H
#define TESTS_DIRECT_TREE_VEHICLE_H

namespace directtest {

    // Registers the five tables, once per process (registerBxdf refuses a duplicate name); true when every table is (or already was) registered
    bool registerTreeVehicle();

} // namespace directtest

#endif
