# Hider Frame Value Checklist: requirements quality for spec 063

**Purpose**: Unit tests for the requirements of spec 063: byte identity and its proof, install time and readers, allowlist and reference counts across the documents, the two approved reference changes, the hand-off to specs 064 and 067, concurrency and `-P:N`.
**Created**: 2026-12-20
**Feature**: [spec.md](../spec.md), [plan.md](../plan.md), [research.md](../research.md), [data-model.md](../data-model.md), [contracts/](../contracts/)

**Review Ownership**: reviewer-owned. Every box stays `[ ]`; the checkbox belongs to the maintainer. The line "Evaluation" under each item is the checklist agent's advisory reading of the documents on 2026-12-20 (PASS or FAIL, with the reason), requested by the coordinator. Nothing was built, run or rendered.

## Byte identity and how it is proven

- [ ] CHK001 Is the proof of byte identity (the oracle, its scene set, its thread counts, its platforms) stated the same way in the user story, the success criteria, the plan and the contracts? [Consistency, Spec §US1, Spec §SC-001, research R11, contracts/tests.md]
  - Evaluation: FAIL. spec.md:79 says "The oracle's own set includes `-P:N`, TSM and photon scenes; each is named in the plan"; research R11 shows spec 042's oracle renders at `-t:1` only and has no `-P:N` or deep-shadow case. The spec was not corrected; the contracts' wording is the true one. spec.md:141 ("The oracle covers `-P:N` renders") has the same problem.
- [ ] CHK002 Is every output class named by FR-013 (images, `.gpm` maps, irradiance caches, deep-shadow maps) recorded by a stated oracle case? [Completeness, Spec §FR-013, contracts/tests.md "The oracle"]
  - Evaluation: PASS. tests.md: "It records every file a scene writes: images, `.gpm` photon maps, irradiance caches, deep shadow maps", with scenes added for each.
- [ ] CHK003 Is the base record's validity bounded (source `f35d5193`, retaken from a merged master when an image-changing fix lands)? [Completeness, contracts/tests.md, plan Risks]
  - Evaluation: PASS.
- [ ] CHK004 Is the scene that cannot be rendered stably on the starting tree handled by a rule rather than left to the implementer? [Edge Case, contracts/tests.md B-5]
  - Evaluation: PASS (rendered twice, listed and left out with its issue).
- [ ] CHK005 Is the equality between the generated-switch acceptance (US1 scenario 3, "the same set of grid variants") objectively measurable? [Measurability, Spec §US1.3]
  - Evaluation: PASS with a note. It is carried by the one-line diff of the raw reference, the hash fixture and byte identity; no separate check names "the same set of variants". Not a failure.

## Install time, lifetime and who may read the value

- [ ] CHK006 Is the first install point stated identically in FR-001, Q4, the plan and the contract (after `beginDisplays()`, before the hider loop, after `beginFrameParams`)? [Consistency, Spec §FR-001, contracts/hider-frame-value.md]
  - Evaluation: PASS. Checked against `renderer.cpp`: `beginDisplays()` 825, `beginFrameParams` 834, hider loop 864, `endFrameParams()` 937, and the hiders are destroyed before 937.
- [ ] CHK007 Is the second install placed after the last writer of the late members and before the first reader? [Completeness, Spec §FR-008, research R3]
  - Evaluation: PASS. `renderFrame()` writes `root->bmin` from `worldBmin` (`movvv` is destination first, `mathSpec.h:147`), so `worldBmin` is not written after the install point; `prepareToRender()` (line 1169) follows it.
- [ ] CHK008 Is "who may read the late members and when" a requirement with an enforcement, not only a rule? [Measurability, contracts/hider-frame-value.md rule 5]
  - Evaluation: PASS with a note. Rule 5 is enforced only through `HiderFrame_EqualsCore` at loop start and end; acceptable.
- [ ] CHK009 Is "written by the three install functions and nothing else" (contract line 51) backed by a requirement or a scan? [Gap, contracts/hider-frame-value.md:51, Spec §FR-004, §FR-011]
  - Evaluation: FAIL. `detail::hiderFrameSlot` is an `extern` non-const global; FR-014 lists four tests and none checks that only `hiderFrameValue.{h,cpp}` name it. Proposed new clause for FR-014 (d): "...and the same scan fails if any file other than `src/ri/hiders/hiderFrameValue.{h,cpp}` names `hiderFrameSlot`, with a mutation run (a deliberate write elsewhere must fail it)."
- [ ] CHK010 Is the default of an uninstalled value defined for every member type (zero, null, `DEPTH_MIN`, `FrameParams` defaults)? [Completeness, Spec §FR-005, research R4]
  - Evaluation: PASS.
