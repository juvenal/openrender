# Quickstart: validating spec 060

Every build and test goes through `~/.claude/bin/cpujob` (one machine-wide lock, `nice -n 19`, at most `-j4`; the determinism sweep at `-j2`).
Never run a test binary directly. Commands run from the worktree root
(`/Volumes/Projects/Development/CLI/openrender-worktrees/060-shadow-consistency`) with its own `build/`.

## Prerequisites

```bash
~/.claude/bin/cpujob 060-build cmake --build build --config Release -j4
```

For #148 (R12) a second, Debug, JIT-off tree:

```bash
~/.claude/bin/cpujob 060-dbg-cfg cmake -B build-debug -S . -DCMAKE_BUILD_TYPE=Debug -DOPENRENDER_ENABLE_JIT=OFF
~/.claude/bin/cpujob 060-dbg-build cmake --build build-debug -j4
```

## Scenarios

| # | Proves | Run | Expected |
|---|---|---|---|
| 1 | A receiver's traced shadow points at the light (US1, SC-001) | `ctest --test-dir build -L shadow276 -j4 --output-on-failure` | all 40 probes pass (the fix/276 set: raytrace and reyes, two formats; the raytrace `hits` variants and the zbuffer variants 060 adds are further tests under the same label): `surface_*` 1 toward the light and 0 away (point and solar, 0.5/1.5/10 units), `trans_*` and `solarlen_*` as carried over, `.rslo` and `.slo`, raytrace `cells` and `hits`, reyes |
| 1b | Mixed formats (FR-032, research R13b) | `ctest --test-dir build -R 'Shadow060_mix_' --output-on-failure` | a `.slo` light with a `.rslo` receiver and the reverse, point and distant light, occluder toward and away: the same pixels as the single-format cases |
| 1c | The power-of-two rule (Q1, approved) | `ctest --test-dir build -R 'Solar_PowerOfTwoBitIdentity' --output-on-failure` | both save paths bit-identical to the old vector over oblique axes and tiny to large bounds |
| 2 | The argument offset and the volume shader (FR-006, US1-4) | `ctest --test-dir build -R 'Shadow060_(offset|volume)' --output-on-failure` | the offset light's pixel equals the hand-computed value (origin moved, far end fixed); the volume probe traces toward the light |
| 3 | The solar cone (#274, SC-002) | `ctest --test-dir build -R 'Shadow060_solarcone' --output-on-failure` | `solar(D, 0)` gives 0 and `solar(D, PI)` gives 1 on a receiver perpendicular to `D`; both formats agree |
| 4 | Parameters and forms (US3, SC-003) | `ctest --test-dir build -R 'Shadow060_params' --output-on-failure` | no `Unknown parameter`; traced `"bias"` 0 and 100 give the same pixel, `Attribute "trace" "bias"` changes it; the four-point map and traced forms give the hand-computed pixels |
| 5 | Deprecations (US4, SC-004) | `ctest --test-dir build -R 'Shadow060_deprecated' --output-on-failure` | one warning per spelling per shader on stderr; the image equals the new spellings' |
| 6 | The compiler warning (FR-020, FR-021) | `ctest --test-dir build -R 'Compiler_ShadowOutsideIlluminance' --output-on-failure` | one warning with file and line outside `illuminance`; none inside, none in a light, none through a function called only inside; exit 0; bytes equal to a compile without the check |
| 7 | No new warning elsewhere (M9) | `ctest --test-dir build -R 'Compiler_NoNewShadowWarnings'` | `oshader` over every shipped and test shader prints the new warning for exactly the two #236 shaders, the named exceptions (Q2), once per call site: two each, four in all |
| 8 | Static frames (US5, SC-005) | `ctest --test-dir build -L cellshading -R 'ShadingTime_' --output-on-failure` | a `shadow()`/`environment()`/`transmission()`/`visibility()` caller in a still open-shutter frame: 1 stratum; an explicit `time` reader or a moving object: 17; both formats |
| 9 | Maps (US6, SC-007) | `ctest --test-dir build -R 'Shadow060_(makeshadow|samename)' --output-on-failure` | `MakeShadow` on the #256 and #265 reproductions: no error, a map written, #256's equal to the map baked from a strip copy of the same depth file (Q4); one name used by `texture()` and `shadow()` in both orders: each its own kind |
| 10 | The decision-7 probes (US7, SC-008) | `ctest --test-dir build -R 'ShadingParity_JitPL_envshadow_|ClosureMode_Gate_' --output-on-failure` | the traced shadow channel engages (`cl_gate_probe` is redefined at the end of Phase 3, `jit_pl_envshadow_probe` in Phase 9); the mutation run (traced call forced to 0, local patch never staged) makes them fail |
| 11 | #148 (FR-029) | `ctest --test-dir build-debug -R 'ShadingContract_Situations|ShadingContract_NestedTransmission|ShadingContract_NestedShadow' --output-on-failure` | no abort; the outer call's remaining hits are shadow hits |
| 12 | Pinned bytes (SC-004) | `ctest --test-dir build -R 'Shaders_BytesUnchanged|ShaderCompilerImmutability|Compiler_Bytes137|Sloinfo_Output137'` | pass; the only re-captured lines are `jit_pl_envshadow_probe`'s; the 137-shader set is unchanged (the new test shaders are suite-local, Q5) |
| 13 | Volume and determinism (SC-006) | `ctest --test-dir build -L volume -j4` then `ctest --test-dir build -L '^determinism-sweep$' -j2` | pass; the sweep has 915 + the new entries |
| 13b | The depth gate (#288, research R17) | `ctest --test-dir build -L probe_depth --output-on-failure` | the 8 `ProbeDepth_*` tests pass unchanged; a traced `shadow()` at `maxdepth` answers 0 |
| 14 | Architecture (FR-033) | `ctest --test-dir build -L architecture -j4` | pass, allowlist unchanged |
| 15 | Everyday run (SC-009) | `ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4` | the starting tree's known failures only, by name; repeated on Linux (Ubuntu 24.04, GCC 13, `-Werror`, `-j2`) |

Each of 1 to 15 is wrapped as `~/.claude/bin/cpujob 060-<scenario> ctest ...`.

## The image-change review (SC-006, FR-011, FR-025)

1. On the starting tree (this branch: master `13f58c75` with #288 and #291, before any 060 source change), run spec 054's oracle over its 925 scenes and keep its records
   (`specs/054-shading-rate-all-hiders/tools/oracle.py`; the records go under `specs/060-shadow-consistency/oracle/`, the `before` record).
2. After each implementation phase, run it again and diff. Every scene that differs is listed in `validation.md` with its cause
   (decision 1, 2, 3, 6, #274, #104) and its measured difference (8 x 8 block metric and pixel count).
3. A reference is re-captured only after the maintainer approves that scene by name. No threshold is widened, no test disabled.
4. Expected list (research): the spec 026 trace replay's `replay_shadow` shape 2 (M5, re-recorded twice: the far end and origin, then the ignored `"bias"`); the `envshadow` parity cases; nothing else known.
5. Page images: render the scenes of the four site images (`raytraced-shadow-opaque`, `raytraced-shadow-opacity`, `soft-shadow-1-sample`, `soft-shadow-64-samples`) on the starting tree and on the final tree and compare SHA-256 (`specs/060-shadow-consistency/tools/page-images-{before,after}.sha256`). They pass `Ps`, so FR-006 may leave them unchanged; a moved image is reported to the docs session, which re-renders it (this spec re-renders none).
