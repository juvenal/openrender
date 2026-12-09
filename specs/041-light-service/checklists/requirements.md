# Specification Quality Checklist: Light Service

**Purpose**: Validate specification completeness and quality before proceeding to planning
**Created**: 2026-12-09
**Feature**: [spec.md](../spec.md)

## Content Quality

- [x] No implementation details beyond what the project's specs name as boundary interfaces (the house style of specs 030, 035 and 057 names the interfaces and files the requirements are tested against; the plan owns the design)
- [x] Focused on user value (the consumers of the service: integrator authors, scene authors keeping their classic lights)
- [x] Written for the maintainer and contributors (the project's audience for a renderer-internal spec)
- [x] All mandatory sections completed

## Requirement Completeness

- [ ] No [NEEDS CLARIFICATION] markers remain (3 remain, by design: Q1, Q2, Q3 from the brief; the limit is 3)
- [x] Requirements are testable and unambiguous (FR-001 to FR-029; the open points are marked, not left vague)
- [x] Success criteria are measurable (SC-001 to SC-010)
- [x] Success criteria do not depend on a technology choice beyond the project's own interfaces
- [x] All acceptance scenarios are defined (9 user stories)
- [x] Edge cases are identified
- [x] Scope is clearly bounded (Out of scope)
- [x] Dependencies and assumptions identified (Overlaps, Assumptions A1 to A7)

## Feature Readiness

- [x] All functional requirements have clear acceptance criteria (stories and SC map to FRs)
- [x] User scenarios cover primary flows (direct, classic adapter, bound area light, emission, visibility, determinism, no-change, registration)
- [x] Feature meets measurable outcomes defined in Success Criteria
- [x] No decision is recorded that the brief or a D-number does not state (open points are F1 to F8 and C-1, C-2, C-3)

## Notes

- The three remaining markers are the brief's own open questions for clarify (Q1 exact visibility for self-shadowing classic lights, Q2 GitHub #294, Q3 D19 placement). Further questions F1 to F8 are listed in the spec without markers because the marker limit is used up; F1 (how a scene reaches a C++ light without moving any existing image) and F2 (Conflict C-1, the geometry term of a bound classic light) are the most consequential.
- The spec does not claim reuse of an "integrator sub-stream" key for light subpaths: spec 039 defines none (FR-006).
