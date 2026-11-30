# REYES motion cost, hits against cells (T105)

Platform macos. Each figure is the minimum of 3 renders, `orender -t:1`, one render at a time; ratio = user time with cells over user time with hits.

| scene | hits user s | hits peak MB | cells user s | cells peak MB | ratio | exit hits/cells | load |
|---|---|---|---|---|---|---|---|
| examples/rib/motion-1-reyes.rib | 0.27 | 25.6 | 0.30 | 33.3 | 1.11 | 0/0 | 12.3 |
| examples/rib/motion-2-reyes.rib | 0.55 | 28.1 | 0.58 | 41.8 | 1.05 | 0/0 | 12.3 |
| examples/rib/motion-3-reyes.rib | 0.47 | 22.3 | 0.48 | 31.6 | 1.02 | 0/0 | 11.6 |
| examples/rib/tests/arealight-emittermotion-moving-reyes.rib | 0.01 | 31.4 | 0.01 | 31.5 | 1.00 | 0/0 | 11.6 |
| examples/rib/tests/arealight-emittermotion-threads-reyes.rib | 0.09 | 18.2 | 1.03 | 21.4 | 11.44 | 0/0 | 10.8 |
| examples/rib/tests/blobby-motion-grow-reyes.rib | 0.42 | 41.6 | 0.42 | 41.5 | 1.00 | 0/0 | 10.8 |
| examples/rib/tests/blobby-motion-translate-reyes.rib | 0.49 | 66.5 | 0.58 | 110.2 | 1.18 | 0/0 | 10.2 |
| examples/rib/tests/camera-motion-huge-reyes.rib | 6.64 | 65.6 | 6.84 | 170.9 | 1.03 | 0/0 | 6.5 |
| examples/rib/tests/camera-motion-small+dof-reyes.rib | 1.08 | 20.8 | 1.10 | 31.2 | 1.02 | 0/0 | 5.8 |
| examples/rib/tests/camera-motion-small-reyes.rib | 0.89 | 27.0 | 1.00 | 43.6 | 1.12 | 0/0 | 5.7 |
| examples/rib/tests/csg-motion-torus-nosolid-reyes.rib | 0.34 | 32.0 | 0.39 | 55.2 | 1.15 | 0/0 | 5.7 |
| examples/rib/tests/csg-motion-torus-solid-reyes.rib | 0.34 | 32.0 | 0.38 | 55.3 | 1.12 | 0/0 | 5.7 |
| examples/rib/tests/motion-1-reyes.rib | 1.28 | 33.4 | 1.40 | 50.5 | 1.09 | 0/0 | 5.2 |
| examples/rib/tests/motion-2-reyes.rib | 2.73 | 46.8 | 2.86 | 84.1 | 1.05 | 0/0 | 4.6 |
| examples/rib/tests/motion-3-reyes.rib | 4.90 | 43.4 | 4.97 | 86.9 | 1.01 | 0/0 | 4.7 |
| examples/rib/tests/parity/dof-motion-reyes.rib | 0.51 | 27.0 | 0.62 | 33.5 | 1.22 | 0/0 | 4.7 |
| examples/rib/tests/parity/motion-patches-deform-reyes.rib | 0.08 | 23.0 | 0.08 | 23.0 | 1.00 | 0/0 | 4.7 |
| examples/rib/tests/parity/motion-patches-translate-reyes.rib | 0.11 | 23.5 | 0.11 | 25.8 | 1.00 | 0/0 | 4.6 |
| examples/rib/tests/parity/motion-polygons-deform-reyes.rib | 0.09 | 22.6 | 0.09 | 22.6 | 1.00 | 0/0 | 4.6 |
| examples/rib/tests/parity/motion-polygons-translate-reyes.rib | 0.10 | 22.9 | 0.10 | 25.4 | 1.00 | 0/0 | 4.6 |
| examples/rib/tests/parity/motion-quadrics-deform-reyes.rib | 0.12 | 23.3 | 0.12 | 25.5 | 1.00 | 0/0 | 4.6 |
| examples/rib/tests/parity/motion-quadrics-translate-reyes.rib | 0.18 | 29.7 | 0.19 | 37.5 | 1.06 | 0/0 | 4.6 |
| examples/rib/tests/parity/motion-subdiv-rotate-reyes.rib | 0.09 | 22.8 | 0.10 | 24.5 | 1.11 | 0/0 | 4.6 |
| examples/rib/tests/parity/motion-subdiv-translate-reyes.rib | 0.10 | 22.9 | 0.11 | 24.8 | 1.10 | 0/0 | 4.4 |
| examples/rib/tests/shading-interpolation-motion-aov-reyes.rib | 0.00 | 12.7 | 0.01 | 12.8 | nan | 0/0 | 4.4 |
| examples/rib/tests/shading-interpolation-motion-opacity-reyes.rib | 0.00 | 12.5 | 0.01 | 12.6 | nan | 0/0 | 4.4 |
| examples/rib/tests/shading-interpolation-motion-reyes.rib | 0.00 | 12.5 | 0.00 | 12.6 | nan | 0/0 | 4.4 |
| examples/rib/tests/teapot-motion-reyes.rib | 1.37 | 44.0 | 2.14 | 104.0 | 1.56 | 0/0 | 4.1 |
| examples/rib/tests/cell-strata-motion-reyes.rib | 0.01 | 13.0 | 0.01 | 14.3 | 1.00 | 0/0 | 4.1 |
| examples/rib/tests/cell-strata-constant-reyes.rib | 0.01 | 13.0 | 0.01 | 14.1 | 1.00 | 0/0 | 4.1 |

