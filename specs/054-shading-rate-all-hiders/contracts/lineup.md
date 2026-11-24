# Contract: the reference line-up and the flip (FR-051, FR-053, US5, SC-006)

## Scope

The line-up renders:
- every raytrace scene file under `examples/rib/tests` (260 today);
- every scene that a determinism, parity, GI, area-light, volume, camerahitmode or shading-contract test names (including the reyes and
  zbuffer twins. Those static for shading must not move, and no zbuffer twin ever moves: RQ5. The reyes scenes that are not static, a part of the
  the reyes ones of the about 17 reyes and zbuffer scene files of research R16 (recounted in T015), change on purpose with the `TIME` reason: RQ3, #196);
- every recorded non-image artifact the flip can move:
  - the spec 026 trace replay (`tests/shading_contract/replay/{macos,linux}.txt`, 8 raytrace scenes);
  - the situation scenes `sit_row3_raytrace_*`;
  - spec 040's GI recordings and caches (`tests/gi_determinism`, 6 raytrace scenes; `tests/gi_split/reference`);
  - spec 039's occlusion golden;
  - `Motion_Replay_*` (`tests/unit/motion/replay`), if its sessions render raytrace motion (checked in phase 0).

## Procedure

1. Run on the tree after the last master sync. If master moves later, the line-up is taken again before any reference moves.
2. `tools/lineup.py <build-dir>` renders each scene twice with the same binary:
   - "before": `Option "shadingrate" "camerahits" ["hits"]` is prepended. The oracle checks this directly: from phase 1 on, it renders
     every raytrace scene with this prepended line and compares every output file with the starting tree's. That also tests the prepend
     mechanism itself: the header and `version` line placement and the relative Display paths.
   - "after": `["cells"]` is prepended.

   It runs through one `cpujob` job at `-j2` and calls no git. Images go to `--images <dir>`, outside the build tree (default: a fresh
   directory under the system temporary directory). Only `lineup.md` and the difference maps of the `changed` rows are kept until approval,
   and the directory is deleted after the re-render (Q20).
3. For each scene it computes the visual suite's 8 x 8 block-average difference, the max block, the old threshold or tolerance of each
   test, and a class:
   - `unchanged`: byte-identical;
   - `within noise`: below the scene's own run-to-run noise, measured as in the memory note "visual-test noise methodology" by a reseeded
     render for stochastic scenes;
   - `changed`.
4. It writes `specs/054-shading-rate-all-hiders/lineup.md`: one row per scene and test, with a proposed reason code and action.
5. **The maintainer reviews it.** Nothing moves before approval.
6. After approval:
   - the default flips (one `constexpr` in `options.h`);
   - each approved reference is re-rendered once;
   - parity thresholds are lowered to the new measurement plus the documented noise margin, never raised;
   - `rerendered-references.md` records every reference with its reason.

## Reason codes (closed list)

| Code | Reason |
|---|---|
| `CELL` | camera hits are shaded at cell vertices and interpolated, not per pixel sample (the colour of a high-frequency shader changes) |
| `DERIV` | grid finite-difference derivatives replace the three-vertex offset scheme (FR-021) |
| `FOOT` | the filter footprint is `sqrt(ShadingRate)` pixels (FR-020), including the per-hit fallback |
| `GIBATCH` | the irradiance batch of a camera-hit grid is the grid (FR-040), so the cache records change |
| `TIME` | frames that are not static for shading shade per time stratum on reyes and raytrace (FR-017, FR-017a; on reyes this is the #196 fix; zbuffer keeps time 0, RQ5) |
| `KEYS` | the cell vertices carry cell keys, not ray keys (FR-030), so the noise realization moves |
| `FALLBACK` | a hit on a per-hit-fallback kind or culled node changed only by the footprint scale |
| `PARAM` | the per-hit path's parameter defect (the bilinear-patch global (u, v), plan Q11) does not apply on the cell path, which converts through `hitParameters` |
| `NOISE` | within the scene's measured noise; no re-render proposed |
| `FINDING` | a change the spec does not explain (for example an `AreaLight_EmitterMotion` probe out of tolerance, FR-017a): reported, never re-captured |

## Actions

| Action | Meaning |
|---|---|
| `keep` | no change needed |
| `re-render` | re-render the reference once after approval, with its code |
| `pin hits` | the test asserts per-hit behaviour (the `sit_row3_*` situation scenes, Q14): its scene gains `Option "shadingrate" "camerahits" ["hits"]` |
| `shading rate` | a scene that relied on raytrace as shading ground truth gains a small `ShadingRate` (US5 scenario 3), with approval |
| `finding` | report to the maintainer, change nothing |

Rules:
- No threshold or tolerance is widened.
- No test is disabled.
- A reyes image of a frame that is static for shading that moves, or any zbuffer image that moves (RQ5), is a defect of the spec, not a
  line-up entry. Reyes images of the other frames are line-up entries with the `TIME` reason.
