# Contract: the compiler's traced-`shadow()` warning (spec 060; FR-020, FR-021; the shadow half of #271)

## When it fires

All of the following, evaluated at code generation in the variable-collection traversal (spec 059's place, gotcha 48), after user functions are
inlined at their call sites:

1. the builtin is `shadow` (any of its four signatures);
2. its first argument is a string literal equal to `"raytrace"` or `"shadow"` (a variable or a parameter never warns: US4-5);
3. the shader being compiled is not a `light` shader;
4. the call is not inside any `illuminance` body on the current inlining path (`illuminanceDepth == 0`).

Once per call site (source file and line) per compile. A function containing the call that is called only from inside `illuminance` never warns
(FR-021); called once inside and once outside, it warns once, at the call's own location.

## What it says

```
<file>:<line>: warning: shadow("raytrace") outside illuminance in <a surface|a volume|a displacement|an imager> shader answers 0: call it inside illuminance or from a light
```

`<file>:<line>` is the `shadow()` call's position (as spec 059's `errorAt`), the quoted name is the literal written (`"raytrace"` or
`"shadow"`). It is a warning record of the library (`RSLCompile.h` diagnostics, severity warning); `oshader` prints it on stderr in its usual line
format and in `--diagnostics=json`.

## What it does not do

- It never fails a compile: the status stays `OR_STATUS_OK`, `oshader` exits 0.
- It writes nothing into the object: `.rslo` and `.slo` bytes are those of a compile without it (`Shaders_BytesUnchanged`,
  `ShaderCompilerImmutability`, `Compiler_Bytes137` unaffected).
- It does not diagnose reads of `L`, `Cl` or `Ol` outside a block (the other half of #271, out of scope: FR-022).

## Known shaders that print it

`tests/visual/shaders/shadow_nolight_surface.sl` and `shadow_afterloop_surface.sl` (#236's tests of the misplaced call, by design): the named exceptions
(approved, Q2). Each has two traced calls on separate lines (the float and the colour form), so each prints the warning once per call site: two each, lines 7 and 8 and lines 8 and 9, four in all. `Compiler_NoNewShadowWarnings` asserts exactly those four and that every shipped shader and every
other test shader prints nothing new (M9). `tests/closures/shaders/cl_gate_probe.sl` is not an exception: it is moved inside `illuminance` at the end of Phase 3, before this warning exists.
