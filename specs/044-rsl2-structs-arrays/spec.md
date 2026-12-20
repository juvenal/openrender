# Feature Specification: RSL 2.0 Layer 1: Structs and Resizable Arrays

**Feature Branch**: `044-rsl2-structs-arrays`
**Created**: 2026-12-20
**Status**: Draft
**Input**: Spec 044 of the PBR/OSL plan (layer L9), GitHub #83 ("Spec 044: RSL 2.0 layer 1 — structs and resizable arrays"), decisions D11 and D12 (`DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md`), spec 043's RSL 2.0 construct list (`specs/043-compiler-library/plan.md` O-6, `research.md` R16). Issue #83 says only: "Structs and resizable arrays, Pixar RSL 2.0 semantics. Interpreter first, then JIT, with JIT/interpreter parity tests. Existing RSL compiles unchanged; parity tests pass on both backends. It must hold the 022 architecture allowlist: no new allowlist lines."

## Clarifications

### Session 2026-12-20 (coordinator briefing, before specify)

- Specs 063 (hider frame value) and 067 (machine interface, including `sloinfo --json`) run in parallel with this one; the likely shared files are named at the end.
- The starting tree is master `f35d5193`. "Existing RSL compiles unchanged" is measured against the master this spec merges with, not against today's hashes (see Related issues: #157 is expected to move two `.slo` hashes first).
- The claim in CLAUDE.md gotcha 51 that "spec 044 rewrites the parser and removes the lock" is not in issue #83. It comes from a recorded clarify answer of spec 043, traced below, so Q1 asks the maintainer to confirm or change it.

No maintainer answers exist yet. Every question is in "Open questions"; the requirements use the recommended answer where one is needed and say so.

## Measured starting point (2026-12-20, master `f35d5193`)

Method: static reading of the source, the 043 spec and the Pixar texts in the repository; no build, test or render was run. The plan stage re-measures.

- **Today RSL 2.0 is detected and refused.** `src/libshader/compiler/api/detect.cpp` keys on four token patterns: `struct` IDENT `{`, `class` IDENT `(` at file scope, `public`/`private` followed by a type keyword or `void`, and a resizable array local (`type name[]` followed by `;`, `=` or `,`, inside a function body). A compile of such a source is `OR_STATUS_UNSUPPORTED`, no object, one record of category `language`; `oshader -std=rsl2` on any source is refused the same way (`DEVNOTES_DETAILS/COMPILER_LIBRARY.md`, gotcha 51). The detector does not catch `S a[];` for a struct type `S`, a non-constant length such as `float C[1+n];`, a use of a struct type name, or a member access: it keys on definitions only.
- **Arrays today are RSL 1 arrays.** `rslo.y` knows fixed-length arrays and `name[]` only for shader parameters and function formals (`rslo.y:551-593`, `:772-786`, `:904-918`); element assignment goes through `CArrayAssignmentExpression` (`:1392`); there is no whole-array assignment path in the grammar's assignment rules (to be confirmed by a first plan task).
- **None of the new builtins exist.** A search of `src/` and `shaders/` finds no `arraylength`, `resize`, `push`, `pop`, `reserve` or `capacity` in the compiler tables or the engine. `arraylength` is documented by Pixar in the RISpec 3.3 draft (section 11) but is absent from RISpec 3.2. Spec 043 deliberately did not key detection on these names, because RSL 1 code may define functions with them (`tests/rslcompile/fixtures/rsl2/nm-user-functions.sl` is that guard).
- **The compiler pipeline** is the Bison/Flex parser (`rslo.y`, `rslo.l`, 2909 lines), `expression.cpp` (3240 lines), the IR builder, the passes (`passDCE`, `passConstFold`, `passCSE`, `passUniformLifting`, with `irOperandOutputs()` as the shared list of operand-written outputs), then two emitters (`rsloEmitter.cpp`, `llvmEmitter.cpp`). The engine side has the `.rslo` loader and interpreter (`libshader/shading`) and the JIT loader. The builtin tables are generated (`builtinTables.cpp`, gotcha 32) and a drift test compares them with the engine's.
- **One compile lock.** `libRSLCompile` serialises preprocess, parse, IR build and `.rslo` emission with one internal lock because the parser and preprocessor keep process-wide state (gotcha 51, `COMPILER_LIBRARY.md` "Concurrency").
- **Metadata has a language field nothing fills.** `ShaderMetadata` has a `languageVersion` member that neither format records (043 spec, "language level is not recorded anywhere yet"). 043's clarify answer deferred the D12 language stamp to this spec and kept RSL 1 objects unstamped so that no shipped byte moves.
- **Byte guards.** `Compiler_Bytes137` and `Shaders_BytesUnchanged` pin the bytes of all 138 shaders (59 shipped, 79 test) in both formats; `ShaderCompilerImmutability`, `Compiler_MetadataEqualsReader`, `Sloinfo_Output137` and `ShaderMetadata_Shipped` pin the rest. A new `.sl` in `shaders/` or `tests/shaders/probes/` moves the count 138 in five checks (CLAUDE.md, "shaders/ is the shipped library only"); spec 034 kept its test shaders in a suite directory for that reason (`tests/networks/shaders/`).

