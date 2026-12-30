# Contract: formats, loaders and the compiler API

Option C of Q16. Version rule: the minor of a format only says which `oshader` wrote the object (and makes an older loader warn); the language marker says whether a renderer can run it; the
class record is the refusal for a renderer that predates this spec. The marker is "1.0" or "2.0" and is never a version number. It is "2.0" for a class object, for any object that uses a construct of layer 1 or 2, and for an object that uses a plain `break` or `continue` inside `illuminance`, `illuminate` or `solar` (Q26; such an object has no class record and stays `.rslo` 2.1.0 / `.slo` 2.3.0); every other object keeps "1.0".

## History rows (one row each, in `rsloFormat.h`, `formatVersion.h`, `llvmJit.cpp` comments and the compiler's table)

| Format | Version | Meaning | Written by |
|---|---|---|---|
| `.rslo` | 2.1.0 | #497's: every new object, `#!format 1.0` or `2.0` | every object with no class entry point |
| `.rslo` | **2.2.0** | an object with class entry points: a `#!class` record and per-entry code sections, marker `2.0` | every class object (a class defines at least one pipeline method, D1; `begin` is synthesised when the class has initialised members and no `begin()`) |
| `.slo` | 2.3.0 | #497's: `openrender.slo.format` {2,3,0}, `openrender.shader.version` "2.3.0", `openrender.shader.format` | every object with no class entry point |
| `.slo` | **2.4.0** | a class object: the node `openrender.shader.class` and per-entry functions, no plain `<name>` | as above |
| Compiler API | **1.3.0** | `rsl2Layers` bit 1 (layer 2) set; capabilities name 2.2 / 2.4 for class objects | the library |
| `sloinfo --json` | **1.2.0** | additive `class` object | `sloinfo --json` |

`orender --events` and `--capabilities` stay at 1.0.0 (the capability report names no format or compiler-API version).

## `.rslo` 2.2.0 text

```text
#!version 2.2.0
#!format 2.0
#!name <shader>
<shader type word>
#!class <kind>
#!entry <name>          (one line per entry, in pipeline order)
#!parameters:
  ...parameters, then members: "<type> <name> ... member" or "... public member"
#!variables:
  ...
#!Init:
  ...parameter defaults, member initialisers, construct() body
#!Code begin:
  ...
#!Code surface:
  ...
```

- `#!class` and `#!entry` appear once, after the shader type word and before `#!parameters:`. Each `#!Code <name>:` section appears once, after `#!Init:`, in the order of the `#!entry` lines;
  an entry with no section or a section with no `#!entry` is a refusal.
- The `member` word is accepted only in an object that has a `#!class` record.

### What an older renderer does (measured, 2026-12-29; recorded as evidence, not as a promise)

The engine loader and the inspection parser read `#!version 2.2.0` and warn once about the newer minor, then fail on the `#!class` line with `syntax error`: the grammar is
`start: rsloType rsloParameterDefinitions rsloVariableDefinitions rsloInit rsloCode rsloEmptySpace`, so a record between the type and `#!parameters:` matches nothing. The shader is not
found and a classic shader of the same name in another format may be used instead (that is the format fallback, and it is a different shader by construction).

## `.slo` 2.4.0

- `<name>_init`: parameters, member initialisers, `construct()` body (the init of a classic shader, extended).
- `<name>.<entry>` for every entry; **no function named `<name>`**.
- Named metadata `openrender.shader.class`: `kind`, then the entry names in order, then the members (`name`, type word, storage word, `public`). `openrender.shader.format` is "2.0".
- Bind (`CLLVMJitEngine`): reads the class node first; a class module resolves `<name>_init` and every `<name>.<entry>`; a module with no class node resolves `<name>` as today. A class node
  in a module of `openrender.slo.format` below 2.4 is refused; a missing entry function is a refusal naming it.

### What an older renderer does

It warns about the newer minor (`formatVersionVerdict`), ignores the unknown named node (measured), looks up `<name>` and `<name>_init` only and fails with `Cannot bind JIT shader ... stale or
incompatible` because `<name>` is not defined (measured by accident with a misnamed module, 2026-12-29). The `.rslo` of the same shader name, if any, is then tried by the format fallback.

## What a new loader does

| Input | Result |
|---|---|
| 2.1 / 2.3 object, marker 1.0 or 2.0 or none | as #497 |
| 2.2 / 2.4 object with the class record or node | a class object |
| 2.2 / 2.4 object with no class record or node | a classic object (the minor is only informational) |
| class record or node in a 2.1 / 2.3 object | refused: `RSL class record in an object of format <v>` |
| `#!<unknown word>` anywhere | refused with `syntax error`, as today (the pin of FR-026) |
| `member` word with no `#!class` record | refused |
| marker other than "1.0" / "2.0" | refused with #497's text |
| major other than 2 | refused with #497's text |

The engine loader (`shading/rslo.{y,l}`), the inspection parser (`runtime/rslo.{y,l}`), the `.slo` loader (`llvmJit*.cpp`, `sloLoader.cpp`) and `libRSLShade` (which reads the same two
parsers from buffers) say the same refusal texts.

## The refusal pin (FR-026, Q17)

Fixtures: `class_rslo_2_2.rslo` (a hand-written object with the class record, built by a script from a classic object) and `class_slo_2_4.slo` (a classic `.slo` module with its `<name>`
function renamed and the class node added). Part a (phase 1, unchanged loaders) records each loader's output; part b (phase 5 onward) keeps the generic rules: unknown `#!word` is a syntax error,
a class record below 2.2 is refused, a non-class module with no `<name>` fails to bind, and a classic shader of the same name in the other format is never replaced by the class object.

## Compiler API 1.3.0

`OrRslcCapabilities::rsl2Layers` bit 1 (layer 2) is set; `compilableLanguages` unchanged; the seven records that say `planned for spec 045` are gone (`Rsl2_NoInterimRefusals`); the records for 046
and 047 stay. `orRslcResult` gains no field; the class record of the object is read by the metadata API, as 044's marker is. History row and `RSLCompile.hpp` comment move together
(`Compiler_ApiVersion`).
