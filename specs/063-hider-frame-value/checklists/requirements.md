# Specification Quality Checklist: Hider Frame Value

**Purpose**: Validate specification completeness and quality before proceeding to planning
**Created**: 2026-12-20
**Feature**: [spec.md](../spec.md)

Validated once at the specify stage (iteration 1 of at most 3). Items left unchecked fail for a stated reason; none is ticked to pass. The failing items split in two: three that fail by the nature of a renderer-internal architecture spec (the house style of specs 030, 035, 041, 042 and 054 names the interfaces and files the requirements are tested against; those specs ticked the same items with that note, this checklist leaves them open so the maintainer decides), and the markers, which the clarify stage must resolve.

## Content Quality

- [ ] No implementation details (languages, frameworks, APIs). Fails by design: the requirements are about which files read which `CRenderer` members and which frame values carry them. The subject of the spec is a boundary, so the boundary's names appear. The how (carrier, install point, field layout) is left to the plan and to Q4.
- [x] Focused on user value and business needs (byte-identical renders for users; a shrinking Principle VIII violation list for the maintainer; the unblocking of specs 064 and 051)
- [ ] Written for non-technical stakeholders. Fails by design: the audience is the maintainer and contributors of a renderer.
- [x] All mandatory sections completed (User Scenarios and Testing, Requirements, Success Criteria; Assumptions, Overlaps, Out of Scope and Open Questions added)

## Requirement Completeness

- [x] No [NEEDS CLARIFICATION] markers remain. Q1 to Q6 were answered by the maintainer on 2026-12-20 and are recorded in the Clarifications section.
- [x] Requirements are testable and unambiguous (FR-001 to FR-018; the three marked ones state their recommended reading; each figure names its measure, date and commit)
- [x] Success criteria are measurable (SC-001 to SC-008; counts are targets from the recommended answers, re-measured by archcheck at the plan's baseline task; SC-006's bound is Q6)
- [ ] Success criteria are technology-agnostic. Fails by design: they are stated in the project's own measures (allowlist lines, archcheck's metric, the byte oracle), which are the acceptance of the issue.
- [x] All acceptance scenarios are defined (four user stories)
- [x] Edge cases are identified (constructor reads before install, `-P:N` server, deep-shadow frame, refused frame, pointer and array members, hot loops, tests that name the statics)
- [x] Scope is clearly bounded (Out of Scope; clusters D to H go to spec 064; the three open hider bugs stay out)
- [x] Dependencies and assumptions identified (Assumptions A1 to A7; Overlaps with specs 044 and 067, inferred from their issues because neither has a commit; differences D-1 to D-9 between the issue and the tree)

## Feature Readiness

- [x] All functional requirements have clear acceptance criteria (each FR maps to a story or a success criterion)
- [x] User scenarios cover primary flows (identity, the boundary, the value's correctness and lifetime, the registry)
- [x] Feature meets measurable outcomes defined in Success Criteria. SC-003 to SC-005 now follow from the settled answers (49 lines, 78 references, seven files); archcheck re-measures them at the plan's baseline task.
- [ ] No implementation details leak into specification. Fails for the same reason as the first item; the answers of Q4 and Q5 fix a carrier and a generator change, which the boundary-spec house style records in the spec.

## Notes

- Figures re-measured on tree `f35d5193` on 2026-12-20: 142 allowlist lines (7 include, 135 link); Hiders 503 references and 68 members by a port of archcheck's counter (archcheck itself not run, no build); raw text 519; baseline file 488. The issue's 498 is the same counter on `3a332e31`; the +5 is in members the issue already lists.
- Corrections to the issue found while specifying (spec.md, D-1 to D-9): `raytracingFlags` is a write; the world bound and lights are final only at `renderFrame()`; `SHiderFrame` lives only during `create`; `CHiderPeers` holds no `numThreads`; the generated header comes from `precomp` with a pinned reference; the registry tidy is mostly done; the byte oracle is spec-local.
- Clarify stage 2026-12-20: Q1 to Q6 answered; items still unchecked fail by design (the three content-quality items), not for want of an answer.