### Where the "044 rewrites the parser and removes the lock" commitment comes from

1. Spec 043, `spec.md`, clarify session 2026-11-23, answer to Q3: "The parser is not made re-entrant now; spec 044 rewrites it (FR-020)."
2. 043 FR-020 ("the preprocessor and the parser are NOT made re-entrant here (spec 044 rewrites the parser)") and D-spec-6 ("the parser is rewritten by spec 044 anyway").
3. From there it was copied into 043's `claude-md-draft.md`, then into CLAUDE.md gotcha 51 ("Spec 044 rewrites the parser and removes the lock") and `DEVNOTES_DETAILS/COMPILER_LIBRARY.md` line 89 ("Spec 044 rewrites the parser; the lock goes with it").
4. It is **not** in issue #83, in decisions D1 to D30, in the plan's brief rows, or in the RISpec. It is recorded in 043 as part of a clarify answer about concurrency, before 044 was scoped, so leaving it out of 044 changes a recorded decision and needs the maintainer's word (Q1). Whatever the maintainer decides, gotcha 51 and `COMPILER_LIBRARY.md` change, so both are touched files of this spec.

## What the sources say, and where this spec goes past RISpec 3.2

- **RISpec 3.2 section 11.6 (Arrays)** defines one-dimensional arrays of the basic types, with fixed, compile-time lengths for locals ("arrays can be of indeterminate length for shader instance variable and function formal parameter declarations"), and says arrays are not atomic: whole-array assignment and whole-array comparison are not allowed. It has no `arraylength`, no resizing and no structs.
- **Pixar's RSL 2.0 material** (the RISpec 3.3 draft, section 11, and the "What's New in RSL" application note, March 2007, read in the repository's local copy of Pixar's text) says the opposite on those points for the new constructs: a local array declared with an unspecified or non-constant length is resizable; `arraylength`, `resize`, `push`, `pop`, `reserve` and `capacity` exist; assigning an array resizes the destination; arrays of equal type and length can be assigned and compared. Structs (PRMan 14) are described only by Pixar pages that this stage could not read (see "Sources and unverified points").
- **How this spec reconciles them.** RSL 1 behaviour is unchanged: every RSL 1 source compiles as before, and where RISpec 3.2 forbids something in RSL 1 it stays forbidden unless the source uses an RSL 2.0 construct. The new constructs are an RSL 2.0 extension under D11 ("RSL 2.0 = Pixar's RSL 2.0, a superset of RSL"). The one place where the extension reaches an RSL 1-looking statement is whole-array assignment and comparison, which is Q4.

## What is accepted and what is still refused

| Construct | After 044 | Where it goes |
|---|---|---|
| `struct` definition (members of basic types, fixed-length arrays, earlier structs) | accepted | 044 |
| Struct locals, struct function formals (input and `output`), member access `s.m`, nested members, whole-struct assignment | accepted | 044 |
| Struct returned from a function | accepted (provisional, Q3) | 044 |
| Arrays of structs, struct members that are fixed-length arrays | accepted | 044 |
| Resizable array locals: `T a[]`, `T a[] = {...}`, `T a[n]` with a non-constant `n` | accepted | 044 |
| `arraylength`, `resize`, `push`, `pop`, `reserve`, `capacity` | accepted (new builtins) | 044 |
| Assignment that resizes a resizable destination | accepted | 044 |
| Whole-array comparison | provisional (Q4) | 044 |
| Resizable array as a function actual for an unspecified-length formal | accepted | 044 |
| Struct member functions, `this`, struct inheritance | refused (provisional, Q2) | 045 |
| Struct-typed shader parameters and outputs | refused (provisional, Q5) | later spec if wanted |
| A resizable struct member (a struct holding `T m[]`) | refused (provisional, Q3) | later spec if wanted |
| `surface("A", A)` message passing into a resizable array | open (Q7) | 044 or 046 |
| `class` shaders, `public`/`private` methods, `construct`/`begin` and the pipeline methods | refused | 045 |
| `Shader` statement, `getshader`, method calls across shaders, arrow operator | refused | 046 |
| Plausible shading (`__radiancesample`, `generateSamples`/`evaluateSamples`) | refused | 047 |
| `closure color` | refused | 036 |
| Nested returns, short-circuit logical operators, shader parameters without `extern` | not part of 044 (Q9) | unassigned |
| `getlights`, DSO shadeops taking or returning resizable arrays | not part of 044 (Q7) | unassigned |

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
3. **Given** a function `void fill(output float v[])` that calls `resize` or `push`, **When** it is called with a fixed-length array, **Then** the compile (where the call can be checked) or the run (where it cannot) reports an error naming the array and the call, and no memory is written outside the array.
4. **Given** `pop` on an empty array, or an index at or past `arraylength`, **When** the shader runs, **Then** the run-time error that RSL arrays already give for an out-of-range index is reported, in both backends, and rendering continues.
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

