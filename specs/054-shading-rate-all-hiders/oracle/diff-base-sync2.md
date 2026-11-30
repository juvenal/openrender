# Oracle diff: base (Phase 0 sync, master e1737ae5) against sync2 (SYNC 2, master 71c5e440), macOS (T049)

Command: `python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --diff base sync2` (records `oracle/base-macos.json`, `oracle/sync2-macos.json`; sync2 is
`--record sync2 --jobs 2` on the tree that holds Phase 1's inert code, job `054-p2-oracle-rec`, 835 scenes: 370 reyes, 315 raytrace, 133 zbuffer, 17 photon).

**No scene moved: every file of every scene present in both records has the same SHA-256.** Four scenes are new in sync2 (not moves):

- `examples/rib/camera-dof-reyes.rib` (it left `oracle/excluded-scenes.txt` at this sync: master `d2a178c6` pins `GeometricApproximation "focusfactor" 0.5` in it; its images are
  recorded in sync2 on macOS and on Linux)
- `examples/rib/tests/eyesplit-limit-persp-reyes.rib`, `eyesplit-ortho-plane-reyes.rib`, `eyesplit-ortho-sphere-reyes.rib` (master `9ceec9f0`, #212's `EyeSplit_*` scenes)

What the sync brought in (master `71c5e440`): #201 (test-only), #212 (orthographic eye-plane dicing in `CPatch::probe`; perspective byte-identical), #211
(`photon.cpp tracePhoton`, `tests/photon_refraction`), #113 (`op_phong_batch_v2`: the JIT reads `phong()`'s size per point; one `.slo` line per platform in `shaders.sha256`; only a
scene that renders a `.slo` `phong()` could move, and none does), and the camera-dof follow-up. None of them moves an image of the oracle's scene set.