## Tests whose projected time exceeds their TIMEOUT (T105)

Projection: a test that names one of these scenes, at its time in the everyday run of the Phase 4 gate (`build/p4-all.log`, macOS, `hits`), multiplied by the scene's ratio above (`tools/timeouts.py`). The tests render with `hits` today (the default), so none of their times changes until the flip; this is the projection for the flip. **No test exceeds its `TIMEOUT`: the longest is `AreaLight_EmitterMotion_ThreadIdentity`, 18 s against 900 s. No `TIMEOUT` needs a raise.**

| test | time today s | ratio | projected s | TIMEOUT s | exceeds |
|---|---|---|---|---|---|
| AreaLight_EmitterMotion_ThreadIdentity | 1.6 | 11.44 | 18.4 | 900 |  |
| Visual_camera-motion-huge-reyes | 5.2 | 1.03 | 5.3 | 360 |  |
| Parity_motion-patches-translate | 4.6 | 1.00 | 4.6 | 360 |  |
| Parity_blobby-motion-grow-reyes-raytrace | 4.5 | 1.00 | 4.5 | 360 |  |
| Parity_motion-subdiv-translate | 4.0 | 1.10 | 4.4 | 360 |  |
| Parity_blobby-motion-translate-reyes-raytrace | 3.7 | 1.18 | 4.3 | 360 |  |
| Visual_motion-3-reyes | 4.3 | 1.01 | 4.3 | 900 |  |
| Visual_motion-2-reyes | 2.3 | 1.05 | 2.4 | 360 |  |
| Visual_teapot-motion-reyes | 1.1 | 1.56 | 1.7 | 360 |  |
| Visual_motion-1-reyes | 1.1 | 1.09 | 1.2 | 360 |  |
| Parity_dof-motion | 0.7 | 1.22 | 0.9 | 360 |  |
| Visual_camera-motion-small-reyes | 0.7 | 1.12 | 0.8 | 360 |  |
| Visual_camera-motion-small-dof-reyes | 0.8 | 1.02 | 0.8 | 360 |  |
| Parity_motion-subdiv-rotate | 0.7 | 1.11 | 0.8 | 360 |  |
| Visual_blobby-motion-grow-reyes | 0.6 | 1.00 | 0.6 | 360 |  |
| Visual_blobby-motion-translate-reyes | 0.4 | 1.18 | 0.4 | 360 |  |
| Parity_motion-patches-deform | 0.3 | 1.00 | 0.3 | 360 |  |
| Parity_motion-quadrics-translate | 0.2 | 1.06 | 0.3 | 360 |  |
| Parity_motion-quadrics-deform | 0.2 | 1.00 | 0.2 | 360 |  |
| Parity_motion-polygons-deform | 0.2 | 1.00 | 0.2 | 360 |  |
| Parity_motion-polygons-translate | 0.2 | 1.00 | 0.2 | 360 |  |
| AreaLight_EmitterMotion_GridTime | 0.1 | 1.00 | 0.1 | 300 |  |
