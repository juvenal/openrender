# References re-rendered by spec 060

Re-rendered once, through the visual suite's own render path: the test's ctest run renders the image into its scratch directory and compares it with the old
reference (the comparison is expected to fail), then the image is copied over the reference and the test is run again, which must pass. No threshold was
touched. Only rows the maintainer approved; every other reference kept its bytes (the oracle: `validation.md`, "Phase 4 re-capture").

| reference | tests that read it | reason | before (against the old reference) | after | approved |
|---|---|---|---|---|---|
| `examples/rib/tests/references/solar0.tif` (one file, shared by both tests) | `Visual_solar0` (rslo), then `Visual_solar0-slo` (slo); threshold 20, unchanged | FR-009 (GitHub #274): a light whose only construct is `solar()` with no arguments (`tests/shaders/probes/solar0_light.sl`) used to set `L = Ps`, a direction from the camera origin; it is now a cone of PI, so `L` is the receiver's head-on direction at the length of the world diagonal (contracts/solar.md rule 4, `libshader::solarVector`). The scene is a camera-path raytrace render, which the inventory (research R4, T014: "used by the photon tests only") had not listed. | 168.66 (180 of 300 blocks over the threshold), the same for both tests | 0.00 for both: the interpreter and the JIT images are identical | 2026-12-05 (maintainer, through the coordinator) |

Recorded artifacts: none re-recorded by this row. The photon scenes of `solar0` (`Visual_photon-solar0-*`, `PhotonSolar0_*`) take the illumination-hook path, which is untouched, and kept their images.
