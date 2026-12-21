# Contract: Tests, Baselines and the Oracle

Every new test is shown to the maintainer before it is written, and shown red before its code lands (constitution III). No threshold
is widened and no test is disabled. Two references follow from the generated header (research R7): one line of
`tests/precomp/reference/stochasticPrimitives.raw.h`, approved 2026-12-20, and the hash in
`tests/direct/fixtures/stochasticPrimitives.sha256`, approved the same day (M-1).

## Baseline tasks (Phase 1, before any source edit)

| Task | What is run | What it settles |
|---|---|---|
| B-1 | archcheck on a complete build, macOS and Linux | the true counts: expected 142 lines and 503 references, 68 members |
| B-2 | the unmodified `precomp` in a scratch tree | it reproduces the raw reference byte for byte, and its output with the licence header, formatted, the tracked header. If it does not, stop and ask |
| B-3 | the two light scenes below, photon hider | that a photon map depends on `allLights` and not on `LightFrame`'s set. Confirms research R5 |
| B-4 | this spec's oracle at `-t:1`, macOS and Linux | the base record of every image and file |
| B-5 | the oracle's `-t:4` and `-P:2` cases, macOS and Linux | their base records. Each scene is rendered twice first; one that is not stable on the starting tree is listed and left out, with its issue |
| B-6 | nothing local: the `master-gate` run of the start commit is read (it passed on `f35d5193`, 2026-12-20) | the starting tree's failing set on both platforms: empty for the gate's tests. The project rules do not allow a local everyday run |
| B-7 | the determinism sweep of the starting tree, only if the sweep at converge shows a failure | whether that failure is the starting tree's. The rules run the sweep once, at converge |
| B-8 | the timing scenes, three runs each at `-t:1` and `-t:4`, alone on an idle machine, macOS | the run-to-run spread of Q6 |
| B-9 | nothing local: the nightly run of the start commit is read. If there is none, a failure at converge is repeated on a build of the starting tree | the failing set of `nightly-only.txt`'s tests |

The records go to `specs/063-hider-frame-value/oracle/`. They are valid for the source of `f35d5193`. When a fix on master that changes
an image is merged in, the base is recorded again from that master, never from the branch.

### The light scenes of B-3

- `lights-two-frames.rib`: frame 1 (any camera hider) declares light A in its world; frame 2 runs the photon hider with light B. The map
  is compared with that of a file holding frame 2 alone. `allLights` predicts a difference, `LightFrame` none.
- `light-from-procedural.rib`: one photon frame whose light comes from a `Procedural` that is expanded while the frame renders. If such a
  light cannot reach the photon hider on the starting tree, that is recorded and the first scene carries the check.

## New tests (Phase 2, label `hider_frame`)

They live in `tests/unit/hider_frame/` and use a hider double registered with `OR_REGISTER_HIDER`, as `tests/unit/registry/` does.

| Test | Proves | Red evidence |
|---|---|---|
| `HiderFrame_Default` | with nothing installed every member is zero, null or `DEPTH_MIN`; an installed value reads back bit for bit; after the uninstall it is the default again | the header does not exist on the starting tree; mutation: the uninstall does nothing |
| `HiderFrame_EqualsCore` | each of the 45 moved members, read where a hider reads it, equals its static bit for bit: early members in the constructor, all members in `prepareToRender()`, at the start and end of the rendering loop, and in the destructor. `SHiderFrame::value` is the address of the value | mutations: one copy left out; the first install moved after the hider loop; the second install left out |
| `HiderFrame_Lifetime` | the value is installed in every hider destructor and is the default after `endFrame()`, for: two frames in one session; a refused frame; a frame aborted while the second hider is built | mutation: the uninstall moved before the hiders are destroyed |

Scene shapes of `HiderFrame_EqualsCore`: the defaults; a crop window; another bucket size; `PixelSamples 3 2`; a depth filter other than
the default; a clipping plane; arbitrary output channels (`numExtraSamples` not 0); a deep-shadow display (`flags` changes in
`beginDisplays()`); a moving camera; `-t:1` and `-t:4`; the second frame of a session. Every shape sets values that differ from the
defaults, so a member that is not copied cannot pass by being zero.

