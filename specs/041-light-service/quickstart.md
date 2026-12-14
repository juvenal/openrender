# Quickstart: validating the light service (spec 041)

Every build and test goes through `~/.claude/bin/cpujob` (one machine-wide lock, `nice -n 19`, at most `-j4`; the sweep `-j2`). Check
`~/.claude/bin/cpujob --status` first. Never run a test binary directly.

## 0. Before the first source or test edit (Phase 1)

Precondition (met): the branch tip is `84270f42`, the merge of master `fa62c81b`, so `tests/support/scopedTempDir.h` is present. The
starting tree is that commit; baseline checks use `git diff 84270f42 -- <paths>`.

```bash
cd /Volumes/Projects/Development/CLI/openrender-worktrees/041-light-service
~/.claude/bin/cpujob 041-base-build cmake --build build --config Release -j4
# the byte oracle: a copy of spec 058's (case A only, which needs no change), SPEC pointed at this spec, the copied exclusion list
cp specs/058-camera-ray-type/tools/oracle.py specs/041-light-service/tools/oracle.py
cp specs/058-camera-ray-type/oracle/excluded-scenes.txt specs/041-light-service/oracle/
~/.claude/bin/cpujob 041-oracle-base python3 -I specs/041-light-service/tools/oracle.py --record base --jobs 2   # writes oracle/base-macos.json
git rev-parse HEAD > specs/041-light-service/oracle/base-macos.commit.txt
# the sweep's entry list
~/.claude/bin/cpujob 041-sweep-list ctest --test-dir build -N -L '^determinism-sweep$' > specs/041-light-service/oracle/sweep-list-base.txt
```

On Linux, record `base-linux.json` in
`~/Projects/Development/CLI/openrender-041` (step 5) before the first edit is synced.

## 1. Unit tests: kinds, registry, keys, visibility (no renderer)

```bash
~/.claude/bin/cpujob 041-build cmake --build build --config Release -j4
~/.claude/bin/cpujob 041-unit ctest --test-dir build -L light_service -R '^(LightKind_|LightRegistry_|LightService_(Selection|Purity|SamplingSites|SubpathKeys|NoServicesStep)|LightVisibility_ExactNeverSilent)' -j4 --output-on-failure
```

Expected:
- each Monte Carlo check prints N, σ and the bound, and passes;
- every `*_PdfAgreement` and `*_EmittedPower` agreement row is exact;
- `LightRegistry_WrongMajor` prints one diagnostic and registers nothing;
- `LightRegistry_Rsl2Refuses` prints the spec 047 diagnostic.

## 2. The classic adapter and the bound light (in-process renders)

```bash
~/.claude/bin/cpujob 041-adapter ctest --test-dir build -L light_service -R '^Light(Adapter|Bound)_' -j4 --output-on-failure
```

Expected:
- `LightAdapter_Equals_*`: 34 entries, all bit-identical (the test prints the number of points and entries it compared);
- `LightAdapter_StateRestored` byte-identical;
- `LightBound_Irradiance_*`: the error falls at 16, 64 and 256 samples;
- `LightBound_MovingDefault294` agrees at 0 and differs at t > 0 by the expected amount.

## 3. Visibility, thread identity, frame lights, no RIB route

```bash
~/.claude/bin/cpujob 041-vis ctest --test-dir build -L light_service -R '^(LightVisibility_|LightService_(ThreadIdentity|FrameLights|NoRibRoute))' -j4 --output-on-failure
```

## 4. Inertness (US7, SC-009): nothing changes without a consumer

```bash
~/.claude/bin/cpujob 041-oracle-check python3 -I specs/041-light-service/tools/oracle.py --check base --case A --jobs 2
~/.claude/bin/cpujob 041-arch ctest --test-dir build -L architecture -j4 --output-on-failure
~/.claude/bin/cpujob 041-full ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure
~/.claude/bin/cpujob 041-det  ctest --test-dir build -L '^determinism$' -j2 --output-on-failure
~/.claude/bin/cpujob 041-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure   # run in the background, log to a file
~/.claude/bin/cpujob 041-sweep-list ctest --test-dir build -N -L '^determinism-sweep$' | diff - specs/041-light-service/oracle/sweep-list-base.txt
```

Expected:
- the oracle reports 1144 of 1144 identical;
- `-L architecture` passes with `tests/architecture/allowlist.txt` unchanged;
- the full run has the starting tree's pass set plus the new tests, with no reference re-captured;
- the sweep has the same entry list (1028) and is all green;
- the default determinism set has 172 tests (169 plus the three `LightService_ThreadIdentity_*`);
- every phase checkpoint also shows the CMake cache with `OPENRENDER_041_RED_TESTS` OFF and no registration of that phase still inside the guard.

Also run, after tasks.md Phase 6's refactor of `iterateLights` (the riskiest point for inertness): the oracle, `-L shading_parity`,
`-L light_globals`, `-L volume`, `-L arealight` and `-L closuremode`.

## 5. Linux (Ubuntu 24.04, GCC 13, `-Werror`), last phase

```bash
# from the worktree: sync the tracked files by checksum, no mtimes
git ls-files > build/041-files.txt
rsync -rlpc --files-from=build/041-files.txt ./ <linux-host>:~/Projects/Development/CLI/openrender-041/
# compare a SHA-256 over the tracked files on both machines, remove the branch's deleted files by hand, then on the host:
~/.claude/bin/cpujob 041-linux-build cmake --build build --config Release -j2
~/.claude/bin/cpujob 041-linux-full  ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j2 --output-on-failure
~/.claude/bin/cpujob 041-linux-sweep ctest --test-dir build -L '^determinism-sweep$' -j2
~/.claude/bin/cpujob 041-linux-oracle python3 -I specs/041-light-service/tools/oracle.py --check base --case A --jobs 2   # reads base-linux.json
```

Expected: the macOS results, the Linux baseline's failing set unchanged, and no GCC 13 `-Werror` failure.

## 6. Documents

```bash
~/.claude/bin/cpujob 041-docs ctest --test-dir build -R '^LightService_DocPaths$' --output-on-failure
```
