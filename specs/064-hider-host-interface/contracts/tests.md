# Contract: Tests, Baselines, Oracle and Timing

Style of spec 063's `contracts/tests.md`. Every new test has red evidence before the code that makes it green (constitution III); the list of new tests
and of edited existing tests is shown to the maintainer before Phase 1's tests are written. Every build, test and sweep runs through
`~/.claude/bin/cpujob <label> <command>` (never above `-j4`; the sweep at `-j2`); the coordinator is asked before the first one.

## Baselines (Phase 1, on the starting tree, before any source edit)

| Id | What | Platforms | Output |
|---|---|---|---|
| B-1 | archcheck's own count of the 49 DB-011 lines and the Hiders metric (78 references, 23 members) | macOS, Linux | `oracle/arch-base-<platform>.txt` |
| B-2 | the byte oracle, `tools/oracle.py --spec specs/064-hider-host-interface`, cases `t1`, `t4`, `p2` over the scene sets below | macOS, Linux | `oracle/base-<sha>-<platform>.{json,txt}`, `oracle/excluded-scenes.txt` |
| B-3 | the timing spread: 3 runs of each timing scene at `-t:1` and `-t:4`, alone on an idle machine | macOS | `oracle/timing-base.json` |
| B-4 | the recorded work sequences: for each hider, the `(thread, kind, x, y / photon range)` sequence `dispatchJob` gives at `-t:1` on three frames (a bucket frame, a cropped frame, a photon frame) | macOS | `tests/hider_host/fixtures/work-*.txt` |
| B-5 | the recorded commits: for each camera hider the `(left, top, xpixels, ypixels, bucket)` of every `CRenderer::commit` at `-t:1`, with and without a crop window | macOS | `tests/hider_host/fixtures/commit-*.txt` |
| B-6 | the bytes a `-P:2` client receives in order for one bucket (header, pixels, channel data), recorded by one in-process program (a socketpair end as `CRenderer::netClient`, a reader thread, a one-bucket frame with a bucket-data channel) on the starting tree, the same program the Phase 2 test runs; and whether `sendBucketDataChannels` returns at once with no client | macOS | `tests/hider_host/fixtures/net-*.bin`, a line in `research.md` R3 |
| B-7 | the `raytracingFlags` value `CGeometryFrame` copies, per hider, on four frames in a row (reyes, raytrace, photon, reyes) | macOS | `tests/hider_host/fixtures/rayflags.txt` |
| B-8 | the undefined `CRenderer` symbols of every hider object (`nm`, per platform) | macOS, Linux | `oracle/undefined-base-<platform>.txt` |
| B-9 | `ribvector_core_sweep.sh` over the starting tree's build | macOS | `oracle/ribvector-sweep-base.txt` |
| B-10 | the deep shadow file of `tsm-mixed.rib` and of the new `-t:1` deep scene: sha256 of the bytes | macOS, Linux | in the oracle's records |

## Scene sets (A4)

Spec 063's sets (`tools/scenes-{t4,p2,slow}.txt`) plus scenes written by `tools/gen_scenes.py` of this spec:

