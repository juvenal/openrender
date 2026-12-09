# Quickstart: validating spec 054

Run every build and test through `~/.claude/bin/cpujob <label> ...`, in the foreground: `-j4` at most, `-j2` for the sweep. Never run a test
binary directly. The paths are relative to the worktree, `/Volumes/Projects/Development/CLI/openrender-worktrees/054-shading-rate-all-hiders`.

## Prerequisites

- The worktree is synced with current master by the first task of Phase 0 (#197, #199, #200, #204 and #115 are on master; services 2.6.1). #205 comes with the Phase 2 sync.
- A configured build tree `build/` (about 2.8 GB): `cpujob 054-cfg cmake -B build -S .`
- Build: `cpujob 054-build cmake --build build --config Release -j4`

## 1. Inert by default (US4, SC-004): every phase before the flip

```bash
cpujob 054-oracle python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --check base --case ABC   # hashes of every output vs the phase-0 record (cases per phase: tasks.md, "Oracle scope")
cpujob 054-arch   ctest --test-dir build -L architecture --output-on-failure
cpujob 054-all    ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure
cpujob 054-sweep  ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure        # at the phase-2, phase-4, phase-5 and flip gates
```

Expected:
- the oracle reports 0 differing files. It hashes **every file a scene writes**: every display (image, depth, AOV displays), `.gpm` photon
  maps, irradiance cache files and baked textures. It covers three cases:
  - every reyes, zbuffer and raytrace scene of the suite with the Option absent;
  - every raytrace scene with `Option "shadingrate" "camerahits" ["hits"]` prepended, which is the line-up's "before" form;
  - the reyes and zbuffer scenes **static for shading** with `cells` prepended. From phase 5 the other reyes scenes change (zbuffer scenes never change, RQ5) with
    `cells` on purpose (RQ3, #196) and are checked by the phase-5 tests instead;
- the allowlist and `metrics-baseline.txt` are unchanged except the one line lowered by Q18 (b) (approved);
- the everyday run and the sweep match the phase-0 baseline.

## 2. One meaning of ShadingRate (US1)

```bash
cpujob 054-rate ctest --test-dir build -R 'CellRate_' --output-on-failure
```

Expected: on each of the three hiders, the shaded-point count is the same at `PixelSamples 1 1` and `8 8`, and scales as 1/rate within one
division per grid edge at rates 0.25, 1 and 4.

Manual look: render `examples/rib/tests/cell-rate-4-raytrace.rib` with `orender -t:4`, through `cpujob`, using the environment from
CLAUDE.md's "Running a render" with `SHADERS` pointing at `build/shaders`. The `cell-rate-*` scenes print the cell counts through `Option "statistics"` (`numCellGridsShaded`, `numCellFallbackHits`).

## 3. The same cells as REYES (US2)

```bash
cpujob 054-cellset ctest --test-dir build -R 'CellSet_|CellMap_' --output-on-failure
```

Expected: zero differing keys and zero differing vertex outputs on every frame-filling kind scene. The silhouette scene reports its
differences without failing (Q6).

## 4. Footprint (US3)

```bash
cpujob 054-foot ctest --test-dir build -R 'CellFoot_' --output-on-failure
```

## 5. Determinism, motion and GI (US6, FR-017)

```bash
cpujob 054-det  ctest --test-dir build -R 'Determinism_cell-|CellTime_|CellGi_|CellCrop_|CellShade_OncePerGrid' -j2 --output-on-failure
cpujob 054-emot ctest --test-dir build -R 'AreaLight_EmitterMotion|AreaLightProbe_EmitterMotion' --output-on-failure   # with the Option-on variants
```

Expected:
- every determinism entry passes 3 of 3;
- the static frame reports shading time {0} and the motion frame {k/16};
- the EmitterMotion probes pass (prediction: research R7). A failure is reported as an FR-017a finding, never re-captured.

## 6. The line-up and the flip (US5), last phase only

```bash
cpujob 054-lineup python3 -I specs/054-shading-rate-all-hiders/tools/lineup.py build --images "$TMPDIR/054-lineup" --out specs/054-shading-rate-all-hiders/lineup.md
```

Then stop. The maintainer reviews `lineup.md`. After approval:
- flip the default;
- re-render the approved references once;
- lower the parity thresholds;
- record `rerendered-references.md`;
- run section 1 (except the oracle, which now expects the approved changes), the sweep, and the Linux validation: Ubuntu 24.04, GCC 13
  `-Werror`, one remote `cpujob` chain at `-j2`.

## 7. Documents (US7)

```bash
cpujob 054-docs ctest --test-dir build -R 'Cell_DocPaths' --output-on-failure
```

The manual (`docs/site/content/manual/reference/hiders.md`), `DEVNOTES_DETAILS/RIB_GUIDE.md`, `DEVNOTES_DETAILS/HIDER_PARITY.md` and
`specs/054-shading-rate-all-hiders/claude-md-draft.md` cite only paths and symbols that exist.
