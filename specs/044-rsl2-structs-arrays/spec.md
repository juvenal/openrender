# Feature Specification: RSL 2.0 Layer 1: Structs and Resizable Arrays

**Feature Branch**: `044-rsl2-structs-arrays`
**Created**: 2026-12-20
**Status**: Draft (clarified 2026-12-20)
**Input**: Spec 044 of the PBR/OSL plan (layer L9), GitHub #83 ("Spec 044: RSL 2.0 layer 1 — structs and resizable arrays"), decisions D11 and D12 (`DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md`), spec 043's RSL 2.0 construct list (`specs/043-compiler-library/plan.md` O-6, `research.md` R16). Issue #83 says only: "Structs and resizable arrays, Pixar RSL 2.0 semantics. Interpreter first, then JIT, with JIT/interpreter parity tests. Existing RSL compiles unchanged; parity tests pass on both backends. It must hold the 022 architecture allowlist: no new allowlist lines."

## Clarifications

### Session 2026-12-20 (coordinator briefing, before specify)

- Specs 063 (hider frame value) and 067 (machine interface, including `sloinfo --json`) run in parallel with this one; the likely shared files are named at the end.
- The starting tree is master `f35d5193`. "Existing RSL compiles unchanged" is measured against the master this spec merges with, not against today's hashes (see Related issues: #157 is expected to move two `.slo` hashes first).
- The claim in CLAUDE.md gotcha 51 that "spec 044 rewrites the parser and removes the lock" is not in issue #83. It comes from a recorded clarify answer of spec 043, traced below; Q1 asked the maintainer to confirm or change it, and the answer is in the next session.

### Session 2026-12-20 (maintainer answers to the plan's questions)

The maintainer accepted the recommendation of each of M1 to M6 (the table under "Settled questions" holds the answers), and named the repository's copy of the RISpec 3.3 draft as the reference for RSL 2.0 definitions and samples. That copy was searched again for this spec:

- **Arrays** are defined there (sections 11 and 15, and "What's New in RSL"); the array rules of 044 follow it except where a row below says otherwise.
- **Structs are not defined there.** The word appears only in C and C++ code of the application notes. The struct rules of 044 therefore rest on the answers Q2, Q3 and Q5 and stay marked (U) in `contracts/language.md`.
- Structs: the rules below are openRender's own until they are reconciled with Pixar's 'Structs in RSL' (June 2009) and the PRMan 14 and 15 release notes, which are being added to the Pixar references; the reconciliation is pending and may change this spec's struct requirements.

The maintainer also answered the checklist's questions (2026-12-20), accepting each recommendation:

- Whole-array `==` and `!=` are allowed in RSL 2.0 code, as the 3.3 draft allows (section 11); arrays of different lengths compare not equal. RSL 1 code keeps RISpec 3.2's rule. This replaces the comparison half of Q4.
- The array initialisers `{0}` and `{a, b, ...}` of the 3.3 draft ("What's New in RSL", 13.0), which fill a whole declared array, are not in 044; they go to a follow-up issue #411. `T a[] = {x, y}` (FR-007) is not affected.
- `T a[n]` with `n` computed at run time: an `n` that rounds down to 0 gives an empty array; a negative `n` or one over the limit gives one error record per shader and an empty array; a constant `T a[0]` or `T a[-1]` stays a compile error.
- `reserve(a, 0)` on a non-empty array does nothing.
- One array passed to two formals of one call, one of which resizes it: both formals see the change, because arrays are passed by reference.

The maintainer accepted three more recommendations on the comparison (2026-12-20):

- In RSL 1 code, whole-array `==` and `!=` are handled as M1 handles `b = a`: the bytes stay, the compiler warns, and the fix goes into #405.
- Under `-std=rsl2`, an RSL 1 source that uses whole-array `==` or `!=` counts as a layer-1 use and stamps the object, as `b = a` does.
- Comparing resizable arrays at run time is one whole-batch instruction per element kind, like the copy instructions, with one body shared by the interpreter and the JIT.

