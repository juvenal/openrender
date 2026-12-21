# Interface Contract Checklist: A Machine Interface for orender and sloinfo

**Purpose**: Unit tests for the requirements of spec 067: are the event stream, exit statuses, capability report, `sloinfo` JSON and the inertness promise complete, clear, consistent between spec, plan, contracts and schemas, measurable, and covered for failures and edge cases. For the implementers and the reviewer.
**Created**: 2026-12-21
**Feature**: [spec.md](../spec.md), [plan.md](../plan.md), [research.md](../research.md), [data-model.md](../data-model.md), [contracts/](../contracts/)

**Review Ownership**: reviewer-owned requirements-quality artifact. `[x]` means the criterion was checked against the documents named in the item and is satisfied; it does not mean any implementation is done. `[ ]` is a real gap, ambiguity or conflict, stated in one line after the item. Evaluated by the checklist agent on 2026-12-21 at the maintainer's coordinator's request; the maintainer decides every `[ ]`.
**Basis**: branch `067-machine-interface` at `372b8cfe`; `origin/master` `bf193bb5` read for the #373 comparison only (nothing merged).

## Event stream: completeness and clarity

- [x] CHK001 Is every event kind named in FR-005 given a field table, a type and a position in the stream grammar? [Completeness, Spec §FR-005, contracts/events.md §Events, §Order]
- [x] CHK002 Is the destination syntax (`-`, `fd:N`, path), including `fd:1` and the meaning of `-` as stderr rather than "scene from stdin", unambiguous? [Clarity, Spec §Q1, §Q16, FR-004, events.md §Destination, research R5]
- [x] CHK003 Are malformed destinations (missing value, empty string, `fd:` without a number) separated from well-formed but unopenable ones, and is each given one outcome? [Clarity, events.md §Destination, research R5]
- [ ] CHK004 Does FR-019 say the same thing as events.md and research R5 about an "unknown destination"? FR-019 and FR-012 both name destination problems without the malformed/unopenable split; only the contract draws it. [Ambiguity, Spec §FR-019 vs §FR-012]
- [ ] CHK005 Is the behaviour of `--events` given twice (same or different destinations) specified? Not in spec, plan or contracts. [Gap, Edge Case]
- [x] CHK006 Is the "no `FrameBegin`" case defined (one implicit frame, `frame` null, `index` from 1) and the two-worlds-in-one-frame case (same `frame`, different `index`)? [Coverage, Spec §Edge Cases, events.md §Order]
- [x] CHK007 Is the one-line, never-interleaved rule stated with the mechanism's limits (text without newline on `-`, other processes) and a recommended destination for programs? [Clarity, Spec §FR-006, events.md §Destination, research R5]
- [ ] CHK008 Does the stream grammar say when `stats` is absent? `[ stats ]` is optional in events.md §Order, yet FR-010 says every `stats` event is sent and events.md says a refused or aborted frame has one. The condition for absence (cancelled? display-failed? #329 leak?) is not stated. [Ambiguity, events.md §Order vs §stats, Spec §FR-010]
- [ ] CHK009 Is it settled whether a `diagnostic` can arrive between `stats` and `frame_end`? The grammar allows `diagnostic` only before `stats`; data-model puts `stats` at the text report and `frameEnd` after the displays and data files close, where a close error could report. [Conflict risk, events.md §Order, data-model §3, research R6]
- [x] CHK010 Are the `progress` rules (monotonic `done`, 10 per second, final event exempt, none for a frame with no buckets, a photon frame has none) stated once with the same numbers in spec, contract and research? [Consistency, Spec §FR-007, Q3, Q8, events.md §progress, research R8, R9]
- [ ] CHK011 Does FR-007's "the last one is 1 for a frame that has buckets" carry the exception for a cancelled or display-failed frame? events.md says such a frame "may end below 1"; FR-007, SC-001 and User Story 1 do not. [Conflict, Spec §FR-007 vs events.md §progress]
- [ ] CHK012 Is the 100 ms limit's clock scope stated: per frame or per process? FR-007 says "per process"; data-model keeps "the last progress count and time of the current frame". A frame's first event right after the previous frame's final one is undefined. [Ambiguity, Spec §FR-007, data-model §5, research R9]
- [ ] CHK013 Is `session.threads` defined when a diagnostic forces `session` out before later options (such as `-t:N`) are read? R4 writes `session` "with the first event, or at the end of the loop, so it knows `-t:N`"; these two cannot both hold. [Conflict, research R4, events.md §session]
- [x] CHK014 Is `frame_end.status` a closed list with a precedence rule for when several fit, and the schema enum equal to it? [Consistency, events.md §frame_end, events.schema.json, data-model §3]
- [x] CHK015 Is the "frame begun but never ended" exception (severe error; scene ends inside an open world block, GitHub #329) named, with what closes the stream? [Coverage, events.md §Order, research R6]
- [x] CHK016 Are the `outputs` of `frame_end` limited by one rule everywhere (display outputs only, `path` only when the file exists, `framebuffer` excluded, drivers that rename give no `path`)? [Consistency, Spec §FR-005, M5, events.md §frame_end, plan M5]
- [ ] CHK017 Is the `framebuffer` exclusion in events.md also in the spec? FR-005 and FR-011 say "display outputs" and do not mention that the `framebuffer` display is left out. [Gap, Spec §FR-005, §FR-011 vs events.md §frame_end]
- [ ] CHK018 Is the `stats` quantity list unambiguous about scope? data-model §4 lists the CSG group under "Frame" and again under "CSG"; events.md leaves frame-versus-session to a table in `MACHINE_INTERFACE.md` that does not exist yet. [Ambiguity, data-model §4, events.md §stats]
- [ ] CHK019 Can SC-008's "a renamed field fails" reach the `stats.values` names? The events schema types `values` as a bare `object`, so a renamed quantity validates. [Measurability, events.schema.json `stats`, Spec §SC-008]
- [ ] CHK020 Is a rule stated for integers beyond 2^53 (byte counts, ray counts) for consumers that read JSON numbers as doubles? [Gap, events.md §Rules for consumers]

## Event stream: diagnostics

- [x] CHK021 Are `code`/`severity` (numbers and names) tied to the `RIE_*` values of `ri.h`, with the duplicate name of code 11 resolved and `RIE_LOG` and the text forms of progress and statistics excluded? [Clarity, Spec §FR-008, §RISpec 3.2, events.md §diagnostic, research R2]
- [ ] CHK022 Does FR-008's "never defines a classification of its own" hold for argument errors? R4 and events.md give them codes (`RIE_BADTOKEN`, `RIE_CONSISTENCY`, `RIE_NOFILE`, `RIE_SYSTEM`) because no handler ever sees them, so FR-008 and SC-004 ("equal what the error handler receives") cannot cover them as written. [Conflict, Spec §FR-008, §SC-004 vs research R4, events.md §diagnostic]
- [ ] CHK023 Does the spec still state Q7 as conditional ("if the plan measures it small") although plan R3 decided file and line are in schema 1.0? FR-008, SC-004 and the Q7 text were not updated, and R3's "spec correction" (the handler's text does have file and line) is not applied to the spec's starting-point bullet. [Consistency, Spec §Q7, §FR-008, §Measured starting point vs research R3]
- [x] CHK024 Is the meaning of `line` stated for a render (line of `WorldEnd`), after a nested archive, and as equal to the text prefix? [Clarity, events.md §diagnostic, research R3]
- [x] CHK025 Is the writer's independence from the handler stated (with `-q`, `ErrorHandler "ignore"/"print"/"abort"`, `RiLastError`, stderr text unchanged)? [Completeness, Spec §FR-009, Q4, research R2]
- [x] CHK026 Is a start-up error that leaves the status 0 recorded as `diagnostic` severity 2 with `session_end` 0, in spec and contract? [Consistency, Spec §Edge Cases, events.md §diagnostic, exit-status.md]
- [ ] CHK027 Is a bound given for `message` length or for a diagnostic storm (one line per report, no coalescing)? Only "never cut" is stated. [Gap, Non-Functional, Spec §FR-006]

## Exit statuses

- [x] CHK028 Is there one table (name, number, meaning) with a single source, printed by `--help`, in the man page and in `session_end`, and compared by a test? [Completeness, Spec §FR-017, exit-status.md §The table, checks-and-tests `MachineInterface_DocPaths`]
- [x] CHK029 Do rows 0, 1 and 255 keep the meaning of PR #402's man page text, including `-q`, `ErrorHandler "abort"` and the start-up case? [Consistency, Spec §FR-018, Q2; read against `man/orender.1` on origin/master]
- [x] CHK030 Is the precedence of a signal over an earlier error (Q15) and of 255 over 0 written once, with the same wording in spec, contract, research R13 and data-model's `finalExitStatus`? [Consistency, Spec §Q15, exit-status.md §Table, research R13, data-model §5]
- [x] CHK031 Is the case "refused or aborted frame and every display failing end in 255; `frame_end` tells them apart" stated in User Story 3, FR-018 and the contract? [Consistency, Spec §Q2, §FR-018, exit-status.md]
- [x] CHK032 Are the new usage errors listed with status 1, a message on stderr and "also with `-q`"? [Completeness, exit-status.md §Errors of the new options]
- [ ] CHK033 Does FR-019 list every usage error the contract lists? `--json` without `--capabilities` and `--capabilities` with `--events` are only in exit-status.md. [Consistency, Spec §FR-019 vs exit-status.md §Errors]
- [ ] CHK034 Is the exit status of a signal that arrives after all work is done but before the process ends specified (render complete, `session_end` possibly already written)? Precedence says "before the status was decided"; the decision point is not defined. [Gap, exit-status.md §Precedence, Spec §FR-020]
- [ ] CHK035 Are signals during `--capabilities`, `sloinfo --json`, and during start-up before the RIB is read (connecting to render servers) addressed? FR-020 says the handlers are installed "in every run"; the edge cases cover only reading the RIB and frames. [Gap, Edge Case, Spec §FR-020]
- [ ] CHK036 Does FR-020's "the handlers do no more than set a process cancel flag" agree with the second-signal rule (`_exit(128+n)` in the handler, research R17)? [Conflict, Spec §FR-020 vs research R17]
- [x] CHK037 Is the unreadable-RIB case (M6: flex's `exit(2)` becomes a severe error, 255) described with its cause and its effect on `session_end`? [Completeness, Spec §FR-018, M6, research R4]
- [ ] CHK038 Is it recorded that #373's fix (on master) changed a status without an option: a stray RIB character now ends in 255 where it used to end in 0? The spec's baseline table and PR #402's text predate it. [Gap, see #373 section of the report; NEWS entry 2026-12-21]
- [x] CHK039 Is the `sloinfo` exit rule (0 when every file is `found`, else 1, nothing on stderr for a failed file) stated the same in spec Q10, FR-021 scenario 3 and the contract? [Consistency, Spec §Q10, sloinfo-json.md]

## Cancellation

- [x] CHK040 Are the cancel steps ordered and complete (first signal records; displays finish; data files not written, unfinished deep shadow deleted; `frame_end` `cancelled`; no later frame; `session_end`; 128+n; second signal ends at once)? [Completeness, Spec §FR-020, exit-status.md §Cancellation, research R7, R19]
- [x] CHK041 Is the reason `HIDER_BREAK` cannot be the cancel flag stated with evidence (cleared in `beginFrame()`, set on normal completion)? [Clarity, Spec §FR-020, research R7]
- [x] CHK042 Are inherited-ignored dispositions (M2), the render server (M3), `-c` children and `-P:N` parents addressed, each with one rule? [Coverage, Spec §M2, M3, exit-status.md §Cancellation table, research R18]
- [x] CHK043 Is the latency of the first signal explicitly left unpromised, with its causes named, rather than silently unspecified? [Clarity, exit-status.md §Cancellation, plan §Risks]
- [ ] CHK044 Is any success criterion written for cancellation behaviour beyond the status (displays finished, `cancelled` frame status, no data files, a cut frame distinguished from a finished one)? SC-005 covers the number only; the behaviours rest on test names, not criteria. [Measurability, Spec §SC-005 vs §FR-020]
- [ ] CHK045 Does the test plan name both 130 and 143 for SC-005? `MachineInterface_CancelFrame_<hider>` says "130 or 143". [Measurability, checks-and-tests.md vs Spec §SC-005]
- [x] CHK046 Is the "frame whose work was already done when the signal came is `complete`" rule stated, so the status is not decided by timing alone? [Clarity, exit-status.md §Cancellation 4, research R7]

## Capabilities output

- [x] CHK047 Does every field of the report name its source (registry, macro, library query, `COptions`, headers), and is "no hand-kept list" stated as a requirement? [Completeness, Spec §FR-014, FR-015, capabilities.md table, research R12]
- [x] CHK048 Is the display-module probe defined for each outcome (`ok`, `unversioned`, `unsupported`, `load-failed`), for non-display `.dsply` files, for names mapped to the `file` driver, and for "first file of a name wins"? [Coverage, capabilities.md §Rules, research R11]
- [x] CHK049 Is the no-session rule (FR-016) consistent with the M4 decision to report defaults and name `.orenderrc` without parsing it? [Consistency, Spec §FR-016, M4, capabilities.md `rcFile`]
- [x] CHK050 Do the capabilities schema's required fields equal the contract table's always-present fields (`rcFile` optional, `displays.version` optional)? [Consistency, capabilities.schema.json vs capabilities.md]
- [ ] CHK051 Is "shader formats ... in order of preference" defined? The contract says so; the shader-format precedence has three layers (attribute, option, default) and the report has no such context. [Ambiguity, capabilities.md `shaderFormats`, CLAUDE.md shader format precedence]
- [ ] CHK052 Is the output on stdout of a loaded display module's initialiser handled? `--capabilities --json` prints one object on stdout, the contract tests stderr silence only, and a module may print on stdout. [Gap, Edge Case, capabilities.md §Displays, checks-and-tests `MachineInterface_CapabilitiesDisplays`]
- [ ] CHK053 Is the behaviour for an unreadable display-path directory or a missing `ORENDERHOME` stated? Only a module that fails to load has a row. [Gap, Edge Case, capabilities.md §Displays]
- [ ] CHK054 Is M4's `rcFile` (and FR-016's "no `RiBegin`") covered by a test row? None of the capability tests names `rcFile` or an `.orenderrc` fixture. [Coverage, checks-and-tests.md vs Spec §M4]
- [x] CHK055 Is the registration-outside-the-core case (test double) covered in the user story, FR-015, SC-006 and the test list? [Traceability, Spec §US2, FR-015, SC-006, `MachineInterface_Capabilities`]

## sloinfo JSON

- [x] CHK056 Is the object shape (`status`, `format`, versions, `usedParameters`, `hasJitEntry`, per-parameter fields) given with presence rules per format, and "absent, never invented" applied to every optional field? [Completeness, Spec §FR-021, sloinfo-json.md, research R14]
- [x] CHK057 Are non-finite floats, `locals`, UI hints and the unpublished enumerator number each settled? [Clarity, sloinfo-json.md, Spec §FR-023]
- [x] CHK058 Are failure cases defined: not found, no metadata, `.slo` in a JIT-less build, several files with one bad? [Coverage, Spec §Edge Cases, §US4.3, sloinfo-json.md]
- [ ] CHK059 Does the schema enforce the "present: `found`" rows? `sloinfo.schema.json` requires only `type`, `schema`, `file`, `status`; a `found` object with no `name` or `parameters` validates, although the schema subset has `oneOf`. [Measurability, sloinfo.schema.json vs sloinfo-json.md]
- [ ] CHK060 Is the output for no file argument in an empty directory defined (empty array, exit status)? [Gap, Edge Case, sloinfo-json.md, research R14]
- [x] CHK061 Is "equal to the metadata API, field for field, 138 shaders, both formats" measurable as written, with a mutation named? [Measurability, Spec §FR-022, SC-007, `Sloinfo_JsonEqualsApi`]
- [x] CHK062 Is the later spec 044 extension (struct and array fields) handled as a MINOR addition, with unknown fields permitted by the schema? [Consistency, Spec §FR-025, §Likely overlap, sloinfo.schema.json]

## Inertness and byte-identity

- [x] CHK063 Is "byte-identical with none of the new options" stated for images, files, keys, stdout and stderr, with `--help` as the one named exception? [Clarity, Spec §FR-001, FR-024, SC-003]
- [ ] CHK064 Does FR-001 list the changes that happen with no option? M6 (status 2 to 255 and a new message), Q17/M2 (Ctrl-C now finishes displays), the PNG close fix (an aborted frame no longer calls `abort()`), the deep shadow index initialisation and `numRenderedBuckets` becoming atomic are real no-option changes, yet FR-001 and SC-003 claim equality without exceptions. [Conflict, Spec §FR-001, §SC-003 vs §M6, §Q17, plan R10, research R7, R10]
- [ ] CHK065 Is the stdout/stderr identity check measurable where the recorded text is masked? `MachineInterface_InertText` masks time- and memory-dependent numbers; the criterion does not say which bytes are exempt. [Measurability, checks-and-tests `MachineInterface_InertText` vs Spec §SC-003]
- [x] CHK066 Is independence of rendering from events stated and tested (no thread, key, bucket order or output byte depends on them; five scenes at 1 and 4 threads)? [Coverage, Spec §FR-002, `MachineInterface_SameImage`]
- [x] CHK067 Is the "`-t` and `-p` print nothing without `-x 3`" finding recorded, and are Q5's independence and the test setup reconciled with it? [Consistency, research R6, Spec §Q5]
- [x] CHK068 Are no-dependency, no-plug-in-interface-change and no-services-step stated with the allowance for a MINOR services step if needed? [Completeness, Spec §FR-003, FR-028, plan §Constraints]

## Failure and edge cases of the stream

- [x] CHK069 Are the destination failures (unopenable, closed pipe, full disk, `SIGPIPE`) given one rule: render and status unchanged, one stderr message, later events dropped? [Coverage, Spec §Q9, FR-012, research R5, `MachineInterface_Destinations`]
- [x] CHK070 Is the severe-error exit path covered (main thread, render thread, `ErrorHandler "abort"`) with one final `session_end` and the exits no `atexit` function can see (second signal, crash) named as uncovered? [Coverage, Spec §Edge Cases, research R4, events.md §Order]
- [x] CHK071 Is the interaction with the statistics signals (`SIGHUP`, `SIGINFO`) and the writer's lock specified, with a test? [Coverage, research R5, data-model §5, `MachineInterface_StatsSignal`]
- [x] CHK072 Is a forked child barred from writing events, and the descriptor made non-inheritable, with a test? [Coverage, Spec §Q12, research R4, R5, `MachineInterface_NoChildEvents`]
- [ ] CHK073 Are the permissions and overwrite rules for an events file path stated (mode, symlinks, truncating an existing file such as an output image)? The contract says only "created or truncated". [Gap, events.md §Destination]

## Consistency of spec, plan, contracts and schemas

- [x] CHK074 Do the event kinds, field names and enums of events.schema.json match events.md (including nullable `frame`, closed `severity` and `frame_end.status` enums and the reserved `job`)? [Consistency, events.schema.json vs events.md]
- [x] CHK075 Does `session.build` use one shape in events.md, events.schema.json and capabilities.md? [Consistency]
- [x] CHK076 Does the schema checker's keyword subset (type, required, properties, items, enum, const, oneOf) cover every keyword the three schema files use? [Consistency, events.md §Schema files vs the three `.schema.json`]
- [x] CHK077 Are the 14 clarify answers and M1 to M6 each present in a requirement and each mapped to a test or an explicit "no test" reason? [Traceability, Spec §Clarifications, checks-and-tests.md]
- [ ] CHK078 Does M6 (a damaged compressed RIB gives 255) have a test row? `MachineInterface_ExitStatus` lists success, parse error, refused frame, every display failing, abort, `-q`, start-up error; no unreadable-RIB case. [Coverage, checks-and-tests.md vs Spec §M6, FR-018]
- [ ] CHK079 Does the plan's phase table put each requirement in the phase that builds it? Phase 4 lists FR-017 to FR-019, but `--events` usage errors and its `--help` line arrive in phase 7 (checks-and-tests §Timing). [Consistency, plan §Phases vs checks-and-tests.md §Timing]
- [ ] CHK080 Does the spec header still describe the document state? "Draft (specify and clarify done; plan next)" while plan, research and contracts exist. [Consistency, Spec §Status]
- [ ] CHK081 Do the documents match master after #373 and PR #402 merged? See the #373 comparison in the report: "PR #402 is open", "#373 still open", "merges after #402", the plan's late-#402 branch, `Out of scope`'s "dead `error` rule", the `1.0.0-dev.3` example and rib.y line references. [Consistency, Spec §Assumptions, §Dependencies, §Out of scope, §What moved; plan §Phases; events.md §Example; research R4, R15]
- [ ] CHK082 Is it stated whether this spec raises the version marker (`OPENRENDER_VERSION_PRERELEASE`)? DEVELOPMENT_PROCESS.md says the PR the Blender add-on must pin bumps it, and #416 already said 067's stream is why; the spec and plan are silent. [Gap, DEVELOPMENT_PROCESS.md §Version marker, Spec §Dependencies]

## Acceptance criteria quality

- [x] CHK083 Are SC-001, SC-006, SC-007 and SC-009 each objectively checkable (a count, a comparison, a status) with a named test? [Measurability, Spec §SC-001, SC-006, SC-007, SC-009]
- [ ] CHK084 Is "over repeated runs" in SC-002 quantified? The test contract says 20 runs; the criterion does not. [Measurability, Spec §SC-002 vs checks-and-tests `MachineInterface_Interleave`]
- [ ] CHK085 Is "the table's cases tried" in SC-004 defined? No table of cases is named; the test uses "a corpus of scenes". [Ambiguity, Spec §SC-004]
- [x] CHK086 Is each user story's independent test traceable to a test row or a quickstart step? [Traceability, Spec §US1 to US5, checks-and-tests.md, quickstart.md]

## Dependencies and assumptions

- [x] CHK087 Are the dependencies on specs 030, 033, 034, 035, 037, 043 and the blocking of 069 and 070 recorded, with the overlap with 063 and 044 and the mitigation (one accessor, MINOR fields)? [Completeness, Spec §Dependencies, §Likely overlap, plan §Risks]
- [x] CHK088 Is the architecture claim (no new domain edge, Consumers only, Infra flags) checked against the domain table, with the touched domains listed? [Consistency, Spec §FR-027, plan §Constitution Check]
- [x] CHK089 Are the first-implement measurements (R20) listed for every fact a run alone can settle? [Completeness, research R20, plan §Risks]

## Notes

- Items pass at `[x]` only where the section named was read and agrees. Open items need a maintainer decision or a document edit by the owning stage; this checklist edits none.
- `requirements.md` was left as it is.
