# Data Model: RSL 2.0 Layer 1

Names are proposals for the implement stage; the fields and rules are what the contracts need.

## Compiler

### Language state (`CScriptContext`)

| Field | Meaning |
|---|---|
| `languageLevel` | RSL 1 or RSL 2.0; set by `compile.cpp` before the parse |
| `layer1Used` | Set by the first layer-1 construct the parser accepts; never cleared. Selects stamp, minor version and checked accesses |
| `structTypes` | Registry: name to `CStructType`, owned by the context, so nothing is process-wide (FR-027) |
| `structValueBefore`, `indexDepth` | The lexer's state for `.` (research R5). In the context, so each compile starts clean |
| `varyingDepth` | Depth of varying regions during code generation; follows inlined calls |

### `CStructType`

| Field | Rule |
|---|---|
| `name`, `where` | Unique; file and line for "already defined at" |
| `members` | Ordered: name, mask with storage (or none declared), `structType` or null, array length or 0 |
| `leaves` | Flat list of basic-type members with their path and the product of the array lengths on the way |

Built when the closing brace is read; a struct with an error is registered as broken, so that later uses give no second error.

### Aggregates

A struct variable is an entry in the scope with `SLC_STRUCT`, its `structType`, its own array shape (none, fixed N, resizable) and the list of
its leaf `CVariable`s. The entry is never emitted; the leaves are, as ordinary variables. A formal and a function's return value have the same
shape. A resizable variable is a `CVariable` with a `resizable` flag and element mask.

A struct-valued expression carries its `structType` and can give, for a leaf number, the expression that reads it and the one that writes it.
Four kinds: a variable, an element of an array of structs, a member of another struct value, a call.

### Detection result

`level`; the first layer-1 construct; the first unsupported construct; for each the phrase, file, line, and the spec that adds it.

## Engine

### Array header (a local slot)

| Field | Type | Meaning |
|---|---|---|
| `data` | pointer | The current block, null before the first growth |
| `length` | int | In elements, 0 to the limit |
| `capacity` | int | As the shader sees it; 0 after `resize(a, 0)` |
| `allocated` | int | Elements the block holds; `capacity <= allocated` |
| `items` | int | Items per element (a member array's length), 1 otherwise |
| `lanes` | int | Points the block was made for; 1 for uniform elements |

Address of item `k` of element `i` at point `p`: `data + ((i*items + k) * lanes + p) * components`.

States:

```text
zeroed by prepare() --reset--> empty (length 0, capacity 0)
empty --resize n, push, reserve, copy--> in use (0 <= length <= capacity <= allocated)
in use --pop, resize smaller--> in use, same capacity
in use --resize 0--> empty, block kept
any --end of the shader execution--> gone (threadMemory restored)
```

### Shader description (`CShader`)

| Field | Meaning |
|---|---|
| `languageVersion` | "" or "2.0", from the object |
| `arrayErrors` | Atomic bits: index, empty pop, bad length, limit, copy. Set with `fetch_or`; the caller that sets a bit reports |

### `TArgument`

`numItems` and `varyingStep` become `int`. For a header slot the operand carries the **element's** components and step, so an instruction
needs no type information from the header.

## Validation rules from the requirements

| Rule | Where it is enforced |
|---|---|
| Struct shape (FR-001, FR-005) | At the definition |
| Types and storage in assignments and calls (FR-002, FR-006) | In the expression's construction, as for basic types |
| Fixed or resizable (FR-009, FR-011) | At code generation, after the formal is mapped to its actual |
| Uniform region (FR-013) | At code generation, in the pass that collects variables, once per call site |
| Length and index ranges (FR-012, FR-015) | In the `op_*` function |