---

### User Story 4 - The tools say what is accepted and what is not yet (Priority: P2)

A person or program that feeds `oshader` or `libRSLCompile` an RSL 2.0 source learns the language level it was detected as, whether this build compiles it, and, for a construct that is still refused, which construct, on which line, and which spec is expected to add it.

**Why this priority**: 043 built detection and refusal as the seam for this spec; leaving them stale would make a struct source both accepted and "not supported".

**Independent Test**: the language fixtures (`tests/rslcompile/fixtures/rsl2/`) and the capability query.

**Acceptance Scenarios**:

1. **Given** `struct.sl` and `resizable.sl`, **When** they compile, **Then** the status is `OK` and an object exists; **When** `class.sl` and `method.sl` compile, **Then** the status is `UNSUPPORTED`, no object, one `language` record naming the construct and the line.
2. **Given** `oshader -std=rsl2` on an RSL 1 source (Q6), **When** it runs, **Then** it behaves as the answer to Q6 says and says so in its help.
3. **Given** a program that asks the library what it can do, **When** it reads the capabilities, **Then** it learns that layer-1 RSL 2.0 constructs compile and class shaders do not.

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
- `resize` with a negative, zero or fractional length, with a non-uniform length, or beyond the documented limit (Q8): defined as stated by the answer; a varying length is a compile error.
- `push`, `pop`, `resize` or `reserve` inside a varying conditional or loop (Q8): the length is uniform while the condition is varying.
- An array of structs whose members include arrays, `arraylength` of a member array, and `arraylength` of a function formal or shader parameter array.
- A resizable array whose length is read after a function that resized it through an `output` formal (the caller's array changes).
- Passing the same array to two formals of one call (aliasing) when one is resized.
- A struct member or an array element used as the first argument of a void builtin (`fresnel`, `debug`, `printf`, `setcomp`, `setxcomp`, `setycomp`, `setzcomp`), and as the output operand of a message-passing builtin: the value is written (or read) like any local (see Related issues).
- Dead code: a struct member or array element that is assigned and never read must still be eliminated or kept consistently in both formats, and a member written through `output` must not be dropped.
- A very long array: the memory it needs and the limit (Q8).
- A source that uses both RSL 2.0 layer-1 constructs and a class shader: refused for the class shader, naming it.

## Requirements *(mandatory)*

### Functional Requirements

**Language: structs**

- **FR-001**: The compiler MUST accept a `struct` definition at file scope (including in an included file), whose members are of the basic types (`float`, `string`, `color`, `point`, `vector`, `normal`, `matrix`), fixed-length arrays of them, or earlier-defined structs, each member with its own `uniform` or `varying` storage. Syntax details beyond this sentence are unverified against Pixar (see Sources) and are fixed at the plan stage from RISpec 3.2's grammar style and Pixar's text where it can be read.
- **FR-002**: The compiler MUST accept a variable of a struct type as a local, as a function formal (input, and `output`), and member access by `.` to any depth, as an rvalue and as an assignment target, and whole-struct assignment between variables of the same type, which copies every member.
- **FR-003**: A function MAY return a struct (provisional, Q3). For each member the uniform and varying rules of a scalar return apply (gotcha 5: one terminal `return` is the safe form; the rule for an early return of a narrower storage class is the existing one, applied per member).
- **FR-004**: Arrays of structs and struct members that are fixed-length arrays MUST work, including element and member access in any nesting, and `arraylength` of both.
- **FR-005**: A struct MUST NOT be a shader parameter or an output parameter of a shader (provisional, Q5). A struct member function, `this` and inheritance MUST be refused with a `language` record naming the construct and spec 045 (provisional, Q2). Members that are resizable arrays MUST be refused (provisional, Q3).
- **FR-006**: Uniform and varying behaviour of struct members MUST follow the member's declared storage and the RSL rules for assignment (a varying value into a uniform member is an error as for a variable). The storage of a struct variable declared with a `uniform` or `varying` qualifier is Q3.

**Language: resizable arrays and builtins**

- **FR-007**: The compiler MUST accept a local array variable declared with an unspecified length (`T a[];`, `T a[] = {...};`) or a non-constant uniform length (`T a[n];`) as a resizable array; a constant-length array stays fixed-length and unchanged. The element types are the basic types and structs.
- **FR-008**: The compiler MUST provide `arraylength(a)` (uniform float, for fixed-length, resizable, formal and shader-parameter arrays), `resize(output a, uniform n)`, `push(output a, v)`, `pop(output a)` (returns the last element), `reserve(output a, uniform n)` and `capacity(a)` (uniform float; the length for a fixed-length array), with the semantics of Pixar's text: the length is uniform; growing leaves new elements uninitialised; `pop` and shrinking keep the capacity; setting the length to zero reclaims the storage.
- **FR-009**: `resize`, `push`, `pop` and `reserve` on a fixed-length array MUST be an error (at compile time where the array's declaration is visible, at run time where it arrives through a formal), reporting the array and the call.
- **FR-010**: Assigning an array to a resizable array MUST resize the destination to the source's length. Assigning to a fixed-length array requires equal lengths. Whole-array comparison is Q4.
- **FR-011**: A function formal of unspecified length MUST accept a fixed-length or a resizable actual; a formal that is resized or pushed to MUST receive a resizable actual (FR-009). Shader parameters of unspecified length keep their RSL 1 behaviour: their length is fixed when they are bound and they cannot be resized.
- **FR-012**: An index at or past the length, a negative index, and `pop` of an empty array MUST give the run-time error RSL arrays already give for an out-of-range index, with the same once-per-shader reporting, in both backends, and rendering MUST continue.
- **FR-013**: The length of a resizable array is uniform. `push`, `pop`, `resize` and `reserve` under a varying condition or loop are Q8; the working assumption is that the compiler refuses them with an error naming the call and the line.
- **FR-014**: The names `arraylength`, `resize`, `push`, `pop`, `reserve` and `capacity` MUST be ordinary names in RSL 1 source: a user function with one of them still compiles and its definition wins (`nm-user-functions.sl`), and the new builtins are reached only when the source defines no function of that name.
- **FR-015**: A limit on the length of a resizable array and the behaviour at the limit are Q8.

**Backends and tools**

- **FR-016**: Each construct MUST work in the interpreter (`.rslo`) first and then in the JIT (`.slo`), and a parity test MUST compare the two backends on each construct (the probe shaders of Stories 1, 2 and 5) over the three camera hiders; a construct is not done until both agree. The `.slo` loader and the interpreter MUST agree on values, on the once-per-shader errors and on the point at which they are reported.
- **FR-017**: Every new builtin MUST have a JIT dispatch case so that the opcode coverage gate (`LibShader_OpcodeCoverage`, gotcha 12) stays green, and the generated builtin tables (`builtinTables.cpp`, gotcha 32) MUST be regenerated with the drift test passing.
- **FR-018**: `resize`, `push`, `pop` and `reserve` write through their array operand, so they MUST be listed in `irOperandOutputs()` (gotcha 48) so that constant folding, common-subexpression elimination, loop-invariant hoisting, uniform lifting and dead-code elimination treat the array as written. A struct member or array element used as the first argument of a void builtin, or as an output operand of a message-passing builtin, MUST be treated as written and, for the first argument of `fresnel`, `debug`, `printf` and `setcomp`, as read where the builtin reads it; tests MUST cover each (see Related issues #157 and #403).
- **FR-019**: A new `.rslo` or `.slo` format MINOR step, if the constructs need one, MUST be recorded only by an object that uses them (the precedent is `.slo` 2.1.0 for DSO operands and 2.2.0 for time globals, gotcha 33), so every object of an RSL 1 source keeps its bytes. If the `.rslo` format changes, the loader's parser and the inspection parser (`libRSLInfo`) MUST change together (gotcha 42), `libRSLShade` MUST load the new objects (gotcha 55), and `sloinfo` MUST read them.
- **FR-020**: The language stamp of D12 (Q6) and the answer to what a layer-1-only source is detected as, what `-std=rsl2` does on an RSL 1 source, and what the capability query reports are Q6. Whatever the answers, an RSL 1 object MUST NOT change by one byte.
- **FR-021**: The refusal for a construct that is still unsupported MUST name the construct, the file and the line and, where known, the spec that adds it (045 for class shaders and methods, 046 for co-shaders). The wording is Q6.
- **FR-022**: Struct and array local variables MUST NOT change `ShaderMetadata` (parameters only; the `locals` member stays unused) unless Q5 is answered otherwise; `sloinfo` output for the 138 shaders (`Sloinfo_Output137`, `ShaderMetadata_Shipped`) MUST NOT change.
- **FR-023**: A diagnostic raised inside a struct or array construct MUST be an ordinary compiler record with its file and line, through the library's usual path; a compile of a malformed struct or array never ends the process (`Compiler_NoExitCorpus`).

**Constraints**

- **FR-024**: No allowlist line is added (`tests/architecture/allowlist.txt` only shrinks), no domain edge is added, `ctest -L architecture` passes, and `kRendererServicesVersion` is unchanged unless the plan proves the engine needs a member.
- **FR-025**: Every existing test passes unchanged, except the tests whose expectation flips by design: `Compiler_Rsl2Refused` and any test that expects the `struct.sl`, `resizable.sl` or `include-struct.sl` fixtures to be refused (they were refused and are now compiled). `Compiler_Detection` itself still classifies those fixtures as RSL 2.0. Each flipped expectation is listed one by one in the validation record. No threshold is widened, no test is disabled, no reference is re-captured to hide a change in an RSL 1 object.
- **FR-026**: The 044 test shaders live in a suite directory of their own (such as `tests/rsl2/shaders/`) and not in `shaders/` or `tests/shaders/probes/`, so the count of 138 in the five checks that read both directories does not move (spec 034's O-4).
- **FR-027**: The compile lock and the parser's thread-safety are Q1. Whichever answer, the n-th compile in a process equals the first of a fresh process and independent sessions give the results a serial run gives (`Compiler_Concurrency`, `Compiler_OrderIndependence`), and the new constructs add no global state that breaks either.
- **FR-028**: The byte oracle (`tools/oracle.py`), the determinism sweep (`-L '^determinism-sweep$' -j2`) and the tests of `tests/ci/nightly-only.txt` run once at the end of converge on macOS and Linux; the 044 probes join the sweep as new `DeterminismSweep_` entries (every hider, both formats) so a render is identical at any thread count.
- **FR-029**: Documentation: CLAUDE.md (gotcha 51's sentence on the parser and the lock, a new gotcha for structs and resizable arrays, the library names and the testing section), `DEVNOTES_DETAILS/COMPILER_LIBRARY.md` (the language section and line 89, whichever answer Q1 gets), and a section for the RSL 2.0 layer-1 language in the developer documents. A document check (the `Compiler_DocPaths` style) reads the document against the code.

### Key Entities

- **Struct type**: a named, ordered set of members, each with a type, an optional fixed array length and a storage class; defined once at file scope.
- **Struct value**: a variable (local, formal, array element) holding one value per member; copied whole by assignment.
- **Fixed-length array**: the RSL 1 array; its length is a compile-time constant (or, for a shader parameter or formal, fixed at bind or call).
- **Resizable array**: a local array whose length is set at run time and changes by `resize`, `push`, `pop` or assignment; it has a length and a capacity.
- **Language level**: RSL 1 or RSL 2.0, detected from the syntax or forced by `-std=`; the compiler API's capability record lists what compiles.
- **Layer**: one of D11's five steps; this spec is layer 1.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Every `.rslo` and `.slo` of the 138 shaders equals the one the merge-base master produces: 0 differences in `Compiler_Bytes137`, `Shaders_BytesUnchanged` and `ShaderCompilerImmutability`, on macOS and Linux; `Sloinfo_Output137` and `ShaderMetadata_Shipped` unchanged.
- **SC-002**: For each construct of FR-001 to FR-013, at least one probe shader has a hand-computed expected value that both formats reproduce, and the `.rslo` and `.slo` renders of every 044 probe agree within the existing parity thresholds on reyes, zbuffer and raytrace (0 failures; no threshold widened).
- **SC-003**: Every error case of the Edge Cases list that the requirements define produces one record with file and line and never ends the process or reads outside an array (the corpus of malformed sources: 0 crashes).
- **SC-004**: The 044 sweep entries are identical at `-t:1`, `-t:2` and `-t:4` (0 differing values), and the whole sweep, the byte oracle and the nightly-only tests pass on macOS and Linux at the end of converge.
- **SC-005**: The language fixtures behave as the table says: `struct.sl`, `resizable.sl`, `include-struct.sl` compile; `class.sl` and `method.sl` stay refused; the near misses (`nm-*`) stay RSL 1 and compile unchanged.
- **SC-006**: A shader using structs and resizable arrays loads and evaluates through `libRSLShade` and renders through `orender` in both formats, and `sloinfo` prints it without error.
- **SC-007**: `ctest -L architecture` passes with no new allowlist line and no change to `metrics-baseline.txt` or `domain-map.txt`.
- **SC-008**: A benchmark shader with a fixed-length array loop compiles and runs at the speed it had before the change (no measurable slowdown on `.rslo` or `.slo` in the plan's measurement), because fixed-length arrays are untouched.

## Assumptions

- The spec follows project precedent (043, 067) in naming files, tests and gotchas where it helps the maintainer check a claim; the requirements themselves say what the user sees.
- Struct and resizable-array syntax follows Pixar's RSL 2.0 where this stage could read it (resizable arrays) and RISpec 3.2's style where it could not (structs); unverified points are listed and each is closed by the clarify or plan stage before code.
- The interpreter is implemented before the JIT, one construct at a time, and a construct is not done until the parity test passes (D11, issue #83). The plan sequences phases accordingly.
- A struct, a resizable array and the new builtins are valid in every shader type the RSL 1 rules for locals allow; a builtin whose shader-type mask would refuse it in some type is a plan-stage check.
- The language is the only thing that changes: no RIB statement, option, attribute or `kRendererServicesVersion` step is added.
- Spec 045 (class shaders) will give a struct member function its `this`; 044 leaves the grammar room for it but compiles none of it (Q2).
- Performance: arrays that exist today keep their layout and speed; the cost of resizable arrays and structs is paid only by shaders that use them.

## Dependencies and related issues

- **Depends on** specs 043 (the compiler library, merged) and 042 (merged), per #83. **Blocks** 045 (#84), and through it 046 (#85), 047 (#86) and 036 (#42). 044 must not take their scope: nothing here adds a class, a method, a `this`, a co-shader, a `Shader` statement, plausible shading or a closure; each Q that touches them recommends leaving them out.
- **#157** (the shipped `glass` shader renders wrongly and nondeterministically under `.slo`; fix in PR #404, open) and **#403** (`oshader` drops the assignment of a variable used only as the first argument of `fresnel()` or `debug()`; filed 2026-12-20, not started). Both are out of scope here and owned by the bug-fix session. Checked against the source:
  - `irBuilder.cpp` gives every opcode except a short list of control-flow ones a `result` slot, the first token after the prototype; a void builtin ("o=" prototype: `fresnel`, `debug`, `printf`, `setcomp`, `setxcomp`, `setycomp`, `setzcomp`) therefore keeps its first argument in `IRInstr::result`, not in `operands`.
  - `passDCE.cpp`'s `collectLive` reads `operands` and special-cases only `printf` for the result slot, so a variable used only as the first argument of `fresnel` or `debug` is not seen as live (#403's first half).
  - `irOperandOutputs()` does not list the variables `fresnel()` writes (`Kr`, `Kt`, `R`, `T`), so the passes that share it can reuse a constant set before the call as if it still held (#403's second half). A struct member or array element passed as such an output needs a test too.
  - The `fresnel` branch of `emitFunction()` in `llvmEmitter.cpp` on master reads the instruction's operands from index 0 as if the first argument were among them (#157); the fix on the other branch reads it from `result`.
  - The #157 fix is expected to change the `glass.slo` and `shinyplastic.slo` hashes, so SC-001 and FR-025 are measured against the master that 044 merges with, not against today's hashes.
  - 044 will probably edit both `llvmEmitter.cpp` and `passDCE.cpp`. A struct member or an array element passed as such an argument is a new way to reach the same mistake: FR-018 requires a test for each of those builtins with a member and an element as the argument.
- **Related, not in scope**: #242 (`rsloDelete` leaks the default values of array parameters), #121 (a float-class destination of unknown size is overflowed by a multi-float value; relevant to a struct member as a destination), #74 (the `.rslo` loader stores pointer constants at misaligned addresses), #8 (closed: a uniform assignment inside an `if` was unconditional under the JIT; the same shape applies to a uniform struct member or array element, and its fix is the reason scenario 3 of Story 1 is a required test).

## Open questions (for the clarify stage)

Each question lists the options and a recommendation. None is decided here; the requirements use the recommended answer where they need one and say so.

| # | Question | Options | Recommendation |
|---|----------|---------|----------------|
| Q1 | The parser rewrite and the compile lock (the commitment of gotcha 51, not in #83): are they part of 044? | A: rewrite the parser and drop the lock in 044. B: extend the existing Bison grammar, keep the lock, amend gotcha 51 and `COMPILER_LIBRARY.md`. C: make the existing parser re-entrant and drop the lock without a rewrite, in 044 or a spec of its own. | B. #83 does not ask for it; a rewrite of `rslo.y` and `expression.cpp` (about 6000 lines) under 138 byte-pinned shaders would be the largest risk of the spec and is not what makes structs work. The cost of B is that struct type names need lexer feedback in the non-pure parser, which 044 must keep thread-confined (`CScriptContext`, the existing lock). If the maintainer wants the lock gone, make it its own spec (C) after 044, so a parser change and a language change never share a byte diff. Either way gotcha 51 and `COMPILER_LIBRARY.md:89` change. |
| Q2 | Struct member functions, `this` and struct inheritance (Pixar documents them for structs; search summaries only, unverified): in 044 or 045? | A: in 044. B: in 045 with class shaders. C: in neither. | B: `this` and method dispatch are 045's machinery, and #84's scope names "public members and methods, `this`". 044 refuses them by name and keeps the grammar room. |
| Q3 | Struct details Pixar's text could not confirm: struct-valued function return; the storage of a struct variable declared `uniform` or `varying`; member initialisers, an initialiser list and struct equality; a struct holding a resizable array. | A: accept return by value, a variable's qualifier applies to members that declare none, no initialisers or equality, no resizable members. B: refuse return by value (use `output`). C: also accept initialiser lists and equality. | A, then re-check against Pixar's "Structs in RSL" note when it can be read (the first plan task). Return by value is the natural idiom; the refusals are the smallest set that leaves no semantic hole. |
| Q4 | Whole-array comparison, and assignment between fixed-length arrays: RISpec 3.2 §11.6 forbids both; Pixar's 3.3 draft allows them. | A: allow assignment (resizing a resizable destination, equal length for a fixed one) and comparison, as an RSL 2.0 extension. B: allow assignment only. C: allow neither (push and loops only). | B, comparison deferred. Assignment is needed by struct copy with array members and by the resizing rule; comparison is not used by any Pixar example read and doubles the test matrix. Say in the guide that both extend RISpec 3.2 §11.6. |
| Q5 | Struct-typed shader parameters and outputs (and struct-typed `Pattern` outputs): allowed in 044? | A: refuse. B: allow, with metadata for members. C: allow structs only as outputs between nodes. | A. RIB has no struct value, the metadata structure, `sloinfo`, the `libRSLShade` setters and spec 034's references have no struct type, and the object formats would change; it also keeps 044 off `ShaderMetadata.h`, which 067 reads. A later spec can add it. |
| Q6 | The language level, the stamp and the API surface after 044: what is a layer-1-only source detected as; is the D12 stamp written (043 deferred it to here); what does `-std=rsl2` do on an RSL 1 source; what does `orRslcCapabilities` report; the refusal wording. | A: detected as RSL 2.0; objects that use a layer-1 construct carry the stamp (an `.rslo` and `.slo` format MINOR step, recorded only by such objects, filling `ShaderMetadata::languageVersion`); RSL 1 objects stay unstamped; `-std=rsl2` compiles an RSL 1 source as RSL 2.0 and stamps nothing it does not use; capabilities list the RSL 2.0 layers that compile (an API MINOR step to 1.1.0 and a row in the version table); the refusal says "not supported by this library version yet: a class shader (planned for spec 045)". B: no stamp until layer 2. C: stamp every object compiled under `-std=rsl2`. | A. It honours D12 and 043's deferral, moves no RSL 1 byte, and gives spec 067's capability report something to read. |
| Q7 | Resizable arrays at the edges of the engine: `surface("A", A)`-style message passing into a resizable array (touches the `getMessage` `destBytes`/`TypeMismatch` path, gotcha 28); DSO shadeops taking or returning resizable arrays; `getlights`. | A: none in 044. B: message passing in 044, the others out. C: all in 044. | A. They touch services and the plug-in ABI (`shadeop.h`), which 044 must not step, and each has its own tests. `getlights` needs a light list API 044 does not own. File them as follow-ups. |
| Q8 | Resource and control-flow rules: a maximum length for a resizable array and the behaviour at it; `push`, `pop`, `resize` and `reserve` under a varying condition or loop (the length is uniform, the condition is not). | A: a documented limit (the number is set at plan time from a measurement), an error record once per shader and the array left unchanged at the limit; the length-changing calls under varying control flow are a compile error. B: no limit; the calls under varying control flow resize for the union of lanes. | A. B leaves lane-dependent length undefined, and Pixar's text says nothing about it (unverified). Revisit when a real shader needs it. |
| Q9 | Other RSL 2.0 features in Pixar's 13.5 note that no layer of D11 names: nested returns, short-circuit logical operators (and, or), shader parameters usable without `extern`. | A: not 044; ask the maintainer to assign them to a spec. B: short-circuit in 044, because the `i < arraylength(a) && a[i] != 0` guard idiom needs it. | A. Short-circuiting changes the code generated for every logical operator in existing shaders (the byte guards), so it needs its own decision; until then a guard is written with a nested `if`. Record the idiom in the guide. |
| Q10 | How the arrays and structs are reported to the engine's users when a `.slo` and a `.rslo` disagree at run time (a debugging aid): a "feature present" record in the object. | A: none beyond Q6's stamp. B: a list of the layer-1 features the object uses. | A: the stamp and the format minor version are enough; add B only if the plan finds a loader that needs it. |

## Out of scope

- Class shaders, `public`/`private` members and methods, `this`, the pipeline methods (spec 045); the `Shader` statement and co-shaders (046); plausible shading (047); `closure color` (036).
- Rewriting the parser and removing the compile lock, unless Q1 is answered A.
- Struct shader parameters, resizable struct members, struct member functions and inheritance (Q2, Q3, Q5).
- `getlights`, DSO operands taking resizable arrays, message passing into resizable arrays (Q7).
- Nested returns, short-circuit logical operators and the `extern` relaxation (Q9).
- A change to the RIB grammar, to any option or attribute, to `libRSLShade`'s C API (it must load the new objects but gains no function), or to the closure and light ABIs.
- Fixing #157, #403, #242, #121 or #74.

## Likely overlap with specs 063 and 067

- **Spec 067** (machine interface; its spec is drafted in `../067-machine-interface`): the shared files, if 044 touches metadata, are `src/libshader/include/openrender/ShaderMetadata.h`, the `.rslo` and `.slo` metadata readers, `src/sloinfo/sloinfo.cpp`, the references `Sloinfo_Output137` and `ShaderMetadata_Shipped`, and, if the compiler API gains a capability row (Q6), `src/libshader/compiler/public/RSLCompile.h`, `RSLCompile.hpp` and `metadata-mirror.txt`, which 067's capability report may read. With Q5 answered A, 044 does not extend `ShaderMetadata`; a stamp that fills `languageVersion` (Q6) still reaches `sloinfo --json` as a value of an existing field, which 067's schema (a MINOR addition rule, its FR-025 and Q11) already allows. Tell the 067 session the answers to Q5 and Q6 when they are settled.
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

- "Structs in RSL" (`renderman.pixar.com/resources/RenderMan_20/structsInRSL.html`) and the "RSL Update Guide" (`.../whatsNewInRSL.html`, the RenderMan 20 edition): struct declaration syntax, member functions, inheritance, by-reference member access, initialisers, struct returns, struct shader parameters, storage of struct variables. A search engine's summary of those pages says: structs were added in PRMan 14; members can be of any type including arrays and nested structs; access is by reference; structs can declare member functions and be composed by inheritance; the Plug-in API's `RslStruct` class represents a struct value. This is second-hand and is used only to size the open questions, not to define behaviour.
- RISpec 3.2's absence of `arraylength` was found by searching the transcription for the word, not by reading the function list in full.
- Pixar's behaviour for `push`, `pop` and `resize` under varying control flow, and for a varying element type's interaction with the uniform length: the 13.5 note is silent; unverified (Q8).
- RSL 2.0 as shipped by Pixar is a family of releases (13.5 resizable arrays and classes, 14 structs); that D11 calls "RSL 2.0" the union is the project's reading, not a Pixar document.