A shape can also pass because its frame never ran. So every shape asserts that each comparison point (constructor, `prepareToRender()`, loop
start, loop end, destructor) compared something, once per thread. The deep-shadow shape needs a double that declares
`deep-shadow-output` (without it the frame is refused, `stochastic.cpp:1424-1430` lists what reyes declares) and square power-of-two buckets.

A network server's single thread is covered by the `-P:2` renders (research M-3).

## The scan (Phase 7, label `architecture`)

| Test | Proves | Red evidence |
|---|---|---|
| `HiderFrame_MovedNames` | no file of `src/ri/hiders/`, comments included, names `CRenderer::` with any of the 45 moved names; an empty directory is an error | run on the starting tree: 425 code references and 8 comments |
| `HiderFrame_MovedNames_Fixture` | the driver runs the same script on a fixture with one restored read in a source, one in a header, one in a copy of the generated header and one write of `hiderFrameSlot` elsewhere, and on two lines that must not be reported (a member that stays and begins with a moved name, the slot named in the allowed file); it passes only if the script fails and reports exactly the four seeded lines | the fixture is the mutation; registered with `WILL_FAIL` or as `run_fixture.cmake` does |

## Existing tests that guard each phase

| Phase | Tests |
|---|---|
| all | `-L architecture`, `-L hider_frame` |
| 2 | `-L registry` (the refused and aborted frames), `-L geometry_contract`, the preview tests (`libRIBVector` links) |
| 3 | `-L gi_split`, `-L '^gi_determinism$'`, the photon tests of `-L arealight`, `-L shading_contract` (the trace replay) |
| 4 | `-L cellshading`, `-L camera`, `-L points_curves` |
| 5 | `-L cellshading`, `-L hiders`, `-L shading_interpolation`, `-L dof_shading_rate`, `CellShade_ReyesByteIdentical` (nightly-only: run by name) |
| 6 | as Phase 5, and `-L precomp`, `D20_HookClassicInert`, `-L direct`, `-L texture_tile` (it renders the deep-shadow fixture) |

No existing test source is edited.

## The oracle

A copy of spec 042's `oracle.py` under this spec's `tools/`, with:

- **added scenes**: `tests/unit/texture_tile/deep-shadow-fixture.rib`; one more `"tsm"` scene with opaque, translucent and moving geometry
  (spec-local, generated), since the fixture is one still sphere; `tests/arealight/scenes/photon/`; `tests/photon_refraction/scenes/`;
  `tests/direct/`'s scenes; the B-3 scenes;
- **a `-t:4` case**: one scene per hider and effect, and every photon and GI scene;
- **a `-P:2` case**: five scenes by name, one each for reyes, zbuffer and raytrace, one with an irradiance cache, and one deep-shadow scene
  (a server sends its deep-shadow file over a channel of its own, `rendererDisplay.cpp:214-217`). A photon scene joins if it runs
  under `-P:2` on the starting tree. A scene that fails or is not stable there is listed with the reason and left out.

It records every file a scene writes: images, `.gpm` photon maps, irradiance caches, deep shadow maps.

| When | Platform | Scope |
|---|---|---|
| Phase 1 | macOS, Linux | all cases, base |
| Phases 3 to 6 | macOS | `-t:1` scenes of the phase's hider |
| Converge | macOS, Linux | all cases |

Acceptance: no differing byte.

## The timing gate (Q6)

Scenes: `csg-sphere-cube-difference-reyes-1600`, `camera-motion-huge-reyes`, `motion-3-reyes`, `csg-sphere-cube-difference-zbuffer-1600`,
`csg-open-quadric-caps-zbuffer`, `teapot-motion-raytrace`, `csg-sphere-cube-difference-raytrace-1600`, `cell-perf-displaced-raytrace`, and one photon
scene with the photon count raised until it runs for at least 5 s (the stock ones take 0.3 s, too short to time).

The median of three runs at `-t:1` and at `-t:4` on the finished tree lies within the spread of B-8. The two builds are timed
alternately, in the same session, with nothing else running. A scene outside the spread is a defect to find, not a number to explain.