| RISpec 3.3 draft | 044 |
|---|---|
| Whole arrays can be compared for equality (section 11) | allowed in RSL 2.0 code; arrays of different lengths compare not equal; in RSL 1 code the bytes stay and the compiler warns, as for `b = a` (M1, #405) (checklist answers, 2026-12-20) |
| Array initialisers `{0}` and `{a, b, ...}` that fill a whole declared array ("What's New in RSL", 13.0) | not in 044; follow-up issue #411 |
| A shader parameter may have an unspecified length, with an empty default (section 11) | not added; #409 (M6) |
| Message passing resizes the result array; a plug-in (DSO) function may take a resizable array; `getlights` returns one (section 11) | refused or absent; #410 (Q7) |
| Every builtin that takes a fixed array takes a resizable one (section 11) | `spline` refused; #410 (M5) |
| Every array access is checked (section 11) | only in objects that use a layer-1 construct; #406 for RSL 1 (M2) |
| A fixed array given to a resizing function is often, not always, caught at compile time (section 11) | always at compile time (FR-009) |
| No limit on the length | 4,096 elements (M4) |
| The six array functions are ordinary builtins (section 15) | only at the RSL 2.0 level, and a user function of the same name wins (FR-014) |
| Nested returns, short-circuit operators, parameters without `extern` ("What's New in RSL") | not in 044 (Q9). The draft's guard `i < arraylength(a) && a[i] != 0` evaluates both sides here, so it reports the index error; write a nested `if` |
| Nothing is said about a length change under varying control flow | openRender's own rule (Q8, M3) |

### Session 2026-12-20 (maintainer answers)

- Q1 (parser rewrite and compile lock) → **a targeted rework.** The maintainer: "I'm not sure if we should keep the current parser. I think that we need to rework areas that are required for RSL 2, but no need to rewrite something that is already working. I think that it's more a review and rewrite of what is really needed." So the plan reviews the front end area by area, reworks each area that RSL 2.0 layer 1 needs and leaves the rest alone. It is neither a full rewrite nor a promise to keep every existing rule. The compile lock stays (removing it is a spec of its own). CLAUDE.md gotcha 51 and `COMPILER_LIBRARY.md` line 89 are amended by this spec; this answer replaces the sentence in spec 043's clarify answer that 044 rewrites the parser.
- Q2 → struct member functions, `this` and struct inheritance go to spec 045 with class shaders; 044 refuses them by name and keeps the grammar room.
- Q3 → return of a struct by value is accepted; a variable's `uniform` or `varying` qualifier applies to the members that declare none; no member initialisers, no initialiser lists, no struct equality; no resizable struct member. The first plan task re-checks these against Pixar's "Structs in RSL" note if it can be read.
- Q4 → whole-array assignment is allowed (resizing a resizable destination, equal length for a fixed one), as an extension of RISpec 3.2 section 11.6; whole-array comparison is not part of 044 and is refused with a record.
- Q5 → struct-typed shader parameters and outputs (and struct-typed `Pattern` outputs) are refused; `ShaderMetadata` gets no struct type.
- Q6 → option A: a layer-1-only source is detected as RSL 2.0; an object that uses a layer-1 construct carries the language stamp (a format MINOR step recorded only by such objects, filling `ShaderMetadata::languageVersion`); RSL 1 objects stay unstamped; `-std=rsl2` compiles an RSL 1 source as RSL 2.0 and stamps nothing the source does not use; `orRslcCapabilities` lists the RSL 2.0 layers that compile (compiler API MINOR step to 1.1.0 and a row in its version table); the refusal reads "not supported by this library version yet: a class shader (planned for spec 045)".
- Q7 → none of message passing into a resizable array, DSO shadeops with resizable arrays, or `getlights` is in 044; they are filed as follow-ups.
- Q8 → a documented limit on the length of a resizable array (the number is set at plan time from a measurement), one error record per shader at the limit, the array left unchanged; `push`, `pop`, `resize` and `reserve` under varying control flow are a compile error.
- Q9 → nested returns, short-circuit logical operators and the `extern` relaxation are not part of 044; the maintainer is asked to assign them. A bounds guard is written with a nested `if`; the guide records the idiom.
- Q10 → no "feature present" record beyond Q6's stamp and the format minor version.

## Measured starting point (2026-12-20, master `f35d5193`)

Method: static reading of the source, the 043 spec and the Pixar texts in the repository; no build, test or render was run. The plan stage re-measures.

- **Today RSL 2.0 is detected and refused.** `src/libshader/compiler/api/detect.cpp` keys on four token patterns: `struct` IDENT `{`, `class` IDENT `(` at file scope, `public`/`private` followed by a type keyword or `void`, and a resizable array local (`type name[]` followed by `;`, `=` or `,`, inside a function body). A compile of such a source is `OR_STATUS_UNSUPPORTED`, no object, one record of category `language`; `oshader -std=rsl2` on any source is refused the same way (`DEVNOTES_DETAILS/COMPILER_LIBRARY.md`, gotcha 51). The detector does not catch `S a[];` for a struct type `S`, a non-constant length such as `float C[1+n];`, a use of a struct type name, or a member access: it keys on definitions only.
- **Arrays today are RSL 1 arrays.** `rslo.y` knows fixed-length arrays and `name[]` only for shader parameters and function formals (`rslo.y:551-593`, `:772-786`, `:904-918`); element assignment goes through `CArrayAssignmentExpression` (`:1392`); there is no whole-array assignment path in the grammar's assignment rules (to be confirmed by a first plan task).
- **None of the new builtins exist.** A search of `src/` and `shaders/` finds no `arraylength`, `resize`, `push`, `pop`, `reserve` or `capacity` in the compiler tables or the engine. `arraylength` is documented by Pixar in the RISpec 3.3 draft (section 11) but is absent from RISpec 3.2. Spec 043 deliberately did not key detection on these names, because RSL 1 code may define functions with them (`tests/rslcompile/fixtures/rsl2/nm-user-functions.sl` is that guard).
- **The compiler pipeline** is the Bison/Flex parser (`rslo.y`, `rslo.l`, 2909 lines), `expression.cpp` (3240 lines), the IR builder, the passes (`passDCE`, `passConstFold`, `passCSE`, `passUniformLifting`, with `irOperandOutputs()` as the shared list of operand-written outputs), then two emitters (`rsloEmitter.cpp`, `llvmEmitter.cpp`). The engine side has the `.rslo` loader and interpreter (`libshader/shading`) and the JIT loader. The builtin tables are generated (`builtinTables.cpp`, gotcha 32) and a drift test compares them with the engine's.
- **The front end as it is (static reading, to be re-measured by the plan's review).** Types are an int bit mask (`SLC_*`, `rslo.h`), and a variable has only a type and an item count, so it cannot name a struct type; `expression.cpp` has 337 lines that use `SLC_` constants and `rslo.y` 100. Declarations have three separate rule sets: function formals (`rslo.y` about 536-600), shader parameters (about 742-810) and locals (about 839-940); a local accepts only `name[constant]`. `SL_DOT` is used once in the grammar (about line 2094), as the dot product, so member access needs the same character. Assignment targets are an identifier or `identifier[expression]` (about 1354-1650, the update operators included). The actions build typed expression trees while parsing, and functions are inlined and must be defined before use.
- **One compile lock.** `libRSLCompile` serialises preprocess, parse, IR build and `.rslo` emission with one internal lock because the parser and preprocessor keep process-wide state (gotcha 51, `COMPILER_LIBRARY.md` "Concurrency").
- **Metadata has a language field nothing fills.** `ShaderMetadata` has a `languageVersion` member that neither format records (043 spec, "language level is not recorded anywhere yet"). 043's clarify answer deferred the D12 language stamp to this spec and kept RSL 1 objects unstamped so that no shipped byte moves.
- **Byte guards.** `Compiler_Bytes137` and `Shaders_BytesUnchanged` pin the bytes of all 138 shaders (59 shipped, 79 test) in both formats; `ShaderCompilerImmutability`, `Compiler_MetadataEqualsReader`, `Sloinfo_Output137` and `ShaderMetadata_Shipped` pin the rest. A new `.sl` in `shaders/` or `tests/shaders/probes/` moves the count 138 in five checks (CLAUDE.md, "shaders/ is the shipped library only"); spec 034 kept its test shaders in a suite directory for that reason (`tests/networks/shaders/`).

### Where the "044 rewrites the parser and removes the lock" commitment comes from

1. Spec 043, `spec.md`, clarify session 2026-11-23, answer to Q3: "The parser is not made re-entrant now; spec 044 rewrites it (FR-020)."
2. 043 FR-020 ("the preprocessor and the parser are NOT made re-entrant here (spec 044 rewrites the parser)") and D-spec-6 ("the parser is rewritten by spec 044 anyway").
3. From there it was copied into 043's `claude-md-draft.md`, then into CLAUDE.md gotcha 51 ("Spec 044 rewrites the parser and removes the lock") and `DEVNOTES_DETAILS/COMPILER_LIBRARY.md` line 89 ("Spec 044 rewrites the parser; the lock goes with it").
4. It is **not** in issue #83, in decisions D1 to D30, in the plan's brief rows, or in the RISpec. The maintainer settled it on 2026-12-20 (Q1): a targeted rework of the front end, not a full rewrite, and the lock stays. Gotcha 51 and `COMPILER_LIBRARY.md` line 89 therefore change, and both are touched files of this spec.

## What the sources say, and where this spec goes past RISpec 3.2

- **RISpec 3.2 section 11.6 (Arrays)** defines one-dimensional arrays of the basic types, with fixed, compile-time lengths for locals ("arrays can be of indeterminate length for shader instance variable and function formal parameter declarations"), and says arrays are not atomic: whole-array assignment and whole-array comparison are not allowed. It has no `arraylength`, no resizing and no structs.
- **Pixar's RSL 2.0 material** (the RISpec 3.3 draft, section 11, and the "What's New in RSL" application note, March 2007, read in the repository's local copy of Pixar's text) says the opposite on those points for the new constructs: a local array declared with an unspecified or non-constant length is resizable; `arraylength`, `resize`, `push`, `pop`, `reserve` and `capacity` exist; assigning an array resizes the destination; arrays of equal type and length can be assigned and compared. Structs (PRMan 14) are described only by Pixar pages that this stage could not read (see "Sources and unverified points").
- **How this spec reconciles them.** RSL 1 behaviour is unchanged: every RSL 1 source compiles as before, and where RISpec 3.2 forbids something in RSL 1 it stays forbidden unless the source uses an RSL 2.0 construct. The new constructs are an RSL 2.0 extension under D11 ("RSL 2.0 = Pixar's RSL 2.0, a superset of RSL"). The places where the extension reaches an RSL 1-looking statement are whole-array assignment (allowed, Q4) and whole-array `==` and `!=` (allowed in RSL 2.0 code, the checklist answer of 2026-12-20); in RSL 1 code both keep today's bytes and the compiler warns (M1, #405).

## What is accepted and what is still refused

| Construct | After 044 | Where it goes |
|---|---|---|
| `struct` definition (members of basic types, fixed-length arrays, earlier structs) | accepted | 044 |
| Struct locals, struct function formals (input and `output`), member access `s.m`, nested members, whole-struct assignment | accepted | 044 |
| Struct returned from a function | accepted (Q3) | 044 |
| Arrays of structs, struct members that are fixed-length arrays | accepted | 044 |
| Resizable array locals: `T a[]`, `T a[] = {...}`, `T a[n]` with a non-constant `n` | accepted | 044 |
| `arraylength`, `resize`, `push`, `pop`, `reserve`, `capacity` | accepted (new builtins) | 044 |
| Assignment that resizes a resizable destination | accepted | 044 |
| Whole-array assignment (resizing a resizable destination; equal lengths for fixed ones) | accepted (Q4) | 044 |
| Whole-array `==` and `!=` (arrays of different lengths compare not equal) | accepted in RSL 2.0 code; in RSL 1 code the bytes stay and the compiler warns (M1, #405) | 044 |
| Array initialisers `{0}` and `{a, b, ...}` that fill a whole declared array | not part of 044 | follow-up issue #411 |
| `c ? s : t` on structs or whole arrays | refused | later spec if wanted |
| A layer-1 construct in the default of a shader parameter | refused | later spec if wanted |
| Resizable array as a function actual for an unspecified-length formal | accepted | 044 |
| Struct member functions, `this`, struct inheritance | refused (Q2) | 045 |
| Struct-typed shader parameters and outputs | refused (Q5) | later spec if wanted |
| A resizable struct member (a struct holding `T m[]`), struct member initialisers, initialiser lists, struct equality | refused (Q3) | later spec if wanted |
| `surface("A", A)` message passing into a resizable array | refused (Q7) | follow-up issue |
| `class` shaders, `public`/`private` methods, `construct`/`begin` and the pipeline methods | refused | 045 |
| `Shader` statement, `getshader`, method calls across shaders, arrow operator | refused | 046 |
| Plausible shading (`__radiancesample`, `generateSamples`/`evaluateSamples`) | refused | 047 |
| `closure color` | refused | 036 |
| Nested returns, short-circuit logical operators, shader parameters without `extern` | not part of 044 (Q9) | unassigned; the maintainer is asked to assign them |
| `getlights`, DSO shadeops taking or returning resizable arrays | not part of 044 (Q7) | follow-up issue |

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A shader author groups related values in a struct (Priority: P1)

A shader author defines `struct` types, declares locals of those types, passes them to functions (including as `output`), assigns whole structs, nests structs and keeps small fixed arrays inside them, in a `surface`, `displacement`, `light`, `volume` or `imager` shader, and gets the same pixels from `.rslo` and `.slo`.

**Why this priority**: it is half of the issue's scope and the base of layers 2 to 4 (class members and method arguments are structs and arrays).

**Independent Test**: a set of probe shaders (a struct round trip, a struct passed to a function and returned, an array of structs, a struct with an array member, nested structs, uniform and varying members) compiled to both formats and rendered under the three camera hiders; the `.rslo` and `.slo` renders agree to the existing parity thresholds, and each probe also has a hand-computed expected value.

**Acceptance Scenarios**:

1. **Given** a shader that defines `struct pair { float a; float b; }` and sets `Ci` from `p.a + p.b`, **When** it is compiled, **Then** the compile succeeds in both formats, the result is not refused as RSL 2.0, and the rendered colour equals the hand-computed value.
2. **Given** a function that takes a struct as an `output` argument and fills it, **When** a shader calls it with a local struct, **Then** the local holds the filled values after the call in both backends.
3. **Given** a struct whose members have different uniform and varying storage, **When** one member is assigned a varying value inside a varying conditional, **Then** only the points that took the branch change and the uniform member is unchanged, in both backends.
4. **Given** two struct locals of one type, **When** one is assigned to the other and then a member of the source changes, **Then** the copy is unchanged (whole-struct assignment copies).

---

### User Story 2 - A shader author builds arrays whose length is known only at run time (Priority: P1)

A shader author declares an array local with an unspecified or non-constant length, grows it with `push` and `resize`, reads its length with `arraylength`, shrinks it with `pop`, and passes it to a function with an unspecified-length formal.

**Why this priority**: the other half of the issue; layer 4's sample generation and `getlights`-style code build on it.

**Independent Test**: probe shaders that fill an array in a loop and sum it, a function that pushes into an `output` array, and the length and capacity queries; each has a closed-form expected value and a `.rslo`/`.slo` parity comparison.

**Acceptance Scenarios**:

1. **Given** `float A[];` followed by three `push(A, x)` calls, **When** the shader reads `arraylength(A)`, **Then** the value is 3 and `A[2]` is the last pushed value.
2. **Given** `float B[] = {1,2}; float C[1+arraylength(B)];`, **When** the shader reads `arraylength(C)`, **Then** the value is 3.
3. **Given** a function `void fill(output float v[])` that calls `resize` or `push`, **When** it is called with a fixed-length array, **Then** the compile reports an error naming the array and the call, also when the array arrives through a formal (FR-009), and no object is written.
4. **Given** `pop` on an empty array, or an index at or past `arraylength`, **When** the shader runs, **Then** one error record per shader is reported, a read gives 0 (or an empty string) and a write stores nothing, in both backends, and rendering continues (FR-012).
5. **Given** `reserve(A, 100)` and then 100 pushes, **When** the shader runs, **Then** the length is 100 and the result is the same as without `reserve`; `capacity(A)` is at least 100.

---

### User Story 3 - Every existing shader compiles to the same bytes (Priority: P1)

Everything that compiles today compiles to the same `.rslo` and `.slo` bytes, loads, and renders the same pixels; a user function named `push`, `pop`, `resize`, `reserve`, `capacity` or `arraylength` in RSL 1 source still compiles and is the one called.

**Why this priority**: the issue's acceptance line, and the reason the byte guards exist.

**Independent Test**: the byte guards and the oracle against the master this spec merges with; a probe whose RSL 1 source defines `push`.

**Acceptance Scenarios**:

1. **Given** the 138 shaders, **When** they are compiled after 044, **Then** every `.rslo` and `.slo` equals the one the merge-base master produces (`Compiler_Bytes137`, `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`).
2. **Given** an RSL 1 shader that defines its own `float push(float x)`, **When** it compiles, **Then** it compiles unchanged and its call runs the user function (`nm-user-functions.sl`).
3. **Given** a source with no RSL 2.0 construct, **When** it compiles with `-std=auto`, **Then** the object carries no language stamp (Q6).
4. **Given** a front-end area that the plan reworked for a layer-1 need, **When** the 138 shaders are compiled after that area alone, **Then** their bytes equal the merge-base master's (FR-030).

---

### User Story 4 - The tools say what is accepted and what is not yet (Priority: P2)

A person or program that feeds `oshader` or `libRSLCompile` an RSL 2.0 source learns the language level it was detected as, whether this build compiles it, and, for a construct that is still refused, which construct, on which line, and which spec is expected to add it.

**Why this priority**: 043 built detection and refusal as the seam for this spec; leaving them stale would make a struct source both accepted and "not supported".

**Independent Test**: the language fixtures (`tests/rslcompile/fixtures/rsl2/`) and the capability query.

**Acceptance Scenarios**:

1. **Given** `struct.sl` and `resizable.sl`, **When** they compile, **Then** the status is `OK` and an object exists; **When** `class.sl` and `method.sl` compile, **Then** the status is `UNSUPPORTED`, no object, one `language` record naming the construct and the line.
2. **Given** `oshader -std=rsl2` on an RSL 1 source, **When** it runs, **Then** it compiles it as RSL 2.0, stamps nothing the source does not use, and its help says so (Q6).
3. **Given** a program that asks the library what it can do, **When** it reads the capabilities, **Then** it learns that layer-1 RSL 2.0 constructs compile and class shaders do not (compiler API 1.1.0).
4. **Given** a class shader, **When** it compiles, **Then** the record reads "not supported by this library version yet: a class shader (planned for spec 045)" with the file and line.

---

### User Story 5 - The shading runtime library and the renderer run the new objects (Priority: P2)

A host that uses `libRSLShade` loads a shader that uses structs or resizable arrays from a buffer, evaluates a batch and reads its outputs; `orender` renders a scene whose shader uses them, interpreter and JIT.

**Why this priority**: an object nobody can run is not a feature; spec 052's library loads the objects the engine loads.

**Independent Test**: a `libRSLShade` load, a batch evaluation and an `orender` render of the probe shaders.

**Acceptance Scenarios**:

1. **Given** a probe shader that sums a pushed array, **When** it is loaded through `libRSLShade` and evaluated, **Then** its output equals the engine's own result and the hand-computed value.
2. **Given** the same shader bound with `Surface` in a RIB scene, **When** it renders with `Option "shaderformat"` set to `rslo` and to `slo`, **Then** the images agree within the parity thresholds and are identical at `-t:1` and `-t:4`.

---

### Edge Cases

- A struct defined in an included header (`#line` mapping, the `include-struct.sl` fixture) is accepted and its errors are reported at the header's file and line.
- A struct defined after its first use, a struct containing itself (directly or through an array), a duplicate definition, a duplicate member name, a struct with no member, and a struct name that equals a variable or function name: each is an error naming the construct and the line, never a crash.
- A member access on a non-struct, an unknown member, assigning a struct to a different struct type, and assigning a struct to a basic type: each is an error.
- A struct local that is read before any member is written: undefined contents, as for any RSL local; the compiler may warn.
- `T a[n]` with `n` computed at run time: an `n` that rounds down to 0 gives an empty array; a negative `n` or one over the limit reports one error record per shader and gives an empty array; a constant `T a[0]` or `T a[-1]` stays a compile error.
- `resize` with a negative, zero or fractional length, with a non-uniform length, or beyond the documented limit: a varying length is a compile error; at the limit one error record per shader is reported and the array is left unchanged (Q8); the plan fixes the exact outcome for a negative or fractional length.
- `push`, `pop`, `resize` or `reserve` inside a varying conditional or loop, on an array declared outside it: a compile error (Q8, M3), because the length is uniform while the condition is varying. A guard such as `i < arraylength(a) && a[i] != 0` is written with a nested `if` (Q9).
- Whole-array `==` and `!=` in RSL 2.0 code: arrays of different lengths compare not equal; arrays of equal length compare element by element. In RSL 1 code a whole-array comparison keeps its bytes and the compiler warns, as for `b = a` (M1, #405); under `-std=rsl2` it is a layer-1 use and stamps the object.
- A struct initialiser list: an error naming the construct (Q3).
- An array initialiser `{0}` or `{a, b, ...}` that fills a whole declared array: not part of 044 (follow-up issue #411).
- `reserve(a, 0)` on a non-empty array: nothing changes, neither the length nor the capacity.
- An array of structs whose members include arrays, `arraylength` of a member array, and `arraylength` of a function formal or shader parameter array.
- A resizable array whose length is read after a function that resized it through an `output` formal (the caller's array changes).
- Passing the same array to two formals of one call (aliasing) when one is resized: arrays are passed by reference, so both formals see the change.
- A struct member or an array element used as the first argument of a void builtin (`fresnel`, `debug`, `printf`, `setcomp`, `setxcomp`, `setycomp`, `setzcomp`), and as the output operand of a message-passing builtin: the value is written (or read) like any local (see Related issues).
- Dead code: a struct member or array element that is assigned and never read must still be eliminated or kept consistently in both formats, and a member written through `output` must not be dropped.
- A very long array: the documented limit and its once-per-shader error record (Q8).
- A source that uses both RSL 2.0 layer-1 constructs and a class shader: refused for the class shader, naming it.

## Requirements *(mandatory)*

### Functional Requirements

**Language: structs**

- **FR-001**: The compiler MUST accept a `struct` definition at file scope (including in an included file), whose members are of the basic types (`float`, `string`, `color`, `point`, `vector`, `normal`, `matrix`), fixed-length arrays of them, or earlier-defined structs, each member with its own `uniform` or `varying` storage. Syntax details beyond this sentence are unverified against Pixar (see Sources) and are fixed at the plan stage from RISpec 3.2's grammar style and Pixar's text where it can be read.
- **FR-002**: The compiler MUST accept a variable of a struct type as a local, as a function formal (input, and `output`), and member access by `.` to any depth, as an rvalue and as an assignment target, and whole-struct assignment between variables of the same type, which copies every member.
- **FR-003**: A function MAY return a struct (Q3). For each member the uniform and varying rules of a scalar return apply (gotcha 5: one terminal `return` is the safe form; the rule for an early return of a narrower storage class is the existing one, applied per member).
- **FR-004**: Arrays of structs and struct members that are fixed-length arrays MUST work, including element and member access in any nesting, and `arraylength` of both.
- **FR-005**: A struct MUST NOT be a shader parameter or an output parameter of a shader (Q5). A struct member function, `this` and inheritance MUST be refused with a `language` record naming the construct and spec 045 (Q2). Members that are resizable arrays, member initialisers, initialiser lists and struct equality MUST be refused with a record naming the construct (Q3).
- **FR-006**: Uniform and varying behaviour of struct members MUST follow the member's declared storage and the RSL rules for assignment (a varying value into a uniform member is an error as for a variable). A `uniform` or `varying` qualifier on a struct variable applies to the members that declare no storage of their own (Q3).

**Language: resizable arrays and builtins**

- **FR-007**: The compiler MUST accept a local array variable declared with an unspecified length (`T a[];`, `T a[] = {...};`) or a non-constant uniform length (`T a[n];`) as a resizable array; a constant-length array stays fixed-length and unchanged. The element types are the basic types and structs. For `T a[n]` with `n` computed at run time, an `n` that rounds down to 0 gives an empty array, and a negative `n` or one over the limit (FR-015) reports one error record per shader and gives an empty array; a constant `T a[0]` or `T a[-1]` stays a compile error.
- **FR-008**: The compiler MUST provide `arraylength(a)` (uniform float, for fixed-length, resizable, formal and shader-parameter arrays), `resize(output a, uniform n)`, `push(output a, v)`, `pop(output a)` (returns the last element), `reserve(output a, uniform n)` and `capacity(a)` (uniform float; the length for a fixed-length array), with the semantics of Pixar's text: the length is uniform; growing leaves new elements uninitialised; `pop` and shrinking keep the capacity; setting the length to zero reclaims the storage; `reserve(a, 0)` on a non-empty array does nothing.
- **FR-009**: `resize`, `push`, `pop` and `reserve` on a fixed-length array MUST be an error at compile time, also where the array arrives through a formal: functions are always inlined, so the declaration is always known. The error names the array and the call.
- **FR-010**: Assigning an array to a resizable array MUST resize the destination to the source's length. Assigning to a fixed-length array requires equal lengths. This extends RISpec 3.2 section 11.6, which forbids whole-array assignment, and the guide says so (Q4). In RSL 2.0 code whole-array `==` and `!=` MUST be accepted, as the 3.3 draft allows (section 11): arrays of different lengths compare not equal, arrays of equal length are equal when every element is. In RSL 1 code a whole-array comparison keeps its bytes and the compiler warns, as M1 does for `b = a`; the fix is #405. Under `-std=rsl2` a whole-array `==` or `!=` in an RSL 1 source is a layer-1 use and stamps the object (FR-020). At run time every RSL 2.0 whole-array comparison, of fixed or resizable arrays, is one whole-batch instruction per element kind, with one body shared by the interpreter and the JIT, like the copy instructions. The array initialisers `{0}` and `{a, b, ...}` that fill a whole declared array are not part of 044 (follow-up issue #411).
- **FR-011**: A function formal of unspecified length MUST accept a fixed-length or a resizable actual; a formal that is resized or pushed to MUST receive a resizable actual (FR-009). Arrays are passed by reference: when one array is the actual of two formals of one call and one formal resizes it, both formals see the change. A shader parameter is never resizable. openRender does not parse `name[]` for a shader parameter today, although RISpec 3.2 section 11.6 and the 3.3 draft allow it; 044 does not add it (M6, #409).
- **FR-012**: An index at or past the length, a negative index, and `pop` of an empty array MUST report one error record per shader and kind, in both backends, and rendering MUST continue: a read gives 0 or an empty string, a write stores nothing for that point. An index is rounded down before the check (RISpec 3.2 section 11.6), so -0.5 is -1 and an error. RSL arrays have no such check today, although RISpec 3.2 section 11.6 requires one, so 044 adds it for every array, fixed ones included, of an object that uses a layer-1 construct (M2). Objects of RSL 1 source are unchanged (#406).
- **FR-013**: The length of a resizable array is uniform. `push`, `pop`, `resize` and `reserve` MUST be a compile error naming the call and the line when a varying condition or loop lies between the array's declaration and the call (Q8, M3); an array declared inside the varying region may change length there; a whole-array assignment to a resizable array counts as a length change; a formal or `extern` array counts as declared where the array it stands for is declared; the plan defines how a condition is judged uniform (it must agree with uniform lifting and never accept a lane-dependent condition).
- **FR-014**: The names `arraylength`, `resize`, `push`, `pop`, `reserve` and `capacity` MUST be ordinary names in RSL 1 source: a user function with one of them still compiles and its definition wins (`nm-user-functions.sl`), and the new builtins are reached only when the source defines no function of that name. A variable, formal or shader parameter with one of these names stays an ordinary variable.
- **FR-015**: A resizable array has a documented maximum length of 4,096 elements, confirmed or corrected by phase 1's measurement (Q8, M4). A `resize`, `push` or `reserve` past it reports one error record per shader and leaves the array unchanged; a declaration `T a[n]` past it reports the same record and gives an empty array (FR-007); rendering continues.

**Backends and tools**

- **FR-016**: Each construct MUST work in the interpreter (`.rslo`) first and then in the JIT (`.slo`), and a parity test MUST compare the two backends on each construct (the probe shaders of Stories 1, 2 and 5) over the three camera hiders; a construct is not done until both agree. The `.slo` loader and the interpreter MUST agree on values, on the kind and number of error records, and at one thread on the point and index they name; at several threads the index printed may differ between runs.
- **FR-017**: Every new builtin MUST have a JIT dispatch case so that the opcode coverage gate (`LibShader_OpcodeCoverage`, gotcha 12) stays green, and the generated builtin tables (`builtinTables.cpp`, gotcha 32) MUST be regenerated with the drift test passing.
- **FR-018**: `resize`, `push`, `pop` and `reserve` write through their array operand, so they MUST be listed in `irOperandOutputs()` (gotcha 48) so that constant folding, common-subexpression elimination, loop-invariant hoisting, uniform lifting and dead-code elimination treat the array as written. A struct member or array element used as the first argument of a void builtin, or as an output operand of a message-passing builtin, MUST be treated as written and, for the first argument of `fresnel`, `debug`, `printf` and `setcomp`, as read where the builtin reads it; tests MUST cover each (see Related issues #157 and #403).
- **FR-019**: A new `.rslo` or `.slo` format MINOR step, if the constructs need one, MUST be recorded only by an object that uses them (the precedent is `.slo` 2.1.0 for DSO operands and 2.2.0 for time globals, gotcha 33), so every object of an RSL 1 source keeps its bytes. If the `.rslo` format changes, the loader's parser and the inspection parser (`libRSLInfo`) MUST change together (gotcha 42), `libRSLShade` MUST load the new objects (gotcha 55), and `sloinfo` MUST read them.
- **FR-020**: A source that uses only layer-1 constructs MUST be detected as RSL 2.0 and compile. An object that uses a layer-1 construct MUST carry the D12 language stamp, filling `ShaderMetadata::languageVersion`, through a format MINOR step recorded only by such objects (FR-019); an RSL 1 object stays unstamped. `oshader -std=rsl2` MUST compile an RSL 1 source as RSL 2.0 and stamp nothing the source does not use. `orRslcCapabilities` MUST list the RSL 2.0 layers that compile (compiler API MINOR step to 1.1.0, with a row in the version table of `RSLCompile.h`). An RSL 1 object MUST NOT change by one byte (Q6).
- **FR-021**: The refusal for a construct that is still unsupported MUST name the construct, the file and the line and, where known, the spec that adds it (045 for class shaders and methods, 046 for co-shaders). The wording is "not supported by this library version yet: a class shader (planned for spec 045)" (Q6).
- **FR-022**: Struct and array local variables MUST NOT change `ShaderMetadata` (parameters only; the `locals` member stays unused) (Q5); `sloinfo` output for the 138 shaders (`Sloinfo_Output137`, `ShaderMetadata_Shipped`) MUST NOT change.
- **FR-023**: A diagnostic raised inside a struct or array construct MUST be an ordinary compiler record with its file and line, through the library's usual path; a compile of a malformed struct or array never ends the process (`Compiler_NoExitCorpus`).

**Constraints**

- **FR-024**: No allowlist line is added (`tests/architecture/allowlist.txt` only shrinks), no domain edge is added, `ctest -L architecture` passes, and `kRendererServicesVersion` is unchanged unless the plan proves the engine needs a member.
- **FR-025**: Every existing test passes unchanged, except the tests whose expectation flips by design: `Compiler_Rsl2Refused` and any test that expects the `struct.sl`, `resizable.sl` or `include-struct.sl` fixtures to be refused (they were refused and are now compiled). `Compiler_Detection` itself still classifies those fixtures as RSL 2.0. Each flipped expectation is listed one by one in the validation record. No threshold is widened, no test is disabled, no reference is re-captured to hide a change in an RSL 1 object.
- **FR-026**: The 044 test shaders live in a suite directory of their own (such as `tests/rsl2/shaders/`) and not in `shaders/` or `tests/shaders/probes/`, so the count of 138 in the five checks that read both directories does not move (spec 034's O-4).
- **FR-027**: The compile lock stays (Q1): 044 does not make the parser or the preprocessor re-entrant, and removing the lock is a spec of its own, to be filed by the maintainer. The n-th compile in a process equals the first of a fresh process and independent sessions give the results a serial run gives (`Compiler_Concurrency`, `Compiler_OrderIndependence`), and the new constructs add no global state that breaks either.
- **FR-028**: The byte oracle (`oracle.py`; it is spec-local, there is no repository-level script: the plan's first oracle task copies the newest one from `specs/042-direct-integrator/tools/oracle.py` into `specs/044-rsl2-structs-arrays/tools/` with the spec number, scratch prefix and scene lists changed, as specs 041, 042, 052 and 060 did, and it renders scenes and hashes every file, so it complements and does not replace the compile-byte tests of SC-001), the determinism sweep (`-L '^determinism-sweep$' -j2`) and the tests of `tests/ci/nightly-only.txt` run once at the end of converge on macOS and Linux; the 044 probes join the sweep as new `DeterminismSweep_` entries (every hider, both formats) so a render is identical at any thread count.
- **FR-029**: Documentation: CLAUDE.md (gotcha 51's sentence on the parser and the lock, a new gotcha for structs and resizable arrays, the library names and the testing section), `DEVNOTES_DETAILS/COMPILER_LIBRARY.md` (the language section and line 89, which say the lock stays and that the front end was reworked area by area), and a section for the RSL 2.0 layer-1 language in the developer documents. A document check (the `Compiler_DocPaths` style) reads the document against the code.

**Front-end rework (Q1)**

- **FR-030**: The plan MUST hold a review table of the front end with one row per area (at least: types and the `SLC_*` mask, declarations (formals, parameters, locals), member access and the lexer, assignment targets, expression typing, functions and inlining, statements and control flow, the light constructs, gather, arithmetic, the texture calls, the preprocessor, the IR passes, the two emitters, the builtin tables, detection): what RSL 2.0 layer 1 needs from the area, rework or leave, and why. An area MUST be reworked only for a stated layer-1 need; an area with no stated need is left as it is. After each reworked area the bytes of the 138 shaders in both formats MUST equal the merge-base master's (`Compiler_Bytes137`, `Shaders_BytesUnchanged`), and the area's change is recorded in the validation record.
- **FR-031**: The plan MUST say, for each reworked area and each choice made for structs, whether it would block spec 045's methods (member functions need a call form on a struct value and, for classes, method dispatch). 044 builds nothing of 045 ahead; a choice that would block it is changed or recorded with the cost.

### Key Entities

- **Struct type**: a named, ordered set of members, each with a type, an optional fixed array length and a storage class; defined once at file scope.
- **Struct value**: a variable (local, formal, array element) holding one value per member; copied whole by assignment.
- **Fixed-length array**: the RSL 1 array; its length is a compile-time constant (or, for a shader parameter or formal, fixed at bind or call).
- **Resizable array**: a local array whose length is set at run time and changes by `resize`, `push`, `pop` or assignment; it has a length and a capacity.
- **Language level**: RSL 1 or RSL 2.0, detected from the syntax or forced by `-std=`; the compiler API's capability record lists the RSL 2.0 layers that compile.
- **Layer**: one of D11's five steps; this spec is layer 1.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Every `.rslo` and `.slo` of the 138 shaders equals the one the merge-base master produces: 0 differences in `Compiler_Bytes137`, `Shaders_BytesUnchanged` and `ShaderCompilerImmutability`, on macOS and Linux; `Sloinfo_Output137` and `ShaderMetadata_Shipped` unchanged. None of the 138 raises the new RSL 1 array-assignment or array-comparison warning (M1).
- **SC-002**: For each construct of FR-001 to FR-015, at least one probe shader has a hand-computed expected value that both formats reproduce, and the `.rslo` and `.slo` renders of every 044 probe agree within the existing parity thresholds on reyes, zbuffer and raytrace (0 failures; no threshold widened).
- **SC-003**: Every error case of the Edge Cases list that the requirements define produces one record with file and line and never ends the process or reads outside an array in an object that uses a layer-1 construct (the corpus of malformed sources: 0 crashes).
- **SC-004**: The 044 sweep entries are identical at `-t:1`, `-t:2` and `-t:4` (0 differing values), and the whole sweep, the byte oracle and the nightly-only tests pass on macOS and Linux at the end of converge.
- **SC-005**: The language fixtures behave as the table says: `struct.sl`, `resizable.sl`, `include-struct.sl` compile; `class.sl` and `method.sl` stay refused; the near misses (`nm-*`) stay RSL 1 and compile unchanged.
- **SC-006**: A shader using structs and resizable arrays loads and evaluates through `libRSLShade` and renders through `orender` in both formats, and `sloinfo` prints it without error.
- **SC-007**: `ctest -L architecture` passes with no new allowlist line and no change to `metrics-baseline.txt` or `domain-map.txt`.
- **SC-008**: A benchmark shader with a fixed-length array loop compiles and runs at the speed it had before the change (no measurable slowdown on `.rslo` or `.slo` in the plan's measurement), because fixed-length arrays are untouched. The cost of the index check in an object that uses a layer-1 construct is measured and recorded; no threshold is set for it.
- **SC-009**: The plan's review table covers every area of FR-030; for each reworked area the validation record names the layer-1 need and shows the 138 shaders' bytes equal to the merge-base master's after that area.

## Assumptions

- The spec follows project precedent (043, 067) in naming files, tests and gotchas where it helps the maintainer check a claim; the requirements themselves say what the user sees.
- Struct and resizable-array syntax follows Pixar's RSL 2.0 where this stage could read it (resizable arrays) and RISpec 3.2's style where it could not (structs); the unverified points under "Sources and unverified points" stay marked, and the first plan task checks them against Pixar's text before code.
- The front end is reviewed and reworked area by area for layer 1's needs only (Q1, FR-030); the compile lock stays.
- The interpreter is implemented before the JIT, one construct at a time, and a construct is not done until the parity test passes (D11, issue #83). The plan sequences phases accordingly.
- A struct, a resizable array and the new builtins are valid in every shader type the RSL 1 rules for locals allow; a builtin whose shader-type mask would refuse it in some type is a plan-stage check.
- The language is the only thing that changes: no RIB statement, option, attribute or `kRendererServicesVersion` step is added.
- Spec 045 (class shaders) will give a struct member function its `this`; 044 leaves the grammar room for it but compiles none of it (Q2, FR-031).
- Performance: arrays that exist today keep their layout and speed; the cost of resizable arrays and structs is paid only by shaders that use them.

## Dependencies and related issues

- **Depends on** specs 043 (the compiler library, merged) and 042 (merged), per #83. **Blocks** 045 (#84), and through it 046 (#85), 047 (#86) and 036 (#42). 044 must not take their scope: nothing here adds a class, a method, a `this`, a co-shader, a `Shader` statement, plausible shading or a closure; each answer that touches them leaves them out.
- **#157** (the shipped `glass` shader renders wrongly and nondeterministically under `.slo`; fix in PR #404, open) and **#403** (`oshader` drops the assignment of a variable used only as the first argument of `fresnel()` or `debug()`; filed 2026-12-20, not started). Both are out of scope here and owned by the bug-fix session. Checked against the source:
  - `irBuilder.cpp` gives every opcode except a short list of control-flow ones a `result` slot, the first token after the prototype; a void builtin ("o=" prototype: `fresnel`, `debug`, `printf`, `setcomp`, `setxcomp`, `setycomp`, `setzcomp`) therefore keeps its first argument in `IRInstr::result`, not in `operands`.
  - `passDCE.cpp`'s `collectLive` reads `operands` and special-cases only `printf` for the result slot, so a variable used only as the first argument of `fresnel` or `debug` is not seen as live (#403's first half).
  - `irOperandOutputs()` does not list the variables `fresnel()` writes (`Kr`, `Kt`, `R`, `T`), so the passes that share it can reuse a constant set before the call as if it still held (#403's second half). A struct member or array element passed as such an output needs a test too.
  - The `fresnel` branch of `emitFunction()` in `llvmEmitter.cpp` on master reads the instruction's operands from index 0 as if the first argument were among them (#157); the fix on the other branch reads it from `result`.
  - The #157 fix is expected to change the `glass.slo` and `shinyplastic.slo` hashes, so SC-001 and FR-025 are measured against the master that 044 merges with, not against today's hashes.
  - 044 will probably edit both `llvmEmitter.cpp` and `passDCE.cpp`. A struct member or an array element passed as such an argument is a new way to reach the same mistake: FR-018 requires a test for each of those builtins with a member and an element as the argument.
- **Related, not in scope**: #242 (`rsloDelete` leaks the default values of array parameters), #121 (a float-class destination of unknown size is overflowed by a multi-float value; relevant to a struct member as a destination), #74 (the `.rslo` loader stores pointer constants at misaligned addresses), #8 (closed: a uniform assignment inside an `if` was unconditional under the JIT; the same shape applies to a uniform struct member or array element, and its fix is the reason scenario 3 of Story 1 is a required test).

## Settled questions (answered by the maintainer, 2026-12-20)

| # | Question | Answer |
|---|----------|--------|
| Q1 | The parser rewrite and the compile lock | A targeted rework: review the front end area by area, rework only what layer 1 needs, keep the lock (FR-027, FR-030, FR-031). Gotcha 51 and `COMPILER_LIBRARY.md:89` are amended. |
| Q2 | Struct member functions, `this`, inheritance | Spec 045; refused by name in 044. |
| Q3 | Struct details unconfirmed by Pixar | Return by value; the qualifier applies to members without storage; no initialisers, initialiser lists or equality; no resizable members. |
| Q4 | Whole-array assignment and comparison | Assignment allowed; comparison refused. The comparison half was replaced on 2026-12-20: `==` and `!=` allowed in RSL 2.0 code (see the session "maintainer answers to the plan's questions"). |
| Q5 | Struct shader parameters and outputs | Refused. |
| Q6 | Language level, stamp, API surface | Option A (FR-020, FR-021). |
| Q7 | Message passing, DSO and `getlights` with resizable arrays | None in 044; follow-ups. |
| Q8 | Length limit and varying control flow | Documented limit, once-per-shader error; compile error under varying control flow. |
| Q9 | Nested returns, short-circuit, `extern` relaxation | Not 044; the maintainer assigns them. |
| Q10 | A "feature present" record | None beyond the stamp and the format minor version. |
| M1 | RSL 1 `b = a` on arrays, which compiles today and copies element 0 | The bytes stay and the compiler warns; #405 asks for the error RISpec 3.2 section 11.6 implies. |
| M2 | No bounds check exists today | Every array of an object that uses a layer-1 construct is checked (FR-012); #406 for RSL 1. |
| M3 | An array declared inside a varying region | It may change length there (FR-013, relaxes Q8). |
| M4 | The maximum length | 4,096, confirmed or corrected by measurement (FR-015). |
| M5 | `spline` with a resizable array | Refused by name in 044; #410. |
| M6 | Array defects found while planning | 044 repairs the three it needs (the `name[]` formal before another formal, the varying initialiser crash, the 255-float limit); #407, #408 and #409 record the others. |

## Out of scope

- Class shaders, `public`/`private` members and methods, `this`, the pipeline methods (spec 045); the `Shader` statement and co-shaders (046); plausible shading (047); `closure color` (036).
- A full rewrite of the parser, and removing the compile lock or making the parser and preprocessor re-entrant (Q1): the lock is a spec of its own. Front-end areas that layer 1 does not need are left as they are.
- Struct shader parameters, resizable struct members, struct initialisers and equality, struct member functions and inheritance (Q2 to Q5).
- The array initialisers `{0}` and `{a, b, ...}` that fill a whole declared array: a follow-up issue #411.
- `getlights`, DSO operands taking resizable arrays, message passing into resizable arrays (Q7): follow-up issues.
- Nested returns, short-circuit logical operators and the `extern` relaxation (Q9).
- A change to the RIB grammar, to any option or attribute, to `libRSLShade`'s C API (it must load the new objects but gains no function), or to the closure and light ABIs.
- Fixing #157, #403, #242, #121 or #74.

## Likely overlap with specs 063 and 067

- **Spec 067** (machine interface; its spec is drafted in `../067-machine-interface`): the shared files, if 044 touches metadata, are `src/libshader/include/openrender/ShaderMetadata.h`, the `.rslo` and `.slo` metadata readers, `src/sloinfo/sloinfo.cpp`, the references `Sloinfo_Output137` and `ShaderMetadata_Shipped`, and, if the compiler API gains a capability row (Q6), `src/libshader/compiler/public/RSLCompile.h`, `RSLCompile.hpp` and `metadata-mirror.txt`, which 067's capability report may read. 044 does not extend `ShaderMetadata` (Q5 is A); the stamp that fills `languageVersion` (Q6 is A) reaches `sloinfo --json` as a value of an existing field, which 067's schema (a MINOR addition rule, its FR-025 and Q11) already allows, and the compiler API step to 1.1.0 adds a capability row 067 may read. The 067 session needs the answers to Q5 and Q6. Whichever spec merges second takes the next free MINOR number of any interface both step.
- **Spec 063** (hider frame value; no spec file in its worktree at this stage): it works in `src/ri/hiders` and the renderer core's frame code, which 044 does not touch. The likely shared files are the documents every spec edits: `CLAUDE.md`, `DEVNOTES.md`, `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` and `DEVNOTES_DETAILS/BUG_QUEUE.md`, `NEWS.md`, `docs/site/data/roadmap.yaml`, `tests/CMakeLists.txt` and `tests/ci/nightly-only.txt` (new tests), and the determinism-sweep scene lists. Inferred, not confirmed from 063's files.
- **The bug-fix session** (#157, #403): `src/libshader/compiler/llvmEmitter.cpp`, `src/libshader/compiler/passes/passDCE.cpp`, `src/libshader/compiler/passes/irOutputs.cpp`, `src/libshader/tests/reference/{macos,linux}/shaders.sha256`.
- **Specs 045 to 047 and 036** (downstream): `rslo.y`, `rslo.l`, `expression.cpp`, `irBuilder.cpp`, `llvmEmitter.cpp`, `builtinTables.cpp`, `detect.cpp`. 044 merges first by dependency.

## Sources and unverified points

Read directly:

- RISpec 3.2, section 11.6 (Arrays): the repository's transcription `docs/references/RISpec3_2.md` (also `RISpec3_2.pdf`).
- Pixar's text, as kept in the repository's local copies of the RISpec 3.3 draft pages (a private reproduction; this spec cites the Pixar pages by title and paraphrases them, and does not point at the site files): "What's New in RSL" (March 2007; resizable arrays, nested returns, short-circuit operators, extern relaxation, class definitions in 13.5), the RISpec 3.3 draft section 11 (arrays, `arraylength`), and "Shader Objects and Co-Shaders" (uses of `arraylength`, `resize` and resizable local arrays in surface and light code). The same note is also readable at `hradec.com/ebooks/CGI/RPS_13.5/.../WhatsNewInRSL.html` (read via fetch, matching the local copy).
- `renderman.jp/shaderObjects.html` (a copy of the Shader Objects note; array members, uniform member initialisers and structs "containing varying data are inaccessible during construct()").
- The 043 spec, plan, research and `COMPILER_LIBRARY.md`; issues #83, #84, #85, #86, #42, #157 and #403.

Not read, so unverified (the Pixar pages returned HTTP 403 to the fetch tool; no workaround was attempted):

- "Structs in RSL" (`renderman.pixar.com/resources/RenderMan_20/structsInRSL.html`) and the "RSL Update Guide" (`.../whatsNewInRSL.html`, the RenderMan 20 edition): struct declaration syntax, member functions, inheritance, by-reference member access, initialisers, struct returns, struct shader parameters, storage of struct variables. A search engine's summary of those pages says: structs were added in PRMan 14; members can be of any type including arrays and nested structs; access is by reference; structs can declare member functions and be composed by inheritance; the Plug-in API's `RslStruct` class represents a struct value. This is second-hand and was used only to size the questions, not to define behaviour; the answers of Q2 to Q5 rest on the recommendations, and the first plan task checks them against the pages if they can be read.
- RISpec 3.2's absence of `arraylength` was found by searching the transcription for the word, not by reading the function list in full.
- Pixar's behaviour for `push`, `pop` and `resize` under varying control flow, and for a varying element type's interaction with the uniform length: the 13.5 note is silent; unverified; the compile error of Q8 avoids the question.
- RSL 2.0 as shipped by Pixar is a family of releases (13.5 resizable arrays and classes, 14 structs); that D11 calls "RSL 2.0" the union is the project's reading, not a Pixar document.
