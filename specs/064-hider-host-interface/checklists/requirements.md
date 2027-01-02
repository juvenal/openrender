# Specification Quality Checklist: Hider Host Interface (work, film and outputs)

**Purpose**: Validate specification completeness and quality before proceeding to planning
**Created**: 2026-12-28
**Feature**: [spec.md](../spec.md)

Validated at the specify stage (iteration 1 of at most 3) and re-read after the clarify stage of 2026-12-28. Items left unchecked fail for a stated reason; none is ticked to pass. They are three that fail by the nature of a renderer-internal architecture spec (the house style of specs 030, 035, 041, 042, 054 and 063 names the interfaces and files the requirements are tested against; this checklist leaves them open so the maintainer decides), plus the fourth "no implementation details leak" item, which fails for the same reason.

## Content Quality

- [ ] No implementation details (languages, frameworks, APIs). Fails by design: the requirements are about which files read which `CRenderer` members and which interface replaces the reads. The subject of the spec is a boundary, so the boundary's names appear. The how (the host's shape, its install point, its field layout, the work unit's type) is left to the plan and to Q1 and Q4.
- [x] Focused on user value and business needs (byte-identical and no-slower renders for users; DB-011 and the last allowlist entry resolved for the maintainer; the unblocking of specs 051, 065 and 050)
- [ ] Written for non-technical stakeholders. Fails by design: the audience is the maintainer and contributors of a renderer.
- [x] All mandatory sections completed (User Scenarios and Testing, Requirements, Success Criteria; Assumptions, Overlaps, Out of Scope and Open Questions added)

## Requirement Completeness

- [x] No [NEEDS CLARIFICATION] markers remain. Q1 to Q5 were answered by the maintainer on 2026-12-28 as recommended and are recorded in Clarifications. Q6 (who may call the film table's deep-output writer) was answered on 2026-12-29 as recommended (the hider's film only); the spec has no open question. The plan's Q7 (a failed deep-shadow write: one `CODE_SYSTEM` error, no index entry, lock released) and Q8 (the two preview tests edited for `CPhotonMap`, each edit shown first, no expectation changed) were approved on 2026-12-29 as recommended and are recorded in Clarifications and in `research.md`.
- [x] Requirements are testable and unambiguous (FR-001 to FR-019; each figure names its measure, date and commit)
- [x] Success criteria are measurable (SC-001 to SC-008; counts are targets from the recommended answers, re-measured by archcheck at the plan's baseline task; SC-006's bound is spec 063's accepted one)
- [ ] Success criteria are technology-agnostic. Fails by design: they are stated in the project's own measures (allowlist lines, archcheck's metric, the byte oracle, the timing gate), which are the acceptance of the issue.
- [x] All acceptance scenarios are defined (four user stories)
- [x] Edge cases are identified (constructor reads, the `raytracingFlags` write, refused and aborted frames, the `-P:N` server, cancel, deep-shadow failure, no AOV, hot loops, revealed includes, statics other readers use, tests that name the statics)
- [x] Scope is clearly bounded (Out of Scope; DB-018, DB-023, DB-024, #289 unless Q2 folds it in, and the open hider bugs stay out)
- [x] Dependencies and assumptions identified (Assumptions A1 to A8; Overlaps with specs 045 and 073, read from their issues because neither has a spec directory yet; differences D-1 to D-9 between the issue and the tree)

## Feature Readiness

- [x] All functional requirements have clear acceptance criteria (each FR maps to a story or a success criterion)
- [x] User scenarios cover primary flows (identity and cost, the boundary, the double, the shared film)
- [x] Feature meets measurable outcomes defined in Success Criteria (SC-001 to SC-008 follow from the recommended answers; archcheck re-measures the counts at the plan's baseline task)
- [ ] No implementation details leak into specification. Fails for the same reason as the first item.

## Notes

- Figures read on tree `fb1dc405` on 2026-12-28: 49 DB-011 lines (6 include, 43 link), Hiders 78 references and 23 members in 7 files by a port of archcheck's counter (equal to `metrics-baseline.txt` and `HIDER_FRAME.md`); the per-cluster split (D 26/17, E 20/11, F 14/5, G 4/4, H 12/4, W 2/2; 78/43) was re-counted from the source and matches the allowlist line by line.
- Corrections to the issue found while specifying (spec.md, D-1 to D-9): the size is 78 references and 49 lines, not about 111 and 44; "the same film service" is two things sharing a name, and spec 042 documented a different placement (append to `OrTransportFilm`) than the issue's "Hiders-owned"; the residual list cannot be empty before GitHub #289 item 1; two job types are never produced; the commit and the channel send are already sequential; the deep-shadow tile place is taken under the lock at the start (so a buffer-then-append design would change the bytes at `-t:4`); a hider cannot be linked without the core before spec 065, so the issue's "drives a hider with no renderer core" is read as no core reached at run time plus the symbol check; three existing test doubles name the work unit; the shared oracle exists at `tools/oracle.py`.
- Clarify stage 2026-12-28: Q1 to Q5 answered (all as recommended); the film table's deep-output writer was a new small question (Q6), answered 2026-12-29 as recommended. The bucket commit is the Hiders' host's, not the film table's, which amends spec 042's hand-off sentence (FR-018). `capabilities.cpp` prints the integrator version through a macro, so the 2.2.0 step shows with no edit of the file (spec 073 also edits it).
- Hooks: `before_specify` (git feature branch) not run, the branch `064-hider-host-interface` already exists; `after_specify` (auto-commit) declined.
- Analyze stage 2026-12-30: every finding was applied as recommended (I1 to I3, C1, C2, M1 to M10, L1 to L6). The maintainer decided the two questions it raised: the no-core test grows with the phases (Phase 2 poisons F, G and W, Phases 3 to 5 add D, E and H, Phase 6 all 23) and US3 scenario 4 is covered by the byte-oracle scenes, with `HiderHost_Drives_reyes_deep` the only new test. FR-008, the deep-shadow edge case and US3 scenario 3 now say Q7's wording; recorded in spec.md Clarifications.
