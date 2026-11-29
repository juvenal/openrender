# SYNC 3 (master 76331877, merge 3221bd52): approved pins that moved (proposal; nothing applied; awaiting the maintainer)

SYNC 3 brought #203, #209, #228 (teapot winding), #208 and #210 (REYES AOV v3 corner). Two Phase 1 tests went red on Linux (`-L cellshading`), both for the
documented reason; nothing else in `-L cellshading` or `-L architecture` moved (the 32 cell tests other than these two are green, `CellShade_AovChannels` included).

## 1. `Cell_Characterize_StaticAovFourthCorner` flips, as it was written to (Q12, #210 fixed on master)
The test pins today's behaviour of the static-frame AOV defect and "is written to flip when the defect is fixed (the approved expectation then changes in a
PAUSE)". Measured on Linux after the sync: `static-aov-corner: largest |AOV - colour| = 0 (s 0, t 0)`; `moving-aov-corner: 0 (s 0, t 0)`; the check
`the static difference 0 is below 0.03: the fourth-corner defect is gone` fails. Proposed expectation change: the static case is held to the moving case's
bound (largest difference at most `CELL_AOV_MOVING_MAX` = 1e-6), i.e. `CELL_AOV_STATIC_MIN` 0.03 is replaced by a maximum: in `test_characterize.cpp` the
static check reads "at most" instead of "at least", and `tests/cellshading/CMakeLists.txt` passes `${CELL_AOV_MOVING_MAX}` for both arguments (the test keeps
its name; `CELL_AOV_STATIC_MIN` is deleted). Nothing is widened: the tolerance applied to the static case becomes the moving case's existing 1e-6.

## 2. `CellShade_ReyesByteIdentical`: three reyes teapot references move (#228)
The REYES byte-identity references (`tests/cellshading/reference/<platform>/reyes-hashes.sha256`) hold the images of 48 reyes scenes recorded before the
Phase 1 refactor. #228 changed `geometry/teapot.rib`'s winding, so the three teapot scenes of the list changed bytes on master itself (all 25 teapot scenes
of the oracle moved the same way: `oracle/diff-sync2-sync3.md`), with no change from this branch. Linux, the three lines (old, then new; the new ones are the
`sync3` oracle record's hashes of the same file, taken by the same renderer):
```
- 5b929d40394f4a1a96f38aa3095668ecea46ec4f5f0e68fd5473b0fdbff62645  examples/rib/tests/teapot-matte-reyes.rib/teapot-matte-reyes.tif
+ 0c9569e1c884a2ef129d8479e613fbf2f0ff2f6d13b4e033ce175c91bc3820db  examples/rib/tests/teapot-matte-reyes.rib/teapot-matte-reyes.tif
- b77ae82450095021f979c456ff9ea92484b73f0e13755521761cd0f2311028d2  examples/rib/tests/teapot-full-metal-reyes.rib/teapot-full-reyes.tif
+ a92b668a289b067c2a90ecec72586e8cad9534243ab4c8a89153152457612ddb  examples/rib/tests/teapot-full-metal-reyes.rib/teapot-full-reyes.tif
- af73323be36762fa98a15cf92937ef54b855def88758e204df3714be0fce145a  examples/rib/tests/teapot-motion-reyes.rib/teapot-motion-reyes.tif
+ 86cd85d13eb168fc4e53b0018377f7112ce829e4b966b5ee255f35352b3f1383  examples/rib/tests/teapot-motion-reyes.rib/teapot-motion-reyes.tif
```

macOS, the same three scenes (old, new; the new ones are the macOS `sync3` record's hashes):
```
- 4a9626e1e8cb33af6aa5caa70cb64ecde13f312752b2acfcd5a6a3c8e53469c2  examples/rib/tests/teapot-matte-reyes.rib/teapot-matte-reyes.tif
+ 94638b0a71b99b5c1a00c0b4d9437c717f4720b6273b11a93df3ac65e5def8fa  examples/rib/tests/teapot-matte-reyes.rib/teapot-matte-reyes.tif
- a837973501ddc08d696ab0f074cfbe8555515f32746ac1a1ee2e2167c7228b24  examples/rib/tests/teapot-full-metal-reyes.rib/teapot-full-reyes.tif
+ d1c1fcf6294c1bd53f82a35b3b74914e4fb51707763534b49c9b8d878c6195fc  examples/rib/tests/teapot-full-metal-reyes.rib/teapot-full-reyes.tif
- 654519cb1f64c674444e28d1ffbc2ff65e54bdc6ae6af016581dc7d8cdaf6ad1  examples/rib/tests/teapot-motion-reyes.rib/teapot-motion-reyes.tif
+ 6a66b9be4dd955d0a22238d6210975e9267e58e4fea7682daaf22926edd0e349  examples/rib/tests/teapot-motion-reyes.rib/teapot-motion-reyes.tif
```
The macOS `Cell_Characterize_StaticAovFourthCorner` reads the same as Linux (static 0, moving 0). Everything else of `-L cellshading` and `-L architecture` is green on both hosts after the sync (the Phase 3 tests below are new).
