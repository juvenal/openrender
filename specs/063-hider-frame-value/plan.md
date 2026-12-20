# Implementation Plan: The Hider Frame Value (DB-011, part 1)

**Branch**: `063-hider-frame-value` | **Date**: 2026-12-20 | **Spec**: [spec.md](spec.md)

**Input**: `specs/063-hider-frame-value/spec.md` (GitHub #344). Source read at `f35d5193` (the two commits after it hold only the
spec). No build, test or render was run for this plan. A statement that only a run can settle is a baseline task (`B-n`) of
Phase 1, listed in [contracts/tests.md](contracts/tests.md).

## Summary

The hiders read 425 of their 503 `CRenderer` references from per-frame values and no longer from the renderer core:

- A new Hiders-owned aggregate, `CHiderFrameValue` (`src/ri/hiders/hiderFrameValue.{h,cpp}`), holds 38 members. The renderer core
  fills it in `beginFrame()`, after `beginDisplays()` and before the first hider is built, and again for three late members (the
  world bound and the light list) at the start of `renderFrame()`. It is cleared in `endFrame()`, next to `endFrameParams()`, after
  the last hider is destroyed.
- Seven members that `FrameParams` already holds are read from `FrameParams`.
- Every read is substituted at its site, with the same expression. No arithmetic moves.

The result is 93 fewer allowlist lines (142 to 49) and a Hiders metric of 78 references and 23 members (503 and 68 today). No image,
file or hash changes. The 49 lines that stay are spec 064's
([contracts/allowlist-and-handoff.md](contracts/allowlist-and-handoff.md)).

## Technical Context

**Language/Version**: C++20, CMake 3.19 or newer, `-Werror`; Clang on macOS, GCC 13 on Linux (Ubuntu 24.04)

**Primary Dependencies**: none new

**Storage**: N/A, memory only. The oracle records of the spec are files under `specs/063-hider-frame-value/oracle/`

**Testing**: ctest. New label `hider_frame` (`HiderFrame_Default`, `HiderFrame_EqualsCore`, `HiderFrame_Lifetime`) and two
`architecture` tests (`HiderFrame_MovedNames`, `HiderFrame_MovedNames_Fixture`)

**Target Platform**: macOS and Linux

**Project Type**: C++ renderer with libraries and command-line tools

**Performance Goals**: none to gain. A read costs no more than the static read it replaces (SC-006, Q6)

**Constraints**: byte identity on both platforms at any thread count and under `-P:N` (FR-013); no new allowlist line; no interface
version step; two approved references change: one line and one hash (FR-009, M-1)

**Scale/Scope**: 425 references in 13 files under `src/ri/hiders/`; one new header and source there, one field in `hiderAbi.hpp`, two
files with comment changes only; `precomp.cpp`; three files in `src/ri/render`

No item is marked NEEDS CLARIFICATION. The four questions at the end of [research.md](research.md) were answered on 2026-12-20
with the recommendations the plan is written for. In Phase 6 the one-line diff of the generated header is shown to the maintainer before the commit.

## Constitution Check

*Checked against constitution 1.6.0 before Phase 0 and again after Phase 1: passes both times.*

**Principle VII, Documentation and Site Management**:

- [x] No test, build step or developer document added or changed by this work depends on, or points at, a page of the documentation
      site; checks on documentation read the developer documents

**Principle VIII, Domain Separation and Modular Boundaries**:

- [x] Domains touched are named: Hiders (the value and its readers), the renderer core (the composition root, which fills and
      installs it). Graphics State is read only: `FrameParams` and `options.h` do not change
- [x] No new cross-domain dependency outside the allowed-dependency table. New includes: `hiderFrameValue.h` to `state/options.h` and
      `common/` (Hiders to Graphics State and Infra, allowed); `rendererFrame.cpp` to `hiderFrameValue.h` (the core to a domain,
      allowed)
- [x] The one interface change, a pointer in the internal `SHiderFrame`, and the new header are specified in
      [contracts/hider-frame-value.md](contracts/hider-frame-value.md)
- [x] No hider-specific special case for a primitive or an effect: one value serves the five hiders
- [x] The slot is written only by the renderer core, on the main thread, and is read-only to the hiders, the same pattern as `frameParams()` and
  `geometryFrame()`; a scan checks that no other file writes it (FR-014 d)