- a custom pixel filter in each mode (`PixelFilter "gaussian" 3 3` in precomputed mode; a filter set so the mode is continuous) on reyes, zbuffer and
  raytrace (the filter's two modes are the cluster E readers);
- a deep shadow frame at `-t:1` (stable bytes) and at `-t:4` (left out, GitHub #413, listed with the issue);
- AOVs that are composited, not composited, and matte on each camera hider (the layout's compositing paths: `compChannelOrder`, `nonCompChannelOrder`);
- a `-P:2` render with a bucket-data channel (an irradiance cache), for the commit-and-send;
- a cropped window and `-t:4` frames of a bucket scene (the crop-margin clear in the commit).

A scene that differs between two renders on the starting tree is left out and listed with its reason in `oracle/excluded-scenes.txt`.

## New tests (label `hider_host`, `hider_film`; architecture additions)

| Test | Proves | Red before |
|---|---|---|
| `HiderHost_Default` | `hiderHost()` and `hiderFilm()` are never null; the default host answers End and no-ops; the default film is all zero with a default layout and filter | the header does not exist |
| `HiderHost_WorkEquivalence` | the host double over each dispatcher gives the B-4 sequences | no host |
| `HiderHost_Drives_reyes`, `_zbuffer`, `_raytrace`, `_photon` | each built-in hider, built through its table and driven by the double on a one-bucket frame (a photon bundle for photon), finishes, calls `nextWork` until End, hands each bucket to `commitBucket` once with the expected rectangle and bucket, and, from Phase 3 and Phase 4 on, reads its layout and filter from the film the double installs through `installHiderHostForTest` (a null-array no-AOV layout is a second case; the test is extended in the phase that moves each reader, red until the readers move) | no host |
| `HiderHost_NoCoreReach` | the same, with the statics poisoned by cluster (R12). **The set grows with the phases** (analyze decision 2026-12-30): Phase 2 poisons F, G and W, Phase 3 adds D, Phase 4 adds E, Phase 5 adds H, Phase 6 finalises it with all 23; the poison function takes the set of clusters | the hiders read the statics |
| `HiderHost_Drives_reyes_deep` (Phase 5) | the stochastic hider driven by the double on a deep-shadow frame with a double `OrFilmDeepOutput`: one `beginTile` and one `endTile` per tile in tile order, the buffer is the tile's bytes, the threshold is the double's; a refusing `endTile` gives one `CODE_SYSTEM` error, no index entry and a clean return; cluster H poisoned | the hider reads the deep-shadow statics |
| `HiderHost_NoCoreSymbols` | no hider object has an undefined `_ZN9CRenderer`/`_ZN16CRendererContext` symbol (B-8's list is the red run) | the objects have 49 |
| `HiderHost_CommitOrder` | `commitBucket`'s calls to the core are the B-5 sequences and the channel send follows the pixel send | no host |
| `HiderHost_NetCommitSequence` | with a socketpair client, run by the same in-process program that recorded B-6 on the starting tree (it sets `CRenderer::netClient` to one end of a socketpair, renders a one-bucket frame with a bucket-data channel through the C API and a reader thread records the bytes), the bytes the client receives equal B-6 and the network lock is released before the channel send | no host |
| `HiderHost_RayFlags` | the `CGeometryFrame` value per hider equals B-7 over four frames; no leak; the bit appears at the hider's constructor, as before | no host |
| `HiderHost_Lifetime` | the host is installed before the first hider and until the last is destroyed; a refused and an aborted frame install and clear it | no host |
| `HiderHost_SlotWriters`, `_Fixture` | no file but the three named (`hiderHost.{h,cpp}`, `rendererHost.cpp`) writes either slot (host, film); the fixture of seeded violations fails | no scan |
| `HiderFilm_Layout` | the description's pointers and counts equal the statics in six AOV configurations (none, one composited, one not, matte, mixed, 3 displays) | no film members |
| `HiderFilm_IntegratorFrame` | the `OrIntegratorFrame` layout equals the description's (SC-005) and `rendererTransport.cpp` has no read of the statics | the statics are read |
| `HiderFilm_Filter` | width, height, mode, kernel pointer and function equal the statics in both modes | no filter member |
| `HiderFilm_Deep_Tile` | with the file double, `beginTile` locks and returns the position, `endTile` writes the floats, the index entries equal `(position, size)`, and the lock is released; the order of two threads' tiles follows the order of their `beginTile` | no deep output |
| `HiderFilm_Deep_FailedWrite` | a failed `endTile` reports one error, records no entry, releases the lock (Q7) | no deep output |
| `HiderFilm_Deep_NullInRender` | the film an integrator's `render` receives has `deepOutput == NULL`, layout and filter filled (Q6) | no members |
| `HiderHost_MovedNames`, `_Fixture` (architecture) | none of the 23 names as `CRenderer::<name>` (the whole identifier, as spec 063's scan matches), and no `renderer.h` include, in `src/ri/hiders/`, comments included; the fixture holds one violation per name, one include and one bare word that must not fail | the names are there |
| `HiderHost_DocPaths`, `_Mutation` | `HIDER_HOST.md` agrees with the headers and the contracts; each mutation fails | no guide |
| `FilmAbi_C17` (new, `tests/hider_film/`) and `Direct_AbiLayout` (edited, label `plugin_abi`) | `FilmAbi_C17`: the film header compiles as strict C17 and the new sub-structs and the three appended pointers are pinned (sizes and offsets); `Direct_AbiLayout` keeps asserting the 2.1.0 offsets and the version text. The two never assert the same fact | the structs do not exist |

Existing tests that gain a case or are edited: the three work-unit doubles (`tests/unit/registry/hider_double.cpp`, `tests/unit/hider_frame/frame_double.cpp`,
`tests/lights/test_bound_emission_outside_shading.cpp`: `CRenderer::dispatchJob` and `CRenderer::CJob` become the host's `nextWork` and `SHiderWorkUnit`), the five test sites whose `OrTransportFilm` aggregate initialiser must name the three new members under `-Wextra -Werror`
(`tests/direct/transportDoubles.h`, `directHarness.h`, `test_estimator.cpp`, `test_table_checks.cpp`, `direct_layout_c17.c`: Phase 3, mechanical, each shown), the two
data viewer tests (`tests/preview/test_data_world_init.cpp`, `test_dataview_chunking.cpp`: the `CPhotonMap` constructor and `write(NULL)`, research R10, Q8), the five
tests that pin 2.1.0 (`film-table.md`), `Architecture_DomainBoundaries` (an empty allowlist), `SceneInterface_RibVectorResidual` (the row), `PluginAbi_DocPaths`,
`Direct_DocPaths`. Each edit is proposed as a diff to the maintainer; no expectation is weakened, no threshold widened, no test disabled.

## The timing gate (SC-006)

`tools/timing.py` copied from spec 063 (the same method: A B A B A B alternating, the median of the new within the range of the base's three runs).
Scenes: spec 063's nine plus a deep-shadow scene at `-t:1`, the custom continuous-filter scene on stochastic and raytrace, and a composited-AOV scene on reyes (stochastic) and on raytrace (the layout reads are per fragment and per pixel there). The cost is at risk in
three places and each is measured in its own phase, not only at the end: the layout reads in the stochastic per-fragment and per-pixel loops (Phase 3), the
filter kernel reads (Phase 4), the deep tile buffer (Phase 5: peak RSS as well). A failed gate is reported with the numbers; the fallback of R6 (a member
bound in the constructor) is tried before any other change, and a gate failure is never answered by a looser bound.

## Mutation evidence (SC-007), once per phase

Restore one `CRenderer::` read (or its include) in the phase's files: `Architecture_DomainBoundaries` and `HiderHost_MovedNames` fail; undo. Phase 2: make
the double's `commitBucket` skip the send, `HiderHost_NetCommitSequence` fails. Phase 3: swap two layout arrays in the builder, `HiderFilm_Layout` and
`HiderFilm_IntegratorFrame` fail. Phase 5: take the tile's position after the compute, `HiderFilm_Deep_Tile` fails.

## End of converge (A6), macOS and the Linux validation host

The nightly-only tests of `tests/ci/nightly-only.txt`, the determinism sweep (`-L '^determinism-sweep$' -j2`), the byte oracle (`tools/oracle.py --spec
specs/064-hider-host-interface`, cases t1, t4, p2), the timing gate, `ctest -L architecture`. The failing set equals the starting tree's.
