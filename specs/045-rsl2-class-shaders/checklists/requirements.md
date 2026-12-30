# Specification Quality Checklist: RSL 2.0 Layer 2: Class Shaders and the Shading Pipeline

**Purpose**: Validate specification completeness and quality before proceeding to planning
**Created**: 2026-12-28
**Feature**: [spec.md](../spec.md)

## Content Quality

- [x] No implementation details (languages, frameworks, APIs) (see note 1)
- [x] Focused on user value and business needs (the user is the shader author, the tool author and the maintainer of spec 046 and later)
- [x] Written for non-technical stakeholders (see note 1)
- [x] All mandatory sections completed

## Requirement Completeness

- [x] No [NEEDS CLARIFICATION] markers remain (Q16 was answered 2026-12-29: option C, see note 2)
- [x] Requirements are testable and unambiguous (each FR is tied to a story scenario, a probe or a named check)
- [x] Success criteria are measurable
- [x] Success criteria are technology-agnostic (no implementation details) (see note 1)
- [x] All acceptance scenarios are defined
- [x] Edge cases are identified
- [x] Scope is clearly bounded (accepted/refused table, "Out of scope", the 046 and 047 boundaries)
- [x] Dependencies and assumptions identified

## Feature Readiness

- [x] All functional requirements have clear acceptance criteria
- [x] User scenarios cover primary flows
- [x] Feature meets measurable outcomes defined in Success Criteria
- [x] No implementation details leak into specification (see note 1)

## Notes

1. Same precedent as specs 043, 044 and 067: the "users" are shader authors, tool authors and maintainers, and a requirement about the compiler or the engine names the file, test or format that a maintainer checks it with. The behaviour is stated first; the names are evidence. A strict reading of the "no implementation details" items would fail; they are marked passing on that basis.
2. Q1 to Q15 were answered by the maintainer on 2026-12-29 (spec "Clarifications"), including Q15 (`break` and `continue` in light constructs: plain forms act on the construct, `illuminate`/`solar` end the block and keep the sample, and a `break n` that must leave a light construct is a compile error because neither RISpec 3.2 nor the 3.3 drafts define it; checked and recorded in the spec). Q16 was answered: option C, a minor step plus records (`.rslo` 2.2.0 / `.slo` 2.4.0 for an object with class entry points, marker "2.0", a `#!class` record and a class node, no plain `<name>` function in the `.slo`; everything else 2.1.0 / 2.3.0), pinned by FR-026's tests.
3. Not verified: PRMan's rules for binding a `volume` method to `Interior` and `Exterior`, for a `Displacement` shader beside a class surface's `displacement` method, and for the default storage of an unqualified member (spec "Sources and unverified points"). The plan checks the compiler's function lookup for overloading of member functions.
4. Left to the plan: the object format for several entry points, the cost and the layout of per-call member state, how `construct()` runs at bind time, how the displacement phase reaches a surface instance's method, the diagnostics contract, and the JIT entry layout.
5. Unverified and to confirm: the `.slo` and `libRSLShade` rows of "Measured loader behaviour" that are read from code and not run (a `.slo` format major or minor, an unknown record in `libRSLShade`); and that a `break` in an inlined function body never leaves the caller's loop (read from the code, not measured). The `gather` cases were measured only with rays that miss; the rays-that-hit tests are new work in User Story 9.
6. Plan-stage answers (2026-12-30): Q17 both parts, Q18 (a) with (d), Q19 and Q20 accepted, Q21 accepted. FR-011 now says when `construct()` runs (after the statement's parameters, at shutter open, never re-run), FR-013 says where `begin()` runs, FR-041 is the warning of Q18 and its text is row D34 of `contracts/diagnostics.md`; FR-026 has the two lives of its fixtures. No requirement is open.
7. Analyze-stage answers (2026-12-30): Q23 (a member with an initialiser starts every call at it, FR-009), Q24 (a resizable member keeps no data from `construct()`, D33), Q25 (`libRSLShade` runs class surface, displacement and light, FR-030), Q26 (an object with a plain `break` or `continue` in a light construct is marked "2.0", FR-025), Q27 (phase 5 is 5a then 5b). Q28, the wording of diagnostics row D36 (FR-010), was approved as recommended on 2026-12-30; no warning is added for `construct()` writing to a member that has an initialiser. tasks.md was re-numbered (133 tasks) and gained a requirement-to-task table.
