---
title: "File format versions"
date: 2025-12-10
---

The two compiled shader formats each carry a version of their own, separate from openRender's release number: `.rslo`, the interpreter's text format, and `.slo`, the LLVM bitcode the JIT runs. The renderer checks a shader's version before it loads it, so a shader compiled for an incompatible format is refused with a message instead of being misread.

## The rule

A version is `MAJOR.MINOR.PATCH`. A renderer reads a shader when:

- the shader's MAJOR equals the renderer's, and
- the shader's MINOR is not greater than the renderer's.

The PATCH is never checked.

A MAJOR change is one that no older or newer renderer can survive: the layout of an instruction's operands or the functions compiled code calls changed. A MINOR change only adds: a shader may use something an older renderer lacks, but everything an older shader uses keeps its meaning.

## Current versions

| Format | Version | Written as |
|---|---|---|
| `.rslo` | 2.0.0 | a `#!version` line at the top of the file |
| `.slo` | 2.1.0 | the named metadata node `openrender.slo.format` |

A `.slo` module records the lowest version that can read it: 2.1.0 only when the shader calls a DSO shadeop, 2.0.0 otherwise.

| Format | Version | Change |
|---|---|---|
| `.rslo` | 1.0 | The format before versioning. |
| `.rslo` | 2.0 | Every instruction that draws samples (`random`, `urandom`, `trace`, `transmission`, `visibility`, `gather`, `occlusion`, `indirectdiffuse`, `illuminance`, `texture`, `environment`, `shadow`) carries its call site as an extra operand. |
| `.slo` | 1.0 | The format before versioning; a module with no version record counts as 1.0.0. |
| `.slo` | 2.0 | The same change as `.rslo` 2.0: the runtime functions take the call site as a last argument. |
| `.slo` | 2.1 | Calls to DSO shadeops. |

## When a shader is refused

A `.rslo` file from another format gives a warning that names the file and contains:

```
Version mismatch: this file is .rslo format 1.0.0, this renderer reads format 2.0.0 (same major, minor up to 0); recompile the shader with oshader
```

A `.slo` module from another format gives an error that names the shader, its file, its format and the format the renderer reads, and ends by asking you to recompile it with `oshader --jit`. A module with no version record is reported as 1.0.0.

Either way the renderer then tries the shader's other format: a refused `.slo` falls back to the `.rslo` of the same name, and the reverse. When no format loads, the statement fails with `Failed to find shader`. The fix is to recompile the shader with the current `oshader`.

A `.rslo` file with no `#!version` line is read without a check. `sloinfo` prints the mismatch message for a `.rslo` file of another format and goes on listing what it can read.
{.warn}

## Plug-ins

Display drivers, DSO shadeops, procedural and implicit-surface modules follow their own interface versions, checked when the module is loaded. See [Plug-in ABI](/manual/reference/plugin-abi).
