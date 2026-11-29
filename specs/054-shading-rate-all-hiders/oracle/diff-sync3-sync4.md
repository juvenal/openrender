# Oracle diff: sync3 (master 76331877) against sync4 (the merge of master f03a4b71, maintainer's commit d1177f77), macOS and Linux

Command: `python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --diff sync3 sync4` (records `oracle/sync3-{macos,linux}.json`, `oracle/sync4-{macos,linux}.json`; sync4 is `--record sync4 --jobs 2` on each host).

**3 scenes moved, the same 3 on both platforms; each is documented in the commit message of #235 (bf85686c), none is a REYES "P" AOV scene.**
- `csg-hero-displaced-reyes.rib` and `csg-hero-displaced-raytrace.rib` (#235): unchanged RIBs; the sphere primitive's `Displacement` no longer leaks into the cylinder primitive after `SolidEnd` (nested `SolidBegin` now saves and restores the attributes), so only the sphere is displaced. The commit says: "No reference image".
- `nupatch-vase-trimmed-malformed-instanced.rib` (#235): its instances take the world's attributes, not the last definition's (`ObjectBegin`/`ObjectEnd` now save and restore them): six white vases instead of six green ones. Master re-captured its reference image.

New scenes (not moves): the 6 `aov-p-space-*` scenes (#230's, from master) and this branch's `cell-foot-*` scenes (9 on Linux, 2 on macOS, whose sync3 record already held the others). Scenes gone: none. No pre-existing scene with a REYES "P" output variable moved.
