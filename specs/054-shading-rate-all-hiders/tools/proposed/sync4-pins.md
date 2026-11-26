# SYNC 4 (master f03a4b71, commit d1177f77): one approved pin moved, and one failing master test (proposal; nothing applied)

## 1. `CellShade_ReyesByteIdentical`: `csg-hero-displaced-reyes` moves (#235)
Both platforms, the same cause as in `oracle/diff-sync3-sync4.md`: nested `SolidBegin`/`SolidEnd` now scope the attributes, so the cylinder primitive no longer takes the sphere's `Displacement`. One line per platform (old, then new; the new ones are the `sync4` records' hashes of the same file):
```
Linux
- d8f8322f3eeb1dfe3bed3a5b27ca128a4364c90f78e26893cc7dea2c67da351c  examples/rib/tests/csg-hero-displaced-reyes.rib/csg-hero-displaced-reyes.tif
+ 75d3d24fa6634e4c7a600a90256e334564e07b60661ef13d872ccd986ffcebf8  examples/rib/tests/csg-hero-displaced-reyes.rib/csg-hero-displaced-reyes.tif
macOS
- 6a54bab1a9f499c9c2aafffdd9d3247e6347f48f0fcd25feb6e2b17a0db49f17  examples/rib/tests/csg-hero-displaced-reyes.rib/csg-hero-displaced-reyes.tif
+ 618e14689baa86527b98d8a4f265909c05ceb58cc153a834e630093c1ed918b6  examples/rib/tests/csg-hero-displaced-reyes.rib/csg-hero-displaced-reyes.tif
```
(The Linux failure of the test on the merged tree is this one scene: `FAIL examples/rib/tests/csg-hero-displaced-reyes.rib ... 48 scenes, 50 files compared with .../linux/reyes-hashes.sha256, 1 failures`. The macOS run of the test is pending: swap.)

## 2. `photonmap_ObjectDefinitionRelease` fails on the merged tree: it is #235's, not this branch's
`tests/unit/photon_map/test_photon_map_sessions.cpp` (master's test, last touched long before #235) asserts that an in-world object definition keeps the photon map alive past `RiWorldEnd` ("The definition still holds the attributes, and so the map"; the comment in its CMakeLists: "an in-world object definition shares the attributes holding the map, so the map must outlive RiWorldEnd"). With #235 `RiObjectBegin`/`RiObjectEnd` save and restore the attributes, so the definition no longer shares the world's attribute block: the failure reads `watching world map ... (refCount 1, 1 photons)` / `FAILED: map freed at RiWorldEnd while an object definition's attributes still held it`. Evidence that #235 is the cause and this branch is not: a scratch edit on Linux (reverted at once and verified identical) removing only `attributeBegin()` and `attributeEnd()` of `RiObjectBegin`/`RiObjectEnd` makes all three `photonmap_*` tests pass; the previous Phase 3 everyday runs on both hosts (before the merge) had this test green. (My first scratch edit removed an attribute end in the wrong function and proved nothing; it was discarded and redone on exactly those two functions.) It is a master defect (the test or #235's scoping) for the maintainer: I changed nothing.
