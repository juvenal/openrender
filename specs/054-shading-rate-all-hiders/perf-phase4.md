# Cost and memory of the cells path (T086, Phase 4)

macOS, `orender`, each figure the minimum of 3 renders (2 at `-t:4`), one render at a time, `tools/perf.py --cells` (the same scene text with
`Option "shadingrate" "string camerahits" ["cells"]` inserted before `WorldBegin`). Machine load 5.6 to 6.8 at the end of each scene (other
sessions' jobs ran alongside, so the user-time column is the stable one). Baseline: `perf-baseline.md` (Phase 0, `hits`, load 15 to 21).

| scene | Phase 0 `hits` wall s | `cells` `-t:1` wall s | user s | peak RSS MB (hits -> cells) | `cells` `-t:4` wall s | user s |
|---|---|---|---|---|---|---|
| cell-perf-static-raytrace | 3.64 | 1.32 | 1.31 | 12.7 -> 18.2 | 0.38 | 1.39 |
| cell-perf-motion-raytrace | 3.67 | 1.95 | 1.92 | 12.3 -> 97.9 | 0.54 | 2.03 |
| cell-perf-sparse-raytrace | 0.04 | 0.02 | 0.02 | 12.8 -> 13.7 | 0.02 | 0.02 |
| cell-perf-displaced-raytrace | 9.54 | 6.22 | 6.19 | 14.3 -> 24.0 | 1.77 | 6.76 |

Reading against the Q10 budget (spec.md: "a static 8 x 8 rate-1 shading-dominated scene costs at most 1.2 s, at least 3 times faster than raytrace's
3.64 s today; motion scenes are no slower; sparse scenes are judged by grid count; memory is recorded"):

- **Static: 1.32 s, 10% over the 1.2 s budget (2.76 times faster than `hits`, not 3).** Not a threshold change and not tuned: reported for the maintainer.
  REYES shades the same scene in 0.56 s (Phase 0), so the cells path costs 2.4 times REYES here.
- **Motion: 1.95 s against 3.67 s `hits`: no slower (1.9 times faster).** REYES motion in Phase 0 was 2.22 s. Peak resident size is 97.9 MB against 12.3 MB:
  17 strata per leaf keep one set of shaded vertex values per (leaf, stratum). That is 8 times the `hits` figure for this one 320 x 240 scene and 1.3 times
  REYES's 74.3 MB; it is the figure to weigh for Q9 (with the interim shutter test every surface of a frame that samples motion gets 17 strata, a moving one or not; a frame with no motion keeps one set; Phase 5's per-frame "static for shading" value is what narrows this).
- **Sparse (`CropWindow` one pixel wide): grids shaded 52 against REYES's 52 shaded (56 created)** (`CellShade_SparseLargeObject`: "reyes created 56 grids
  (shaded 52), raytrace cells shaded 52"). Time 0.02 s against 0.04 s `hits`. SC-007 holds: the huge plane is not diced as a whole.
- **Displaced ground plane: 6.22 s against 9.54 s `hits` (user 6.19 s), `-t:4` wall 1.77 s: a 3.5 times speedup on 4 threads (user time 6.76 s against 6.19 s).**
  The single `std::call_once` layout of the surface does not serialize visibly: if the layout build were the serial part, `-t:4` could not drop the wall
  time to 28% of `-t:1`. No PAUSE and no proposal for research R1's lazy-descent alternative.
- Peak resident sizes: static 18.2 MB, motion 97.9 MB, sparse 13.7 MB, displaced 24.0 MB (hits: 12.7, 12.3, 12.8, 14.3 MB).