- [ ] CHK011 Is the include path of `options.h` spelled the same in the contract, research and plan? [Consistency, contracts/hider-frame-value.md:11, research R2, plan Constitution Check]
  - Evaluation: FAIL (minor). The contract writes `#include "options.h"`; research R2 and the plan write `state/options.h`. Proposed: contract line 11 `#include "state/options.h" // EDepthFilter, COptions::CClipPlane (Graphics State)`, or one sentence saying which include path `src/ri/hiders` resolves.
- [ ] CHK012 Does the spec say what a program that links `libRIBVector` and runs `compositor.cpp`'s `clipMax` reads gets, given that `libRIBVector` holds its own, never installed, slot? [Gap, contracts/hider-frame-value.md:64, plan Structure Decision]
  - Evaluation: FAIL (needs a decision). `compositor.cpp` (lines 248, 265) reads `CRenderer::clipMax` today and is compiled into `libRIBVector`; after the move the vector library reads a zero slot. Plan only argues the link. See Question 1.

## Allowlist and reference counts across the documents

- [ ] CHK013 Do the targets 142 to 49 (43 link, 6 include) and 503 to 78 (23 members) agree in spec SC-003/004, plan, contracts, quickstart and data-model? [Consistency, Spec §SC-003, §SC-004]
  - Evaluation: PASS. Re-derived: 93 deleted = 6+7+1 (phase 3) + 17 + 40 + 22; 24+56+199+146 = 425 moved; 503-425 = 78; 45 = 35+3+7. The per-object deletions match `allowlist.txt` (compositor 6, photon 9, raytracer 34, reyes 38, stochastic 34, trace 5, zbuffer 9 link lines = 135; seven include lines).
- [ ] CHK014 Are the 43 hand-off link lines and their cluster counts (D 17, E 11, F 5, G 4, H 4, W 2) consistent with the allowlist and with the deletion table? [Consistency, contracts/allowlist-and-handoff.md]
  - Evaluation: PASS (counted per object: 5+2+17+6+12+1 = 43).
