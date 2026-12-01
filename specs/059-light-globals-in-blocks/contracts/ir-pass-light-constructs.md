# Contract: the JIT emitter and the IR passes around light constructs (spec 059)

Covers FR-014 to FR-016, FR-020, FR-022, FR-024, FR-025, FR-026 and US6. The IR passes run once, before both emitters, so each rule changes `.rslo` and `.slo` alike.

## E1. The JIT emitter refuses an `illuminance` it cannot lower

`emitLLVMBitcode()` accepts an `illuminance` instruction with 3, 4, 5 or 6 operands (the four forms `CIlluminationLoop::getCode`
emits) whose `P`, `N`, angle, labels and category resolve. Any other count, or an operand that does not resolve, makes it return
`false`, write no `.slo`, and print one message naming the construct and the operand, in the form of `illuminate`'s and `solar`'s:

```
llvmEmitter: in '<function>', the operands of 'illuminance' do not resolve (<what was expected>)
```

(printed through 043's `emitterMessage()` if spec 043 has merged by then). The body is never emitted unmasked. GitHub #237 (the
general case) is unchanged.

## P1. ConstFold: light constructs and `gather` are control-flow boundaries; `else` adds no depth (FR-015, FR-024, FR-025)

`illuminance`, `illuminate`, `solar` and `endilluminance`, `endilluminate`, `endsolar` join `forbegin`, `forend`, `if`, `else`,
`endif`:

- A variable assigned anywhere inside a light construct is not a known constant at the construct's begin, at its end, or at any
  boundary inside it. Example: `x = 1; illuminance(P) { y = x * 2; x = 5; } z = x + 1;` keeps `y = x * 2` and `z = x + 1` as
  run-time operations.
- A variable not assigned inside the construct keeps its known value inside it (no folding is lost for loop-invariant constants).
- `gather` (depth +1) and `gatherEnd` (depth -1) are boundaries in the same way, and `gatherElse` is a boundary inside the same nesting level (it flushes and does not change the depth), in the same change: a value the
  `gather` body or its `else` part assigns is not carried past either boundary, and a value known before the construct is not carried
  into it for a variable the construct assigns.
- **`else` adds no depth (FR-025, ruling Q6)**: the nesting depth is balanced across `if`/`else`/`endif` (`if` +1, `endif` -1, `else` a flushing boundary inside the same level; it counted +1 before, leaving the
  depth one too high for the rest of the function). A variable known at a boundary and written nowhere inside the construct is foldable after its end and across the boundaries that follow it. The case that is red on the starting compiler (measured, research R9): `if (c) { y = 2; } else { z = 3; }  x = 1;  if (d) { v = 4; }  w = x + 1;`
  folds `w` (it did not: `x`, assigned after the construct, was flushed at the later `if`). `x = 1; if (c) { y = 2; } else { z = 3; } w = x + 1;` already folded on the starting compiler (a green control). A variable written in the `if` branch or in the `else` branch is never folded after the `endif`, and the `if` branch's value is not read as a
  constant in the `else` branch: `x = 1; if (c) { x = 2; } else { z = 3; } w = x + 1;` keeps `w = x + 1`.

## P1b. ConstFold: an operand write ends a known value (FR-022)

A variable written by an instruction's operand (P3) is not a known constant after that instruction, and counts as assigned inside a
construct when the instruction is inside one. Example: `float d = 0; lightsource("x", d); if (d < 1) ... (1 - d)` keeps the comparison
and the subtraction. This is what makes the shipped `brushedmetal` and `cel` honour `__nonspecular` and `__nondiffuse`.

## P2. LICM and CSE: operand-written outputs are definitions

- LICM: an output written through an operand inside a light construct is a definition inside it (`loopDefs`), so a pure reader of it is
  never hoisted before the construct.
- CSE: after an instruction that writes a variable through an operand, no earlier expression of that variable is reused.

## P3. One list of operand-written outputs

