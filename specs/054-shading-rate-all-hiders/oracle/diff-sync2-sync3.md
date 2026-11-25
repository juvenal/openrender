# Oracle diff: sync2 (SYNC 2, master 71c5e440) against sync3 (SYNC 3, master 76331877), macOS and Linux

Command: `python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --diff sync2 sync3` (records `oracle/sync2-{macos,linux}.json`, `oracle/sync3-{macos,linux}.json`; sync3 is `--record sync3 --jobs 2` on each host, jobs `054-s3-rec` and `054-lx-s3-rec`).

**27 scenes moved, the same 27 on both platforms; no scene moved for a cause outside the expected list.**

## Movers, by cause

- **#228 (`geometry/teapot.rib` winding, data and tests only): 25 scenes**, every teapot scene of the oracle set: `teapot-blue_marble-raytrace-slo.rib`, `teapot-blue_marble-raytrace.rib`, `teapot-blue_marble-reyes-slo.rib`, `teapot-blue_marble-reyes.rib`, `teapot-brushedmetal-raytrace-slo.rib`, `teapot-brushedmetal-raytrace.rib`, `teapot-brushedmetal-reyes-slo.rib`, `teapot-brushedmetal-reyes.rib`, `teapot-full-metal-raytrace.rib`, `teapot-full-metal-reyes.rib`, `teapot-full-mtorPhong-raytrace.rib`, `teapot-full-mtorPhong-reyes.rib`, `teapot-matte-raytrace.rib`, `teapot-matte-reyes.rib`, `teapot-motion-raytrace.rib`, `teapot-motion-reyes.rib`, `teapot-somewood-aliasing.rib`, `teapot-somewood-raytrace-slo.rib`, `teapot-somewood-raytrace.rib`, `teapot-somewood-reyes-slo.rib`, `teapot-somewood-reyes.rib`, `teapot-wood-raytrace-slo.rib`, `teapot-wood-raytrace.rib`, `teapot-wood-reyes-slo.rib`, `teapot-wood-reyes.rib`.
- **#208 (sphere degrees rounding): 2 scenes**: `sphere-degrees-round-reyes-slo.rib`, `sphere-degrees-round-reyes.rib`.
- **#210 (REYES AOV v3 corner of a static quad), #209 (.slo), and the parity scenes `aov`, `depthdefault`, `flatshade` of #228**: no scene of the oracle's set moved for them. `parity/{aov,depthdefault,flatshade}-*` are tests' scenes outside the oracle's set (`examples/rib` and `examples/rib/tests`), and the oracle holds no static REYES scene with an AOV that #210 changes except the two scenes below, which #210 adds.

## New scenes in sync3 (not moves)

- from master: `shading-interpolation-aov-points-reyes.rib`, `shading-interpolation-aov-smooth-reyes.rib` (#210's `ShadingInterpolation` AOV scenes)
- from this branch: 81 `cell-*` scenes (the Phase 2 and Phase 3 scenes under `examples/rib/tests`)

Scenes gone: none. A scene outside the causes above would be a finding; there is none.