- [x] No plug-in interface changes (hider ABI 2.0.0, services 2.10.0, integrator interface 2.1.0 stay)
- [x] DB-011 is reduced and not extended: 142 to 49 lines. It stays Open for spec 064

Other principles: every new test has red evidence before its code lands and the test list is shown to the maintainer (III);
substitution only, with byte identity as the proof (I, II).

## Design decisions

Reasons, evidence and alternatives are in [research.md](research.md).

| # | Decision |
|---|---|
| R1 | The slot is one object, filled by copy. The accessor returns a reference to it, so it is never null and a read is one plain load |
| R2 | 38 members in the new value (35 early, 3 late), 7 in `FrameParams` |
| R3 | First install after `beginFrameParams()`; second after the emitter resolve in `renderFrame()`; uninstall next to `endFrameParams()` |
| R4 | With nothing installed every member is zero, null or the first enumerator |
| R5 | The photon hider reads the live light list, `allLights`, through the value. `LightFrame` is a different set |
| R6 | The value's members are read in place. For `FrameParams` members, `fp` is bound once per function; the two inline helpers called per vertex or per sample take it as a parameter |
| R7 | `precomp.cpp:398` and the header change together; the raw reference is replaced by itself and its diff must be one line. A hash fixture of spec 042 pins the header too: M-1 |
| R8 | Constructors keep their signatures and read the accessor; the `SHiderFrame` pointer serves `create` functions |
| R9 | The scan reads whole files, comments included; 7 comments that name a moved member are updated |
| R10 | The metrics baseline is set to archcheck's figure in each phase that lowers it |

## Project Structure

### Documentation (this feature)

```text
specs/063-hider-frame-value/
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── hider-frame-value.md       # the header, the installs, the read rules
│   ├── allowlist-and-handoff.md   # deletions per phase, what spec 064 inherits
│   └── tests.md                   # new tests, baseline tasks, the oracle's cases
├── oracle/                        # base records (Phase 1)
├── tools/                         # this spec's copy of the oracle, the measurement scenes (Phase 1)
└── tasks.md                       # the next stage
```

### Source Code (repository root)

```text
src/ri/hiders/
├── hiderFrameValue.h, .cpp        # NEW: the value, the slot, the accessor, the installs
├── hiderAbi.hpp                   # SHiderFrame: one pointer appended
├── trace.cpp, photon.cpp, compositor.cpp
├── raytracer.cpp
├── reyes.h, reyes.cpp, zbuffer.cpp, zbufferQuad.h, zbufferPoint.h
├── stochastic.cpp, stochasticQuad.h, stochasticPoint.h
├── stochasticPrimitives.h         # generated: regenerated, never edited by hand
└── compositor.h, pixelFilter.h    # comments only
src/precomp/precomp.cpp            # line 398, the generated switch
src/ri/render/
├── rendererFrame.h, .cpp          # the three functions that fill, complete and clear the value
└── renderer.cpp                   # their three call sites and the SHiderFrame initialiser
src/ri/CMakeLists.txt              # hiderFrameValue.cpp in ri_sources

tests/unit/hider_frame/            # NEW: the three label tests
tests/architecture/                # the scan and its fixture, allowlist.txt, metrics-baseline.txt
tests/precomp/reference/stochasticPrimitives.raw.h   # the one approved line
tests/direct/fixtures/stochasticPrimitives.sha256    # approved (M-1)
DEVNOTES_DETAILS/HIDER_FRAME.md    # NEW: the note of FR-015
```

**Structure Decision**: the value sits beside its readers, as `CGeometryFrame` does in Geometry.

**`libRIBVector` compiles the new source too.** `hiders/compositor.cpp` is in `ri_sources` and not in the
`list(REMOVE_ITEM ribVector_sources ...)` of `src/ri/CMakeLists.txt`, and its `clipMax` reads move. So `hiderFrameValue.cpp` goes into
`ri_sources` and is not removed from the vector library; otherwise `libRIBVector` has an undefined reference. The file is Hiders' and
not Core's, so `ribvector-core-residual.txt` and `domain-map.txt` do not change.

Not edited: `renderer.h`, `rendererDisplay.cpp`, `rendererStatics.cpp`, `hiderAbi.h`, and any existing test source.

## Phases

Each phase is one commit. It builds and passes alone, leaves every image identical, and is validated by CI on macOS and Linux before
the next starts. The figures are the plan's count, made with a copy of archcheck's counter; Phase 1 replaces them with archcheck's.