`irOperandOutputs(instr)` is the only definition: the message builtins' last operand; `gatherHeader`'s operands 6, 8, ...;
`occlusion`'s and `indirectdiffuse`'s operands 4, 6, .... UniformLifting, LICM, CSE and ConstFold call it. Moving
UniformLifting onto it changes no compiled byte.

## P5. LICM hoists a loop-invariant pure instruction, soundly (FR-026, ruling Q7)

`licmFn` hoists out of `illuminance`/`illuminate`/`solar` and `for`/`while` (`forbegin`/`forend`), to just before the loop-begin instruction, and never out of a `gather`. An instruction is hoisted only if all of these hold (research R14):

1. its opcode is in `isPure`, not `setxcomp`/`setycomp`/`setzcomp`, and it has no stochastic call-site ordinal;
2. it sits at nesting depth 0 of the loop body (not in an `if`/`else`, an inner loop or a `gather`);
3. no operand is defined in the loop: not the result of any instruction of the range, not an output of `irOperandOutputs()` (P3), not `L`, `Cl` or `Ol` when the loop is, or contains, a light construct, not an output of a `gatherHeader` inside the loop; a builtin that reads the light globals implicitly (`diffuse`, `specular`, ...) is not pure, so it stays and keeps its dependents;
4. its result is a local or temporary of the module (not a global, parameter, output or array), is the result of exactly one instruction of the range (this one), is not read by it or by an earlier instruction of the range, is not written through an operand in the range, and is not referenced anywhere outside the loop body.

Hoisting evaluates the instruction under the loop-entry mask instead of the body's mask. Every lane that reads the result in the loop computes the same value and no other lane observes it, because the operands cannot change in the loop, the opcode is pure and cannot trap, and the result is unreferenced outside the loop (condition 4); a varying `if` inside the body makes an instruction depth 1 and keeps it in the loop (condition 2). The pass iterates: an instruction invariant for an inner and an outer loop leaves both; one invariant only for the inner loop leaves only that one. Example: `illuminance(P) { float k = a * b; Ci += Cl * k; }` with `a`, `b` defined before the loop and `k`'s register used nowhere else computes `a * b` before the `illuminance`; `Cl * k` stays (P5.3), and so does `diffuse(N)`.

## P4. What may change in compiled bytes (FR-020)

- A compiled shader changes only where a pass stopped folding, merging or hoisting across a light construct or an operand write, or where ConstFold now folds more because `else` no longer adds to the depth (FR-025).
- Measured at plan time (research M4, M5):
  - no compiled shader has a mis-hoisted reader (LICM moved nothing at all: research R14; with P5 it hoists, and what that moves is measured at implement, listed and justified shader by shader);
  - P1b moves `brushedmetal` and `cel` (`.rslo` and `.slo`), and no other shader: of the 36 constant-initialized destinations in the plan-stage inventory (319 compiled shaders), only theirs lost a read (the 13 shaders the merge added add none that loses a read); no image of the starting tree's scenes changes;
  - P1's light-construct rule can move only shaders whose compiled code holds a light construct (27 shipped), its `gather` rule only the
    ten that hold `gather` (five shipped, five test, the fifth being spec 035's `cl_gate_probe`);
  - P1's `else` rule (FR-025) can fold more in any shader whose code holds an `else`: **its byte bound is to be measured at implement** (the inventory comparison and `Shaders_BytesUnchanged`), not assumed; every shader that moves
    for it is justified one by one and keeps its image byte-identical (only constant folding changed).
- `brushedmetal` and `cel` are re-captured with their reason (SC-011), and so is every other shader the `else` rule moves, each with its own justification (SC-014). A contract check that reads a refused destination and fails once P1b
  is in is a runtime finding to report, never a reason to re-capture (those reads are not folded today, so none is expected).
- Every moved shader is listed with its cause before `Shaders_BytesUnchanged` or `ShaderCompilerImmutability` is re-captured; nothing
  that has not been justified is re-captured.
