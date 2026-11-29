# ReyesStrata_Times: a proposed change of one approved assertion. NOTHING APPLIED (the test is red on exactly this check).

`tests/cellshading/test_cell_shading.cpp`, `modeStrataTimes()` (approved at T096): the frame-filling moving quad (`cell-strata-constant-{reyes,raytrace}`) on reyes with `cells` and on
the raytrace cell path. Measured on macOS and Linux (the same): 861 (grid, time) shadings are on both, **their vertex outputs bit-identical (0 differ)**, **0 are only on
raytrace** and **57 are only on reyes**: six grids at the right edge of the moving quad (u from 0.5625, v 0.45 to 0.53) that reyes shades at every stratum once the grid is
drawn at all, where the raytrace cell path shades a stratum only when a camera hit lands in a cell at that stratum (those grids are hit only at the first 13 strata).
Reyes shades a drawn grid whole and the cells shade on demand: a reyes set larger than the cells' is the design (research R4), not a defect; the approved assertion
"the same set" was stronger than that.

```diff
-        CHECK(!quadReyes.grids.empty() && onlyReyes == 0 && onlyRt == 0, "reyes and the raytrace cell path shade the same set of (grid, time)");
-        CHECK(!quadReyes.grids.empty() && differ == 0, "and the vertex outputs of every (grid, time) are bit-identical (the same keys: NQ3)");
+        CHECK(!quadReyes.grids.empty() && onlyRt == 0, "every (grid, time) the raytrace cell path shades is one reyes shades too (reyes shades a drawn grid at every stratum; the cells, only those a hit needs)");
+        CHECK(!quadReyes.grids.empty() && differ == 0 && same == quadRt.grids.size(), "and the vertex outputs of every one of them are bit-identical (the same keys: NQ3)");
```

The first line's text in the printed summary stays (`%zu only on reyes` is reported, not asserted). The strongest property kept: every raytrace shading, vertex output for vertex output, equals reyes's;
nothing is relaxed about the values.
