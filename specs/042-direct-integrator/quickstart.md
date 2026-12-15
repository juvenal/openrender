# Quickstart: validating the direct integrator (spec 042)

A run guide, not an implementation. Every build and test goes through `~/.claude/bin/cpujob` (one job machine-wide, `nice 19`, `-j4` at most,
`-j2` for the sweep), in the worktree `/Volumes/Projects/Development/CLI/openrender-worktrees/042-direct-integrator`, never the main checkout.

## Prerequisites

```bash
cd /Volumes/Projects/Development/CLI/openrender-worktrees/042-direct-integrator
cmake -B build -S .                                       # vcpkg from VCPKG_ROOT / VCPKG_INSTALLED_DIR
~/.claude/bin/cpujob 042-build cmake --build build --config Release -j4
```

For the oracle, the baseline is recorded on the unmodified post-merge HEAD of the branch (the coordinator merges master before implement, so neither `3a332e31` nor the specify-stage HEAD is the starting tree): `oracle.py --record base` runs on that tree before any `src/` or `tests/` edit and `--check base` later runs on the same worktree, as specs 041 and 052 did. No scratch worktree is built. Linux uses its own tree `/home/juvenal/Projects/Development/CLI/openrender-042`, created by the sync tool; `df -k /home` must show 2 GB or more free before every sync and build, and the other trees of that host are never touched.

## 1. A `Bxdf` lit by a point light (US1, SC-001)

```
Integrator "direct" "int lightsamples" [1]
Hider "raytrace"                      # then "hidden" (reyes) and "zbuffer"
WorldBegin
  LightSource "pointlight" 1 "intensity" [10] "from" [0 2 0]
  Bxdf "diffuse" "Kd" [0.8]
  Polygon "P" [-5 0 -5  5 0 -5  5 0 5  -5 0 5]
WorldEnd
```

Expected (a float `Display`): the pixel under the light equals `0.8 * 10 / 4 = 2.0` (the RSL convention, FR-012) to float rounding, on each hider; with
`Surface "matte" "Kd" [0.8] "Ka" [0]` in place of the `Bxdf` the image is the same (`Direct_DiffuseVsMatte_*`).

## 2. Soft shadows from a bound light (US1 AS2)

The 057 quad-light probe scene with `Integrator "direct"`, an occluder carrying `Attribute "visibility" "int transmission" [1]`: the
irradiance equals 057's closed form within the recorded tolerance; the occluder casts a soft shadow; without the attribute it casts none.

## 3. `Surface`-only scenes are unchanged (US3, SC-003)

Any existing scene with `Integrator "direct"` added renders byte-identically to the same scene without it, on reyes, zbuffer and raytrace
(`Fallback_Emission_ByteIdentical_*`). With `Option "shade" "string surfacefallback" ["error"]`: one error naming each shader, `orender` exits
-1, the objects render with the default surface.

## 4. `classic` is untouched (US4, SC-004)

```bash
rm -f build/042-oracle-check.resume
~/.claude/bin/cpujob 042-oracle python3 -I specs/042-direct-integrator/tools/oracle.py --check base --case A --jobs 2 --resume build/042-oracle-check.resume   # against oracle/base-macos.json, recorded by --record base on the starting tree
~/.claude/bin/cpujob 042-everyday ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure
~/.claude/bin/cpujob 042-det ctest --test-dir build -L '^determinism$' -j2 --output-on-failure
~/.claude/bin/cpujob 042-arch ctest --test-dir build -L architecture -j4 --output-on-failure
```

Expected: the oracle reports no differing output; the everyday and determinism runs equal the starting tree's; `-L architecture` passes with
`tests/architecture/allowlist.txt` unchanged.

## 5. The spec's own suites

```bash
~/.claude/bin/cpujob 042-direct ctest --test-dir build -L '^direct$' -j4 --output-on-failure        # everything of the spec (anchor every -L: `-L direct` also selects the parts and `direct-cost`)
~/.claude/bin/cpujob 042-matrix ctest --test-dir build -L '^direct_matrix$' -j4 --output-on-failure # 16 cells + extension rows (SC-002)
~/.claude/bin/cpujob 042-parity ctest --test-dir build -L '^direct_parity$' -j4 --output-on-failure # SC-005, SC-006
~/.claude/bin/cpujob 042-mis ctest --test-dir build -L '^direct_mis$' -j4 --output-on-failure       # SC-008
~/.claude/bin/cpujob 042-sweep ctest --test-dir build -L '^determinism-sweep$' -j2                  # SC-007 (1064 entries)
# the cost run exists only in a tree configured with -DOPENRENDER_042_COST_TESTS=ON (default OFF), one job at a time:
~/.claude/bin/cpujob 042-cost ctest --test-dir build -L '^direct-cost$' -j1                         # SC-010, recorded figures only
```

## 6. The photon cell (US2 AS2)

`Hider "photon"` with `Integrator "direct"`: one `CODE_LIMIT` error naming the missing capabilities, no output file, exit -1.

## 7. Linux

The same commands over ssh in the per-spec Linux tree (Ubuntu 24.04, GCC 13, `-Werror`) at `-j2`; the oracle and the everyday run must match
that platform's starting tree.
