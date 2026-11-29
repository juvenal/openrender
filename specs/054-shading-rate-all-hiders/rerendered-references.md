# References re-rendered by spec 054 (T131)

Re-rendered once, after the flip (`cells` the default), through the visual suite's own render path (`tools/rerender.py`: the test's ctest run renders
the image, which is copied over the reference, and the test is run again). Only rows the maintainer approved; every other row of `lineup.md` kept its reference.

| reference | test | reason | before (against the old reference) | after | approved |
|---|---|---|---|---|---|
| `examples/rib/tests/references/teapot-motion-reyes.tif` | `Visual_teapot-motion-reyes` (threshold 20, unchanged) | `TIME`: a rotating teapot shaded at 17 times over the shutter (the reyes strata, GitHub #196's fix) instead of at time 0 only; reyes `cells` agrees with raytrace (3.17 against raytrace `hits`, where reyes `hits` read 39.12). The `blue_marble` pattern does not blur with the rotation: GitHub #278 (coordinate systems taken at shutter open). **Re-render again when #278 is fixed** (a note at the test's registration in `tests/visual/CMakeLists.txt` says so). | 38.81 | 0.00 | 2026-11-28 |

Recorded artifacts (T132): none re-recorded. The trace replay and the `sit_row3_raytrace_*` situations pin `hits` (Q14), the probe scenes pin `hits` (Q17), the `gi_split` references and `Motion_Replay_*` do not move (`lineup.md`, "Recorded artifacts").
