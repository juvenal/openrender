# Implementation Plan: The Hider Host Interface (DB-011, part 2)

**Branch**: `064-hider-host-interface` | **Date**: 2026-12-29 | **Spec**: [spec.md](spec.md)

**Input**: `specs/064-hider-host-interface/spec.md` (GitHub #345). Source read at `fb1dc405`. No build, test or render was run for this plan. A statement that only a
run can settle is a baseline task (`B-n`) of Phase 1, listed in [contracts/tests.md](contracts/tests.md).

## Summary

The hiders still read 78 `CRenderer` references (23 members, 49 allowlist lines) for six things: the work they are given (F), the bucket commit (F) and the
`-P:N` send (G), the film's channel layout (D), the pixel filter (E), the deep-shadow output (H), and two writes of `raytracingFlags` (W). After this spec they
read none:

- A **Hiders-owned host**, `IHiderHost` (`src/ri/hiders/hiderHost.h`), answers `nextWork`, takes `commitBucket` (the commit and, with a client, the channel send), and takes the
  ray-flags statement `requirePrimaryVisibleRays`. It is read through a never-null accessor `hiderHost()`, installed by the core in `beginFrame()` next
  to spec 063's value. The film is a separate non-virtual accessor, `hiderFilm()`, because its readers are per-sample ([contracts/hider-host.md](contracts/hider-host.md)).
- **`OrTransportFilm` (spec 042) gains the film description**: `OrFilmLayout`, `OrFilmFilter` and `OrFilmDeepOutput`, three pointers after `writeSamples`, integrator
  interface **2.2.0**, additive. Layout and filter are filled in every film; the deep-output writer only in the film the hiders read (Q6)
  ([contracts/film-table.md](contracts/film-table.md)). The core builds the description once per frame in one place and fills `OrIntegratorFrame`'s layout from it.
- The deep-shadow tile is **begin, buffer, end**: `beginTile` takes the lock and returns the position, the hider computes into a buffer, `endTile` writes, records the index
  entry and releases the lock. Bytes and tile order are as today at `-t:4` (Q4).
- Two by-value fixes (`dataLoad.cpp`, `photonMap.h`) and the film layout leaving `compositor.cpp` take away every reason `rendererStatics.cpp` is in the residual list that
  is 064's; the row leaves when GitHub #289 item 1 has removed the three it still serves ([research.md](research.md) R10).
- The result: 49 fewer allowlist lines (to 0), Hiders metric 0 and 0, DB-011 Resolved. No image, file or hash changes. The 23 statics stay defined in `CRenderer`
  (FR-016).

## Technical Context

**Language/Version**: C++20 and C17 (`film.h` is strict C17), CMake 3.19 or newer, `-Werror`; Clang on macOS, GCC 13 on Linux (Ubuntu 24.04)

**Primary Dependencies**: none new

**Storage**: N/A, memory only. The oracle records and the fixtures of the spec are files (`specs/064-hider-host-interface/oracle/`, `tests/hider_host/fixtures/`)

**Testing**: ctest. New labels `hider_host` and `hider_film`; architecture additions `HiderHost_MovedNames` (+ fixture) and `HiderHost_SlotWriters` (+ fixture); the
byte oracle (`tools/oracle.py`, shared) and a timing gate copied from spec 063

**Target Platform**: macOS and Linux

**Project Type**: C++ renderer with libraries and command-line tools

**Performance Goals**: none to gain. The raster hot path is no slower than the starting tree's own run-to-run spread (SC-006; per phase, not only at the end)

**Constraints**: byte identity at `-t:1`, `-t:4` and `-P:2` on both platforms (FR-001); each per-sample, per-fragment, per-pixel and per-vertex expression keeps its shape
(gotchas 26 and 58); no indirect call inside a loop that had none (FR-014); no new allowlist line; no `src/libshader` edit; the hider table stays 2.0.0 and internal

**Scale/Scope**: 78 references in 7 files under `src/ri/hiders/`; new: `hiderHost.{h,cpp}` (Hiders), `rendererHost.{h,cpp}` and `rendererFilm.{h,cpp}` (core); edits to
`film.h`, `integratorAbi.h`, eight core files, `photonMap.h`, `dataLoad.cpp`; five tests that pin 2.1.0, three work-unit doubles and two data viewer tests edited with the
maintainer's approval of each edit; the five `OrTransportFilm` aggregate-initialiser test sites (`tests/direct/{transportDoubles.h,directHarness.h,test_estimator.cpp,test_table_checks.cpp,direct_layout_c17.c}`) are edited the same way (`-Wextra -Werror` rejects a short initialiser)

**Open questions**: none marked NEEDS CLARIFICATION. Two small ones of this plan (Q7, Q8) were approved as recommended on 2026-12-29 and are at the end of [research.md](research.md); the plan is
written for them.

## Constitution Check

*Checked against constitution 1.6.0 before Phase 0 and again after Phase 1: passes both times.*

**Principle VII, Documentation and Site Management**:

- [x] No test, build step or developer document added or changed by this work depends on, or points at, a page of the documentation site; `HiderHost_DocPaths` reads
      `HIDER_HOST.md`, the headers and the contracts

**Principle VIII, Domain Separation and Modular Boundaries**:

- [x] Domains touched are named: **Hiders** (the host's header, the seven files that stop naming `CRenderer`), **Transport** (`film.h`, `integratorAbi.h`: the film table gains
      members, interface 2.2.0), **the renderer core** (the composition root: implements and installs the host, builds the film, keeps the statics). Graphics State is read
      only (`COptions::FILTER_MODE_*` named by value); Texturing's `CPhotonStore` signature is unchanged (`CPhotonMap`, a core class, changes)
- [x] No new cross-domain dependency outside the table. New edges: `hiderHost.h` to `transport/film.h` (Hiders to Transport: allowed; `hiderAbi.h` has it), the core's
      `rendererHost.cpp` and `rendererFilm.cpp` to `hiderHost.h` (core to a domain: allowed), `visibilitySamples.cpp` and `cellShading.cpp` to `hiderHost.h` (same domain).
      Edges **removed**: six `renderer.h` includes and 43 link edges (DB-011 to Resolved). No domain depends on the core after this spec
- [x] Every added or altered cross-domain interface is specified: [contracts/hider-host.md](contracts/hider-host.md), [contracts/film-table.md](contracts/film-table.md),
      [data-model.md](data-model.md)
- [x] No hider-specific special case for a primitive or an effect: one host, one film description, the four hiders use the same calls (the work kinds are the dispatchers'
      two shapes, as today)
- [x] Plug-in interfaces: the integrator interface takes a MINOR step (2.2.0, additive, with the history row and the documents); the hider table stays 2.0.0 (internal until 051),
      services 2.10.0, light ABI 1.1.0, display 2.0.0 and the other families are not touched
- [x] Registered violations: DB-011 is **reduced to nothing and Resolved**, none extended; DB-023 (hiders compiled with the core) is untouched and is spec 065's
- [x] The slot is written only by the core on the main thread (`beginHiderHost`/`endHiderHost`) and by a named test seam; read-only to the hiders; a scan checks the writers

Other principles: every new test has red evidence before its code lands and the test list is shown to the maintainer (III); substitution only, with byte identity as the
proof (I, II); no new dependency (V); macOS and Linux (VI).

## Design decisions

Reasons, evidence and alternatives are in [research.md](research.md): R1 the host is an abstract class with an accessor; R2 the work unit; R3 the commit and the send are one host
call; R4 the ray-flags statement; R5 three sub-structs behind pointers in `OrTransportFilm`; R6 the filter and where the hot path binds; R7 the deep-shadow tile (begin, buffer,
end); R8 one core builder of the film; R9 install point, order and lifetime; R10 the `rendererStatics.cpp` row; R11 the test seam and the double; R12 "no core at run time" and
"no CRenderer symbol"; R13 the scan; R14 the includes the removal reveals; R15 what is shared with specs 045 and 073.

## Project Structure

### Documentation (this feature)

```text
specs/064-hider-host-interface/
├── spec.md
├── plan.md                              # this file
├── research.md                          # Phase 0: R1 to R15, Q7 and Q8
├── data-model.md                        # Phase 1
├── quickstart.md                        # Phase 1
├── contracts/
│   ├── hider-host.md                    # IHiderHost, the work unit, the commit, the rules
│   ├── film-table.md                    # OrTransportFilm 2.2.0, the three sub-structs, the version
│   ├── tests.md                         # baselines, scenes, new and edited tests, the timing gate, mutation evidence
│   └── allowlist-and-handoff.md         # deletions per phase, the residual list, the files shared with 045 and 073
├── checklists/requirements.md
├── oracle/                              # records (Phase 1 and the end of converge)
├── tools/                               # gen_scenes.py, scenes-{t4,p2,slow}.txt, timing.py
└── tasks.md                             # NOT created by this stage
```

### Source code (repository root)

```text
src/ri/hiders/hiderHost.{h,cpp}          NEW   IHiderHost, SHiderWorkUnit, SHiderBucketCommit, hiderHost(), hiderFilm() (the two slots), NullHiderHost, the test seam;
                                               compiled into libRIBVector too (the compositor reads the film there): no CRenderer, no render/ include
src/ri/hiders/{reyes,raytracer,photon,zbuffer,stochastic,compositor,occlusion}.cpp, reyes.h, pixelFilter.h, visibilitySamples.cpp, cellShading.cpp   EDIT
src/ri/transport/film.h, integratorAbi.h  EDIT  OrFilmLayout/OrFilmFilter/OrFilmDeepOutput, 2.2.0
src/ri/render/rendererHost.{h,cpp}       NEW   CCoreHiderHost, beginHiderHost/endHiderHost
src/ri/render/rendererFilm.{h,cpp}       NEW   CFrameFilm, buildFrameFilm
src/ri/render/{renderer.h,renderer.cpp,rendererJobs.cpp,rendererDisplay.cpp,rendererFrame.cpp,rendererTransport.cpp,rendererFiles.cpp,directFrameConsumer.cpp}   EDIT
src/ri/render/photonMap.h, src/ri/dataviewer/dataLoad.cpp   EDIT  by-value matrices and bounds
src/ri/CMakeLists.txt                    EDIT  three new sources in ri_sources; rendererHost.cpp and rendererFilm.cpp added to the ribVector REMOVE_ITEM list
tests/hider_host/                        NEW   hostDouble.{h,cpp}, the contract programs, fixtures/
tests/architecture/                      EDIT  hider_host_moved_names.txt, the scan, allowlist.txt, metrics-baseline.txt, ribvector-core-residual.txt
tests/{unit/registry,unit/hider_frame,lights,direct,preview}/                  EDIT  the doubles and pins listed in contracts/tests.md
DEVNOTES_DETAILS/{HIDER_HOST.md (NEW),HIDER_FRAME.md,DIRECT_INTEGRATOR.md,PLUGIN_ABI.md,DOMAIN_BOUNDARIES.md}, NEWS.md, CLAUDE.md, DEVNOTES.md   EDIT
```

**Structure decision**: the host is a Hiders header with a core implementation file, the same split as `hiderFrameValue` (Hiders) and `rendererFrame.cpp` (core); the film builder
is its own core file so the display set-up's statics are read in one place.

## Phases

One phase of the task list at a time; each ends with the build, the phase's own test labels with red/green and mutation evidence, and `ctest -L architecture` on macOS; CI
(`master-gate`) validates each phase before the next starts. The first implement phase opens the draft PR. The order puts the baselines and the host first and gives each hot-path move
(layout, filter, deep tile) its own phase and its own timing gate.

| Phase | Content | Allowlist lines | Gate |
|---|---|---|---|
| **1. Baselines and the red tests** | B-1 to B-10 on the starting tree (oracle `--record base --twice`, timing spread, recorded work, commit and net sequences, ray flags, undefined symbols, the residual sweep); the scene generator and lists; the baselines that need the old code recorded from a throwaway instrumented build of the starting tree (B-4 to B-7); the lists of new and of edited tests shown to the maintainer for approval. A red test cannot sit on the branch (CI), so each new test is written, run red and recorded in the phase that makes it green | 0 | red evidence |
| **2. The host: work, commit, send, ray flags** (F, G, W) | `hiderHost.{h,cpp}` (the host, the two slots and their defaults: the film slot points at the all-zero default film until Phase 3); `rendererHost.{h,cpp}`; install and clear in `beginFrame`/`endFrame`; the ray-flags statement is the same `|=` on the static at the same moment; the dispatchers take `SHiderWorkUnit`; `CRenderer::CJob` and its two unused types deleted; the three loops, both commit sites and the two flag writes move; the three work-unit doubles edited (each shown first); `rendererHost.cpp` joins the ribVector `REMOVE_ITEM` list (it names `CRenderer`) | -11 | `-L '^hider_host$'` (work, commit, net, flags, lifetime; `HiderHost_NoCoreReach` poisons clusters F, G and W only: the film does not exist yet), `-L '^machine_interface$'` (the cancel tests exercise the renamed dispatchers), a library-only build before the three doubles are shown, oracle t1/t4/p2, architecture |
| **3. The film layout** (D) | `film.h` 2.2.0: the three sub-structs, the version, the history row (one MINOR step for all three; the filter and deep pointers are NULL until Phases 4 and 5, which `HiderFilm_Default` pins as a legal film); `rendererFilm.{h,cpp}` builds the layout and `beginHiderHost()` points the film slot at it (`hiderFilm()`, a non-virtual inline read: the per-sample readers never make a call); `rendererFilm.cpp` joins `ribVector_sources`' `REMOVE_ITEM` list (`rendererHost.cpp` joined it in Phase 2) while `hiderHost.cpp` stays in it (the compositor reads the film in `libRIBVector`); `OrIntegratorFrame` filled from it; the layout readers in compositor, raytracer, reyes and stochastic move (hot path); the three film constructions fill the three new members (`-Wextra` under `-Werror` warns on a short aggregate initialiser), as do the test sites `tests/direct/{transportDoubles.h,directHarness.h,test_estimator.cpp,test_table_checks.cpp,direct_layout_c17.c}`; the five 2.1.0 pins edited (each shown first); the version lines of `PluginAbi_DocPaths` and `Direct_DocPaths` documents move in this phase so those two checks stay green (the prose waits for Phase 8) | -17 | `-L hider_film`, `Direct_AbiLayout`, `FilmAbi_C17` (pins the new sub-structs only; `Direct_AbiLayout` keeps the 2.1.0 offsets), the `_Drives_*` extension that reads the double's layout and `NoCoreReach` with cluster D added, `-L '^machine_interface$'` (the capabilities report), oracle, timing (composited-AOV scenes on reyes and raytrace), architecture |
| **4. The pixel filter** (E) | the filter description filled; `CPixelFilterAccumulator::precomputedWeight` takes the kernel; the stochastic, raytrace and zbuffer sites move (hot path); the custom-filter scenes in both modes | -11 | `HiderFilm_Filter`, the `_Drives_*` extension that reads the double's filter and `NoCoreReach` with cluster E added, oracle, timing |
| **5. The deep-shadow tile** (H) | `OrFilmDeepOutput` filled in the hider's film only; `deepShadowCompute()` becomes begin, buffer, end; `startSample` takes the threshold from the film; tests for the tile, a failed write and the order, and `HiderHost_Drives_reyes_deep` (the stochastic hider on a deep-shadow frame with a double deep output, cluster H added to the poison set) | -4 | `HiderFilm_Deep_*`, `HiderHost_Drives_reyes_deep`, oracle (the `-t:1` deep scene's file hash; `-t:4` without `tsm-mixed.rib`, #413), timing and peak RSS |
| **6. The includes, the registry and the guard** | the six `renderer.h` includes removed (a build loop: R14); `allowlist.txt` empty; `metrics-baseline.txt` Hiders 0 and 0; the moved-names scan with its 23 names and fixture; `HiderHost_SlotWriters`; `HiderHost_NoCoreReach` finalised with all 23 statics poisoned and `_NoCoreSymbols`; the scan matches `CRenderer::<name>` (whole identifier, comments included) and the `renderer.h` include | -6 | `-L architecture`, `-L hider_host`, the mutation run |
| **7. The residual list and the by-value fixes** | `CPhotonMap`'s constructor and `write()` take the matrices; `dataLoad.cpp` seeds locals; the two data viewer tests edited (each shown first); `rendererFiles.cpp` passes the statics; the sweep re-run; the `rendererStatics.cpp` row removed, or narrowed to the #289 rows | 0 | `SceneInterface_RibVectorResidual`, `-L preview`, the sweep |
| **8. Documents** | `HIDER_HOST.md` and `HiderHost_DocPaths` (+ mutation); `HIDER_FRAME.md` hand-off closed; `DIRECT_INTEGRATOR.md` section 13, `film.h`'s header, gotcha 56 "Hand-off"; `PLUGIN_ABI.md` row; `DOMAIN_BOUNDARIES.md` DB-011 Resolved with the spec and the date; `NEWS.md`; `CLAUDE.md` (a new gotcha, "Recent Changes", the overview text that names `CRenderer` statics); `DEVNOTES.md` | 0 | `*_DocPaths`, `Docs_NoSiteDependency` |
| **Converge (end)** | on macOS and the Linux validation host: the nightly-only tests, the determinism sweep (`-j2`), the byte oracle t1/t4/p2, the timing gate, `ctest -L architecture`; the final commit carries `Closes #345` and the spec's own issue | | the failing set equals the starting tree's |

The allowlist column sums to 49 (11 + 17 + 11 + 4 + 6). No task depends on the merge (FR-019): the one outside condition, GitHub #289 item 1, is a measured state of the tree
(the sweep) that decides which of two outcomes of one task applies.

## Complexity Tracking

No constitution violation to justify. Three notes on size, not on rules:

| Item | Why | Simpler alternative rejected because |
|---|---|---|
| Three sub-structs behind pointers in the film, not inline members | each concern grows alone (050 may fill the deep output) with its own `structSize`; the films hiders build for `render` copy three pointers | inline members make every later addition move the film's size and offsets |
| A separate core file for the film builder | the one place that reads the display set-up's statics for this purpose (FR-006, SC-005) | building it inside `attachFrameTransport()` keeps the two readers (hider film, integrator frame) apart, which is the drift SC-005 forbids |
| The deep tile is buffered | keeps the file bytes and the tile order at `-t:4` without an indirect call per float group (R7, Q4, FR-014) | a per-write callback adds nine indirect call sites in the filter's inner loop |

## After Phase 1 design: constitution re-check

Passes. The design adds `hiderHost.h` (Hiders) and three core files; every edge is in the table; `film.h` stays strict C17 with sub-structs that carry their own `structSize`.
`photonMap.h`'s by-value constructor is a core class change: no domain gains an edge.
