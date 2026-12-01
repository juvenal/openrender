# Quickstart: validating spec 059

Every build, test and render goes through `~/.claude/bin/cpujob <label> ...` at `-j4` or less (`-j2` for the determinism sweep), from
the worktree `/Volumes/Projects/Development/CLI/openrender-worktrees/059-light-globals-in-blocks`, with the shared vcpkg environment
(`VCPKG_ROOT`, `VCPKG_INSTALLED_DIR`) of CLAUDE.md. Never run a test binary directly.

## 0. Before the first change: keep the starting tree's outputs

The starting tree is the merged branch tip `eab9a00b` (master `1e4c5b47` with spec 035 and the #234 fix, plus the 059 artifacts). `build/` (gitignored) may predate the merge: its first rebuild (`~/.claude/bin/cpujob s059-build0 cmake --build build --config Release -j4`, tasks T005) is the starting tree's build, since no 059 production file has changed yet. Then, before the first source edit:

```bash
mkdir -p build/start-tree && cp build/shaders/*.slo build/shaders/*.rslo build/start-tree/    # the starting tree's compiled shipped shaders (SC-009)
~/.claude/bin/cpujob s059-baseline ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure
```

Record the failing set of that run (the starting tree's) in `validation.md`; the spec's runs are compared with it, not with "all green".
`build/start-tree/` is inside the gitignored `build/`, and a rebuild does not touch it. Copy the images and data files that baseline run
writes (the output directories under `build/tests/`) to `build/start-tree/outputs/` as well: step 5 compares bytes against them.

## 1. Compiler checks (US2, FR-001 to FR-006, FR-023)

```bash
~/.claude/bin/cpujob s059-build cmake --build build --config Release -j4
~/.claude/bin/cpujob s059-lib ctest --test-dir build -L libshader -j4 --output-on-failure
```

Expected: the new `LibShader_LightGlobals*` tests pass (five refusals with one error each naming construct and type; the uncalled-header
fixture's bytes equal its control's; the displacement calling a header function that reads `L` is refused, directly and through
`extern`; the volume `illuminance` compiles to `.rslo` and `.slo`; the `loc_illum_*.slh`/`standard.slh` users compile; a displacement
calling `diffuse(N)` gets one error at the call's line; an uncalled header function calling `diffuse` changes no byte; one fixture per
corrected builtin mask behaves as research R13 says). The inventory (FR-006, FR-023): every `.sl` under `shaders/`, `tests/`, `src/` and
`examples/` (the 332 that compile on the merged tree; the `src/libshader/tests/fixtures/light_globals/` refusal fixtures are skipped) compiles with the new checks and the confirmed masks (the `tests/plugins/shadeop/probe*.sl` shaders with their DSO path); any
refusal stops the work and is reported (expected: none, research M6 and R13).

## 2. IR passes and emitter (US6, FR-014 to FR-016, FR-022, FR-024)

`ctest -L libshader` as above: `LibShader_LightLoopPasses*` (ConstFold across `illuminance`/`illuminate` and `gather`, the `lightsource()` destination
kept after the call, the balanced `else` depth (a value assigned after an `if`/`else`/`endif` folds across a later boundary: the case that is red on the starting compiler; the cases where a branch writes it never fold), the LICM `lightsource` reader, the CSE invalidation) and `LibShader_IlluminationOperands` (the unresolvable `illuminance`, and 2 and 7 operands) pass. Then:

```bash
~/.claude/bin/cpujob s059-bytes ctest --test-dir build -R 'Shaders_BytesUnchanged|ShaderCompilerImmutability' --output-on-failure
```

Expected: `brushedmetal` and `cel` move (both formats; FR-022, SC-011), nothing outside the bounds of research M5 moves for the rules that have a bound, and the shaders the `else` rule folds further (FR-025, SC-014: **no bound is assumed; measured** by the inventory and by this test) move too. Each moved
shader is explained in `validation.md` (the folds it no longer makes) before its references are re-captured: `tests/shaders/references/<name>.rslo`
and its `.rslo`/`.slo` lines in `src/libshader/tests/reference/{macos,linux}/shaders.sha256` (`check_shaders_bytes.cmake` with
`-DRECAPTURE=ON`, on each platform). Then `-L shading_contract` stays green; a failing contract check that reads a refused destination is a
runtime finding to report, never a re-capture.

## 3. Runtime (US1, US3, US4, US5)

```bash
~/.claude/bin/cpujob s059-rt ctest --test-dir build -L light_globals -j4 --output-on-failure
~/.claude/bin/cpujob s059-rt2 ctest --test-dir build -L 'shadow236|volume|shading_parity' -j4 --output-on-failure
~/.claude/bin/cpujob s059-al ctest --test-dir build -L arealight -j4 --output-on-failure
```

Expected (each pixel hand-computed, tolerance 1e-6, three hiders, both formats and the mixed-format pair):

- per-light `Ol`: the light that sets `Ol = (0.25, 0.5, 0.75)` shows it on its pass, the one that sets nothing shows 1, no leak between
  them; an ambient and an area-bound light show 1;
- the atmosphere reads 0 for `L`, `Cl`, `Ol` outside its `illuminance`, with and without the surface's lights;
- a volume `illuminance(P)` as Interior (traced) and as Atmosphere gives the closed-form value of the spawning surface's lights;
- `illuminance("a", P, N, PI/2)` gives the `a` light alone, `"-a"` the others, in both formats.

## 4. Old `.slo` (SC-009)

Put `build/start-tree/` first on `SHADERS` and render the `lightsource`/`__nondiffuse` parity scenes and the `Shadow236_*` scenes; their
probe pixels equal the run with the rebuilt shaders. (A `.slo` compiled before the spec calls the same `op_*` entries.)

## 5. Unchanged images and thread identity (FR-018, FR-019, SC-004, SC-005)

```bash
~/.claude/bin/cpujob s059-full ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure
~/.claude/bin/cpujob s059-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure
~/.claude/bin/cpujob s059-arch ctest --test-dir build -L architecture --output-on-failure
```

Expected: the failing set equals step 0's; every image and data file of the everyday run is byte-identical to the starting tree's (compare
the written outputs, not only the test verdicts); the sweep matches entry by entry, plus the new spec 059 entries; `-L architecture`
unchanged (no new include or link edge). Long runs go in the background with a log; the sweep takes about 13 minutes on macOS.

## 6. Linux (SC-010)

The same build and the everyday run on Ubuntu 24.04 with GCC 13 and `-Werror`, through a remote `cpujob -j2`, in a per-spec tree;
the starting tree's failing set unchanged.
