# Contract: Opcodes and Run-time Behaviour

Internal to openRender: the compiler writes these instructions and the engine runs them. The opcode names are part of the `.rslo` 2.1 format
and the `op_*` names of the `.slo` 2.3 format. Types: `f` float, `v` triple, `m` matrix, `s` string.

## 1. Instructions

First operand first; "arr" is a header slot.

| Opcode | Operands | Action |
|---|---|---|
| `rareset` | arr, n | Declaration point: length 0, items per element `n` (more than 1 for a member array); the block is kept |
| `raresize` | arr, len | Length becomes `floor(len)`; new elements zero; 0 also sets capacity 0 |
| `raresizedef{f,v,m,s}` | arr, len, def | As `raresize`, but each new element takes the uniform value `def` (`items` values: a member array's default list) at every lane. Written for each leaf of a resizable array of structs, with the leaf's default, in place of `raresize`, and for `S a[n]` after `rareset`. One body with `raresize`, shared by the interpreter and the JIT: the fill is the last step of the same function |
| `rareserve` | arr, len | Capacity at least `floor(len)` |
| `ralength`, `racapacity` | dest, arr | Uniform result, in elements |
| `rapush{f,v,m,s}` | arr, src | Appends one element (`src` holds `n` items) |
| `rapop{f,v,m,s}` | dest, arr | Last element to `dest`, length minus one |
| `raload{f,v,m,s}` | dest, arr, idx | Checked read |
| `rastore{f,v,m,s}` | arr, idx, src | Checked write |
| `racopy{f,v,m,s}` | arr, arr | Resizes the destination and copies |
| `rafill{f,v,m,s}` | arr, array, len | Fixed source to resizable destination |
| `radrain{f,v,m,s}` | array, len, arr | Resizable source to fixed destination, lengths compared at run time |
| `acopy{f,v,m,s}` | array, array, len | Fixed to fixed, lengths already checked |
| `acmp{f,v,m,s}` | dest, array, array, len | Whole-array `==` of two fixed arrays of the same length: per active point 1 when every element is equal, else 0; a uniform destination, computed once, when both arrays are uniform (struct `==` relies on it, FR-034). Two fixed arrays of different constant lengths fold to 0 at compile time and emit nothing. Same body as `racmp` |
| `racmp{f,v,m,s}` | dest, arr, arr | Whole-array `==` when either side is resizable (a fixed side is passed with its length): per active point 1 when the lengths are equal and every element is equal, else 0; different lengths give 0 without reading elements. `!=` is its negation |
| `chkload{f,v,m,s}` | dest, array, idx, len | Checked read of a fixed array |
| `chkstore{f,v,m,s}` | array, idx, src, len | Checked write of a fixed array |
| `chkindex` | dest, i, j, n | `floor(i)*n + floor(j)`, or -1 when `floor(j)` is outside `[0, n)` or `floor(i)` is below 0 or not a number (the rule of every array index; Phase 8, maintainer 2026-12-26) |

**Struct `==` and `!=` (S6) need no opcode of their own.** Structs are lowered to one variable per leaf member (research R4), so the
compiler emits one existing comparison per leaf and joins the results with the existing `and`:

| Leaf | Comparison |
|---|---|
| `float` | `feql` |
| `color`, `point`, `vector`, `normal` | `veql` |
| `matrix` | `meql` |
| `string` | `seql` |
| fixed-length array member | `acmp{f,v,m,s}` |

Two whole arrays of structs (`a == b`, maintainer 2026-12-21) compare one leaf array at a time with the whole-array opcode, `acmp` when both
are fixed and `racmp` when one is resizable, joined with `and`. Different lengths give 0 from the first comparison, as they do for one array.

`!=` is the `not` of the joined result. Each of these runs per point when one operand is varying and once when both are uniform, so the
result is varying exactly when some member is varying, and the two backends agree because both already run these opcodes. A struct of one
leaf emits one comparison and no `and`.

`chkload`, `chkstore`, `chkindex`, `acopy` and `acmp` are used only in an object with a layer-1 construct. An object without one uses `ffroma`,
`ftoa` and their siblings exactly as today. No opcode of this table appears in the init code of a shader (parameter defaults).

## 2. Execution

1. Each instruction is one call for the batch, whatever the storage of its operands, to the same C++ function from the interpreter and from JIT
   code. An operand comes with its step (0 for uniform).
2. Every instruction does nothing when no point is active. A length instruction otherwise acts once.
3. A load, a store, a push and a pop touch the active points only. The other points of a new element hold 0 or "".
4. A uniform array has one value per element. Writing one takes the value of the uniform operand.
5. `lanes` is the state's `numVertices` at the first growth in an execution and does not change during it (asserted in debug builds).
   It includes the derivative points: nothing is sized from `numRealVertices`, which can be a third of it when a ray hit is shaded. A test
   uses a resizable array inside `gather` and under a derivative call in both formats.
6. None of these instructions draws a random number, so no sample stream and no call-site ordinal moves.

## 3. Storage

- The header is 32 bytes at most, in a local slot zeroed by `prepare()`.
- A growth takes a block from the context's `threadMemory`: capacity = min(limit, max(needed, 2 * capacity, 8)). The used elements are copied
  and the rest is zeroed. The old block is not returned before the execution ends.
- All memory is released when the bracket of the shader execution closes. Nothing is kept between executions, frames or threads.
- A header is never copied: passing an array to a function passes the slot.

## 4. Limits and errors

| Constant | Value | Where |
|---|---|---|
| `kMaxResizableLength` | 4,096 (M4) | `src/common/rslArrayLimits.h`, read by the engine; the guide quotes it |

Errors, the values they give and their messages are in [diagnostics.md](diagnostics.md) section 3. Each kind is reported once per shader
description, whatever the number of threads, points and instances, and the shader goes on.

## 5. JIT

Each opcode has an entry in `kHandledOpcodes` and a dispatch case. In the phases where only the interpreter runs them the case stops the
compile with a record. `op_*` functions are found at bind time like the existing ones (gotcha 3). `.slo` modules declare only the functions
they call.

## 6. Passes

| Pass | Rule |
|---|---|
| DCE | No new opcode is pure: none is removed. A `push`, `resize`, `reserve`, `rastore` and `chkstore` count as reading their first operand |
| ConstFold | A constant known for an array or a scalar written by an instruction is dropped; `rapop`'s array comes from `irOperandOutputs()` |
| CSE, LICM, uniform lifting | No new opcode is merged, hoisted or lifted |
