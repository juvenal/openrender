# Quickstart: validating spec 058

Every build and test goes through `~/.claude/bin/cpujob <label> ...` (one machine-wide lock, `nice -n 19`, at most `-j4`; long runs
at `-j2`, in the background, with the coordinator watching). Never run a test binary directly. Paths are relative to the worktree
`/Volumes/Projects/Development/CLI/openrender-worktrees/058-camera-ray-type`.

## 0. Before the first source edit: the baseline

The oracle's baseline must come from the starting tree, so it is recorded before any file under `src/` or `tests/` changes.

```bash
~/.claude/bin/cpujob 058-configure cmake -B build -S .                 # vcpkg auto-detected from VCPKG_ROOT (a manifest configure may build ports)
~/.claude/bin/cpujob 058-base-build cmake --build build --config Release -j4
cp specs/054-shading-rate-all-hiders/tools/oracle.py specs/058-camera-ray-type/tools/oracle.py   # then point SPEC at this spec
mkdir -p specs/058-camera-ray-type/oracle
cp specs/054-shading-rate-all-hiders/oracle/excluded-scenes.txt specs/058-camera-ray-type/oracle/
~/.claude/bin/cpujob 058-oracle-base python3 -I specs/058-camera-ray-type/tools/oracle.py --record base --jobs 2
~/.claude/bin/cpujob 058-sweep-base ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure   # background, ~13 min
```

Expected: `oracle/base-macos.json` lists every scene with its status and the SHA-256 of every output file; the sweep's entry count
(915 on master) and its pass list are recorded in `validation.md`.

## 1. The new tests are red on the starting tree

Red comes in two kinds, which cannot be shown from one build (under `-Werror` one target that does not compile stops `cmake --build`):

- **Compile-red**: the targets that use `BatchOrigin` do not build on the unmodified source. There are two. The new
  `test_shading_contract_origin_classification` (its own executable) is registered only with `-DOPENRENDER_058_RED_TESTS=ON`
  (default OFF, so the tree stays buildable), and `case_situations.cpp`'s program fails to build once its input edits are made
  (tasks T034, the first task of the source phase). Shown by building each target alone:

```bash
~/.claude/bin/cpujob 058-red-compile cmake -S . -B build -DOPENRENDER_058_RED_TESTS=ON
~/.claude/bin/cpujob 058-red-compile-build cmake --build build --config Release -j4 --target test_shading_contract_origin_classification
~/.claude/bin/cpujob 058-red-compile-off cmake -S . -B build -DOPENRENDER_058_RED_TESTS=OFF
# at T034, after the input edits of case_situations.cpp (the source still unmodified):
~/.claude/bin/cpujob 058-red-sit-build cmake --build build --config Release -j4 --target test_shading_contract_situations
```

- **Runtime-red**: the targets that compile on the unmodified source and fail with `None`. In Phase 2 the option is OFF and
  `case_situations.cpp` has only its expectation edits (T015), so its program compiles and is runtime-red like the others:

```bash
~/.claude/bin/cpujob 058-red-build cmake --build build --config Release -j4 --target test_shading_contract_camera_ray_type test_shading_contract_producer_situations test_shading_contract_situations test_shading_contract_point_source test_mode_step test_mode_det   # plus the target of case_globals_double.cpp (tasks T028)
~/.claude/bin/cpujob 058-red ctest --test-dir build -R 'ShadingContract_CameraRayType|ClosureMode_RayType|CameraRayType_SourceScan|ShadingContract_ProducerSituations|ShadingContract_Situations|ClosureMode_Both|ClosureDet_HiderParity|ShadingContract_PointSource' -j4 --output-on-failure
```

Expected: `ShadingContract_CameraRayType_{reyes,zbuffer,raytrace-cells,raytrace-cells-slo,reyes-threads}` fail (camera batches report
`None`); `_raytrace-hits` passes (its camera hits are shaded per hit and are `Camera` already);
`ClosureMode_RayType_raytrace-cells` fails (`None`); the edited `ProducerSituations`, `Situations`, `ClosureMode_Both_{reyes,zbuffer}` and
`ClosureDet_HiderParity` fail (they now expect `Camera`); `CameraRayType_SourceScan` fails (two matches in `shading.cpp`) and its
`_Fixture` run passes (it is `WILL_FAIL`); the two point-source tests pass (documentary edits).

## 2. After the change: the label

```bash
~/.claude/bin/cpujob 058-build cmake --build build --config Release -j4
~/.claude/bin/cpujob 058-label ctest --test-dir build -R 'ShadingContract_|ClosureMode_|ClosureDet_|CameraRayType_' -j4 --output-on-failure
~/.claude/bin/cpujob 058-label-small ctest --test-dir build -L smallscale -j4 --output-on-failure   # #291's 10 SmallScale_* tests
```

Expected: every test passes; the five approved files and `case_point_source.cpp` (D2) are the only edited expectations
([research.md](research.md) R7). The rendered matrix reports, per (setting, rate, primitive), the number of camera batches (non-zero
wherever the primitive draws) and zero `None` camera batches (SC-001); the displacement batches are `None` (SC-002).

## 3. After the change: nothing else moved

```bash
~/.claude/bin/cpujob 058-oracle-check python3 -I specs/058-camera-ray-type/tools/oracle.py --check base --case A --jobs 2
~/.claude/bin/cpujob 058-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure            # background
~/.claude/bin/cpujob 058-full ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure  # background
~/.claude/bin/cpujob 058-arch ctest --test-dir build -L architecture -j4 --output-on-failure
```

Expected: the oracle exits 0 with zero differing outputs (SC-004); the sweep has the same entry count and passes every entry; the full
run fails only where master fails (the known intermittent tests are re-run alone); `-L architecture` passes with the allowlist and the
metrics baseline unchanged (SC-008).

## 4. Linux

The same baseline-then-check sequence on the per-spec Linux tree (Ubuntu 24.04, GCC 13 `-Werror`), over ssh, through the remote
`cpujob` at `-j2`: build, `--record base` before the source change is synced, then `--check base --case A`, the sweep, and the
everyday run. Expected: the same results as on macOS (the label is platform-independent).

## 5. The documents (SC-006)

```bash
grep -rnE 'None` on a grid|None on a grid|None for a grid|`Camera` and `None` together|rasterised grid or point|ray type `None`|None for a rasterised grid|spec 058 \(the camera-hit|filed and open: #267|gotcha 49 and #267' \
  src tests DEVNOTES.md DEVNOTES_DETAILS CLAUDE.md NEWS.md docs \
  specs/029-hider-shading-separation/contracts specs/029-hider-shading-separation/data-model.md specs/035-closure-tree-bsdf/contracts
```

Expected: no statement of the old rule except inside the 2.9.0 history entry and the dated "amended by spec 058" lines (the merged
specs' plans, validations and drafts are out of scope: [research.md](research.md) R12). `CameraRayType_SourceScan` covers `src/`.
