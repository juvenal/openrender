# Contract: the compiler's light-construct and global-scope checks (spec 059)

Covers FR-001 to FR-006, FR-023 and US2. The interface is `oshader` (and the compiler library behind it): what it accepts, what it refuses and
what it prints. Both formats (`.rslo`, `oshader --jit` for `.slo`) go through the same front end, so every rule holds for both.

## C1. Where each construct is accepted

| Shader type | `illuminance` | `illuminate` | `solar` |
|-------------|---------------|--------------|---------|
| surface | accepted | refused | refused |
| volume (`Interior`, `Exterior`, `Atmosphere`) | accepted (extension beyond RISpec 3.2, §12.3, §13.3) | refused | refused |
| light | refused | accepted | accepted |
| displacement, imager, transformation, generic | refused | refused | refused |

A refusal is exactly one error per construct occurrence in the shader's code (an occurrence inside a function counts once, however
many times the function is inlined), and the compile produces no output file:

```
<file>(<line>) Error: "illuminance" is valid only in surface and volume shaders, not in a displacement shader
<file>(<line>) Error: "illuminate" is valid only in light shaders, not in a surface shader
<file>(<line>) Error: "solar" is valid only in light shaders, not in a volume shader
```

`<file>(<line>)` is the keyword's location, through `#include` when the construct sits in a header. The exit status is that of any
compile error (unchanged).

## C2. When the check is made

- At code generation, for code that reaches the shader: the shader body and every function the shader calls, directly or through other
  functions.
- A function that contains a construct and is never called from the shader is not checked, and its presence does not change the compiled
  bytes (US2.4: the bytes equal those of the shader without the function).
- The old shader-level check ("The shader uses some functions or constructs that are not defined for its type") no longer exists.

## C3. Globals

| Global | Valid in |
|--------|----------|
| `L`, `Cl`, `Ol` | surface, light, **volume** (new) |
| every other global | unchanged (`rslo.cpp:1145-1173`) |

- A read in the shader body is checked when it is parsed (unchanged).
- A read in a function defined before the shader body, direct or through `extern`, is checked when the function is inlined into the
  shader, against the shader's type, at the read's own location:
  `<file>(<line>) Error: Variable "L" is not valid in this shader type`. A function never called is not checked.
- A read of `L`, `Cl` or `Ol` outside any `illuminance`, `illuminate` or `solar` block stays legal and silent (decision 1; GitHub #271
  holds a future diagnostic).
- The shipped headers `loc_illum_*.slh` and `standard.slh` compile in every surface that uses them.

## C4. Builtin functions (FR-023)

- A call of a builtin whose shader-type mask excludes the shader's type is refused, once per call site, at the call's location:
  `<file>(<line>) Error: Function "diffuse" is valid only in surface and volume shaders, not in a displacement shader`.
- The check is made at code generation, like C2: a call inside a function the shader never calls is not checked and changes no byte.
- A builtin registered with mask 0 has no restriction (`bake3d`, `texture3d`, DSO operands, the message-passing builtins, and so on).
- The masks (final, ruling Q5):

| Builtins | Valid in |
|----------|----------|
| `Du`, `Dv`, `Deriv` | surface, displacement, volume, light (the light half relaxes master's mask; RISpec §15.1 states no restriction; imager, transformation, generic only if the Phase 2 runtime check shows a derivative is defined there) |
| `ambient`, `diffuse`, `specular`, `phong`, `clearlighting`, `lightsource` | surface, volume (the volume half is an extension beyond RISpec 3.2 §15.6, which ties them to surface `illuminance`, like volume `illuminance` itself) |
| `specularbrdf` and every other builtin | every shader type |

- Measured: none of the 319 shipped and test shaders that compile (332 on the merged tree) is refused, with the starting masks or with these.

## C5. Not changed

- The nesting rule of RISpec §13.3 (no `illuminance` inside `illuminance`, and so on) is not enforced.
- `lightsource()` outside an `illuminance` block in a surface stays legal and silent (decision 1's reasoning; RISpec §15.6's "only
  available inside illuminance blocks" is enforced only as far as the shader type).
- The `.rslo` and `.slo` formats and every compiled byte of a shader that compiled before, except where an IR-pass change explains it
  (contracts/ir-pass-light-constructs.md).