- [ ] CHK015 Is the intermediate figure "50 lines (44 link, 6 include)" and "111 references in 9 files" (spec.md:59) reconciled with the final 49 and 78? [Conflict, Spec §Measured starting point, §SC-003]
  - Evaluation: FAIL (wording). Both are right (the first is before Q1/Q2: it contains `numExtraSamples`'s 3 lines and 35 references and not the 2 `raytracingFlags` lines and writes) but the paragraph does not say so, and the table rows at spec.md:56-57 list `numExtraSamples` as a separate row although it is inside the 111/44. Proposed addition at the end of spec.md:59: "These are the figures before the answers of Q1 and Q2 (they include `numExtraSamples`, 3 lines and 35 references, and leave out the two `raytracingFlags` writes); the Success Criteria give the figures after them: 49 lines and 78 references." and in the row at line 56: "Left for spec 064 (D, E, F, G, H), `numExtraSamples` included".
- [ ] CHK016 Is the account of the 488 to 503 drift the same in the spec, FR-010 and research R10? [Consistency, Spec §Measured starting point, §FR-010, research R10]
  - Evaluation: FAIL (stale text). spec.md:44 says the older gap "is not attributed yet"; research R10 attributes it (485 at baseline set, +12 spec 054, +1 #288, +3 spec 042, +2 `03352d2a`; consistent with the baseline file's own "497 on master 792e7054 + #27"). Proposed spec.md:44 replacement of the last sentence: "The older gap between the baseline (488) and archcheck's figure is attributed in research R10 from a replica run over the commits since the baseline; the plan's baseline task B-1 confirms the last figure with archcheck."
- [ ] CHK017 Is the one unconditional target (49 lines) consistent with the plan's own risk that the `trace.cpp` include may have to stay (50 lines)? [Conflict, Spec §SC-003, plan Risks]
  - Evaluation: PASS with a note. The risk row states the fallback and says it is reported; SC-003 is stated for the expected case. Optionally add "(50 if the `trace.cpp` include cannot go: plan Risks)" to SC-003.
- [ ] CHK018 Is the count of tests and labels the same in spec FR-014, plan Technical Context and contracts/tests.md? [Consistency]
  - Evaluation: PASS (three `hider_frame` tests, two `architecture` tests).

## The two approved reference changes and their limits

- [ ] CHK019 Is the approval stated as exactly two references (one line of `stochasticPrimitives.raw.h`, the hash in `stochasticPrimitives.sha256`), with "no other reference" and the order (diff shown before staging) in every document that mentions it? [Consistency, Spec §Q5, §M-1, §FR-009, §SC-002, research R7]
  - Evaluation: PASS. Q5, M-1, FR-009, SC-002, plan and tests.md agree. The research R7 sentence "Phase 6 does not touch the generated header until it is answered" is answered (M-1).
- [ ] CHK020 Is the failure path defined if the tracked header cannot be reproduced from the tool's output (stop and ask, never hand-edit)? [Edge Case, research R7, Spec §FR-009]
  - Evaluation: PASS.
- [ ] CHK021 Does the spec bound what else the `precomp.cpp` change may touch (`Precomp_NoHiderCore` forbids a core include in the tool; the change is inside a string)? [Completeness, research R7]
  - Evaluation: PASS.

## Hand-off to specs 064 and 067

- [ ] CHK022 Does the hand-off to 064 name each remaining line with its cluster and file, and say what 064 may not assume (raytracing writes, `reyes.h` include, `occlusion.cpp` include)? [Completeness, Spec §FR-016, contracts/allowlist-and-handoff.md]
  - Evaluation: PASS.
- [ ] CHK023 Is the hand-off to 067 a requirement in the spec and not only a research note? [Gap, Spec §Overlaps, research R12]
  - Evaluation: FAIL. The only statement that 063 keeps every static and does not edit `rendererDisplay.cpp` or `renderer.h` is in research R12 (which also says "Its spec says"; 067 has no spec yet, only issue #349). Proposed new bullet at the end of spec.md "Overlaps": "What 067 may rely on: 063 deletes no `CRenderer` static (A4) and does not edit `renderer.h` or `rendererDisplay.cpp`, so the progress hook may keep reading `xBuckets` and `yBuckets` from the statics; 063 adds one call each in `beginFrame()`, `renderFrame()` and `endFrame()` and one field in the `SHiderFrame` initialiser of `renderer.cpp`. The hider frame value holds no progress, diagnostic or capability state." and in research R12 replace "Its spec says" with "Its issue (#349) says".
- [ ] CHK024 Is the merge-order rule for 044 and 067 (second to merge merges master first) stated once and consistently? [Consistency, Spec §Overlaps, plan Risks]
  - Evaluation: PASS.

## Concurrency and `-P:N`

- [ ] CHK025 Is the ordering argument for lock-free reads (the thread-creation happens-before, installs on the main thread with no render thread alive) a requirement or an assumption, and is it stated without claiming the absence of races? [Clarity, Spec §FR-004, §A1, research R3]
  - Evaluation: PASS. It claims ordering only, not "race-free".
- [ ] CHK026 Are threads that exist before the second install (network server dispatch threads start after it; display and I/O threads) shown not to read the slot? [Coverage, Spec §FR-008, research R3]
  - Evaluation: PASS with a note. R3 lists the readers; no other thread reads hider headers. Not stated as a requirement for a later hider reader on a non-render thread.
- [ ] CHK027 Is the `-P:N` server covered: `numThreads` forced to 1 before the first install, and the shape covered by `-P:2` byte identity? [Coverage, Spec §M-3, research R3]
  - Evaluation: PASS for the plan; FAIL for the spec text. spec.md:111 (User Story 3 independent test) still lists "a network server's single thread" as a scene shape of the in-process test, which M-3 and research item 4 say is not tested in process. Proposed spec.md:111 replacement of the list tail: "...`PixelSamples` other than 1 1; the network server's single thread is covered by the byte identity of the `-P:2` renders (M-3), not by this test".
- [ ] CHK028 Is there a requirement for evidence under a thread sanitizer for the new read pattern, or an explicit statement that none is required? [Gap, Spec §FR-004, §FR-014]
  - Evaluation: FAIL (needs a decision). Neither document mentions `OPENRENDER_TSAN`. See Question 2.
- [ ] CHK029 Is the refused frame and aborted frame lifetime covered (install runs, uninstall runs on every path)? [Coverage, Spec §Edge Cases, contracts/tests.md `HiderFrame_Lifetime`]
  - Evaluation: PASS.
- [ ] CHK030 Is the photon light-source decision (live `allLights`, not `LightFrame`) consistent between FR-008, Q3 and research R5, and is FR-008's "MUST be measured first" still true? [Consistency, Spec §FR-008, §Q3, research R5, tests.md B-3]
  - Evaluation: FAIL (stale wording). Q3's rule ("`LightFrame` only if measured unchanged, otherwise `allLights`") is applied by R5 from the source; B-3 "confirms, cannot overturn". FR-008 (spec.md:160) still reads as an open measurement that chooses. Proposed replacement of its last sentence: "The photon hider's lights are `allLights` through the value (research R5: the sets differ by construction); baseline task B-3 confirms it on two constructed scenes and cannot change the choice."

## Notes

- Counts: 30 items; 20 PASS (some with a note), 10 FAIL: CHK001, 009, 011, 012, 015, 016, 023, 027, 028, 030. CHK012 and CHK028 need a maintainer decision; the others are wording.
- Nothing in these files was edited; the proposals above are for the author of the next revision.
