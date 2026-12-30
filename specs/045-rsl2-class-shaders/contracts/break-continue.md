# Contract: `break` and `continue` (User Story 9, FR-036 to FR-040)

RISpec 3.2 section 13.2 counts `for` and `while` as loop levels and says nothing about `illuminance`, `illuminate`, `solar` or `gather`; the 3.3 drafts and the PRMan 14 notes add nothing
(checked 2026-12-29; spec section "What RISpec 3.2 and the 3.3 drafts say"). Rows marked "extension" are openRender's definition, written as such in the guide. The numbers are the
bug-fix session's measurements on master `b534bf37` and are re-measured in phase 1 (and again when the full #444 case list arrives).

## Meaning

| Innermost enclosing construct of the statement | `break` / `continue` (no number) | `break N` / `continue N` |
|---|---|---|
| `for`, `while` | RISpec 3.2: leave / next pass of that loop | N counts `for` and `while` only; a light construct between is a compile error (below) |
| `illuminance` (extension) | `continue`: skip the rest of the body for this light, go to the next light. `break`: end the loop over the lights. Neither touches an enclosing `for` or `while`. A lane that takes it is masked off for the rest of the body, no other lane is, with a varying or a uniform condition | not a level; see "through a light construct" |
| `illuminate`, `solar` (extension) | End the block at the statement and keep the sample made so far (`L`, `Cl` as they are). Never leaves an enclosing loop, never drops the sample | as above |
| `gather` | Not a construct for these statements: acts on the enclosing `for` or `while` as today | `gather` is not counted as a level |

## Through a light construct: one compile error per statement

A `break N` or `continue N` whose `N` would have to leave an `illuminance`, `illuminate` or `solar` to reach the `for` or `while` it names is refused at compile time, in `.rslo` and `.slo`
alike, at the statement's file and line:

`break N (continue N) would leave an illuminance (illuminate, solar) block; only for and while loops are levels (RISpec 3.2 section 13.2), so this is not defined`

Category `language`. `gather` does not appear in this error (it is not a construct for the statement); `break 2` with a single `for` around a `gather` is the existing "beyond the enclosing
loops" error. The compiler's loop frame for `illuminance` and the count `leavesLoopUnderVarying` makes (`rslo.y` ~1685, ~2089, ~2326; `expression.cpp`) are the places that change; a
"light construct" frame replaces the loop frame and counts as no level.

## The language marker (Q26)

A plain `break` or `continue` inside `illuminance`, `illuminate` or `solar` is openRender's extension, so an object that uses one carries the marker "2.0" (`#!format 2.0` in a `.rslo`, the
`openrender.shader.format` node in a `.slo`) and keeps its format minor (`.rslo` 2.1.0, `.slo` 2.3.0): a renderer that cannot run RSL 2 refuses it with the marker's text. An object that has no such
statement keeps "1.0" and its bytes. `Rsl2Class_BreakContinueMarker` pins both (a probe with the statement is "2.0" in both formats; the 138 shaders and a probe with a plain `break` in a `for` stay "1.0").

## What the runtime must do

- **Interpreter**: a plain statement in `illuminance` jumps to the loop's own continue or break label, with the lane-mask update of a varying condition; in `illuminate` and `solar` it jumps to
  the construct's end label with the sample kept. No "Break target not found" runtime error remains.
- **JIT**: the same labels in the emitter, never an emit-time refusal; the `.slo` result equals the `.rslo` result for every probe.

## Evidence

- One probe per row above and per acceptance scenario of User Story 9 (1 to 8), each under both formats on three hiders where it renders, hand-computed pairs written in the probe.
- One probe per case of the bug-fix session's #444 list (when it arrives), including `break 3` through `for`/`illuminance`/`for`.
- A `gather` body with rays that hit, in both formats (the new test of FR-040).
- Mutation: restore the `illuminance` loop frame in the compiler; the probes of scenarios 1 to 3 must fail. Mutation: make the `.slo` emitter jump to the wrong label; scenario 4 must fail.
- Bytes: a shader with no `break` and no `continue` in a light construct compiles to the same bytes (`Compiler_Bytes137`, `Shaders_BytesUnchanged`); no shipped or probe shader has one.