| Phase | Content | Metric after | Allowlist after |
|---|---|---|---|
| 1 | Baselines. No source edit: B-1 to B-9 | 503 | 142 |
| 2 | The value, the two installs, the uninstall, the `SHiderFrame` pointer, the three `hider_frame` tests. No reader moves | 503 | 142 |
| 3 | `trace.cpp`, `photon.cpp`, `compositor.cpp` (its `clipMax`) | 479 | 128 |
| 4 | `raytracer.cpp` | 423 | 111 |
| 5 | `reyes.h`, `reyes.cpp`, `zbuffer.cpp`, `zbufferQuad.h`, `zbufferPoint.h` | 224 | 71 |
| 6 | `stochastic.cpp`, `stochasticQuad.h`, `stochasticPoint.h`, `precomp.cpp`, the regenerated header, the one reference line, the hash fixture (M-1) | 78 | 49 |
| 7 | The scan and its fixture, DB-011, the allowlist header, the baseline's comment, `HIDER_FRAME.md`, `DEVNOTES.md`, `CLAUDE.md`, the hand-off table, the timing gate | 78 | 49 |
| Converge | The tests of `nightly-only.txt`, the determinism sweep, the byte oracle, on macOS and Linux | | |

Phase 5 also edits five call sites in `stochastic.cpp` and `stochasticQuad.h`, because two inline functions of `reyes.h` that they call get a
new parameter. In Phase 6 the `depthFilter` line goes last, with the regenerated header, so 49 and 78 hold at the end of the phase.

Why this order:

- The tests of Phase 2 prove the value before anything reads it, so a wrong byte in Phases 3 to 6 is a substitution error and not a
  wrong value.
- `trace.cpp` and `photon.cpp` read the late members and the destructor-time member, so the lifetime is exercised first and on few
  references.
- `reyes.h` is compiled into `reyes.cpp`, `zbuffer.cpp` and `stochastic.cpp`. Moving it in Phase 5 makes no `stochastic.cpp` line
  stale: that file still reads each of those members itself until Phase 6.
- `zbufferQuad.h` and `zbufferPoint.h` are included only by `zbuffer.cpp`, and the `stochastic*` headers only by `stochastic.cpp`, so
  each object's lines go in one phase.

Before each phase report (project rules): the build, the phase's labels with red and green evidence, and `-L architecture`, on macOS.
Phases 3 to 6 also run this spec's oracle on macOS over the scenes of the hider they touch, against the Phase 1 record, and Phases 5
and 6 run `CellShade_ReyesByteIdentical`. That test is in `tests/ci/nightly-only.txt`, so the gate does not run it. This is an early
warning; the complete runs on both platforms stay at converge.

The gate itself holds byte-exact tests that catch a last-bit change on Linux in the phase that makes it: the hashes of
`cellshading`, the `gi_split` and `gi_determinism` references and `Motion_Replay_*`.

## Risks

| Risk | Guard |
|---|---|
| A changed expression moves the last bit, perhaps only under GCC, which contracts multiply and add across statements | Substitution only (R6); the gate's byte-exact tests in each phase; the oracle on both platforms |
| A core writer changes a static after the install and the copy goes stale | The source shows none (research R3); `HiderFrame_EqualsCore` compares again in the rendering loop and in the hider's destructor |
| A hot loop gets slower | No branch and no extra load for the value's members; `fp` bound outside the loops; the timing gate of Q6, run alone on an idle machine |
| An allowlist line goes stale on one platform only | B-1 runs archcheck on both platforms; every phase's gate runs `-L architecture` on both |
| `precomp` changes more than the one line | B-2 shows the unmodified tool reproduces the reference; the diff is shown before the file is staged |
| Removing `renderer.h` from `trace.cpp` uncovers a name that came only through it | The header brings in `common/`, `options.h` and `shader.h`, all allowed for Hiders (`renderer.h:30-38`), and nothing else of the core. Phase 3 starts by listing what `trace.cpp` uses and including it directly. If a core declaration turns up, the include stays, the target is 50 lines, and it is reported |
| The photon comparison is equal only because no scene can tell the two light sets apart | B-3 uses two constructed scenes that can (research R5) |
| A fix on master changes an image while the spec is open (#279, #367) | Master is merged in and the base record is taken again from the merged master, never from the branch |
| Conflicts with spec 067 in `renderer.cpp` | 063 adds three calls and one initialiser there; whichever merges second merges master first |

## Complexity Tracking

No violation to justify.
