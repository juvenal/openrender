# Contract: `reference` parameters

Implements FR-002, FR-009, US4. Research R7 to R9.

## Declaration (`libRIBCommon`: `variable.l`, `variable.y`, `rendererc.h`)

```text
"reference <type> <name>"        type: float | color | point | vector | normal | matrix   (accepted)
"reference string <name>"        parses; refused by the consumer check (an RSL string cannot be varying: A4, Q7)
"reference <type>[n] <name>"     parses; refused by the consumer check (arrays: FR-002)
"reference struct ..." / "reference bxdf ..."   do not parse ("not declared")
```

`int parseReference(CVariable *, const char *declaration)` (new, `variable.h`, same grammar) answers `container = CONTAINER_REFERENCE`, `type` = the target type,
`numItems` = n or 1, `numFloats = 1`. No class keyword may be combined with `reference` (`"reference varying color x"` does not parse). `parseVariable()` refuses
a `reference` declaration (FALSE, as for any unknown word: the scanner recognises `reference` as a keyword only while `parseReference()` runs, so under `parseVariable()` a parameter named
`reference`, `"float reference"`, parses exactly as today), so the new class never reaches an existing call site. `CONTAINER_REFERENCE` is appended to `EVariableClass` (no
existing value moves).

### Who accepts it

| Path | Behaviour |
|---|---|
| `Pattern`, `Surface`, `Displacement`, `Bxdf` | split from the literals and checked (below) |
| `LightSource`, `AreaLightSource`, `Atmosphere`, `Interior`, `Exterior`, `Imager` | the statement is refused: `error(CODE_INCAPABLE, "Ri%s \"%s\": parameter \"%s\" is a reference; a %s shader takes no reference parameters (only Pattern, Bxdf, Surface and Displacement do), the statement is refused\n", ...)`; nothing is loaded or keyed; the light paths clear `pendingInstanceKey` |
| primitives (`parameterListCheck`, `rib.y`) | after `parseVariable()` fails, `parseReference()` is tried only to word the error: `error(CODE_BADTOKEN, "Parameter \"%s\" is a reference; a reference parameter is accepted only by Pattern, Bxdf, Surface and Displacement\n", ...)` |
| `Declare`, `Attribute`, `Option`, `DisplayChannel`, `Hider`, every other existing call site | unchanged: `parseVariable()` refuses the declaration and the site reports it as not declared, as today |
| `ribOut` `writePL` (both overloads) | after `parseVariable()` fails, `parseReference()`: the value is written as one string, `"reference color Kd" ["chk:Cout"]` |

## Split (renderer core, one helper used by the four statements)

For each `(tokens[i], params[i])`: `parseReference(&tmp, tokens[i])` first (a declared variable can never be a reference). A `CONTAINER_REFERENCE` entry becomes an
`SStagedReference{handle, output, parameter = var.name, declaredType = var.type, numItems = var.numItems, valueCount}`; every other entry stays a literal, in order.
The split itself refuses (the statement is refused, nothing bound or keyed), checking in this order and reporting the first failure only:

| # | Condition | Diagnostic (`error(...)`, one line, ends `the statement is refused`) |
|---|---|---|
| 1 | `type` not in {float, color, point, vector, normal, matrix} | `CODE_BADTOKEN` "... reference parameter \"%s\" has type %s; accepted: float, color, point, vector, normal, matrix" |
| 2 | `numItems != 1` | `CODE_BADTOKEN` "... reference parameter \"%s\" is an array; arrays cannot be connected" |
| 3 | value is not exactly one string | `CODE_BADTOKEN` "... reference parameter \"%s\" takes one string \"handle:output\"" |
| 4 | no `:`, empty handle or empty output (split at the last `:`) | `CODE_BADTOKEN` "... reference parameter \"%s\": \"%s\" is not of the form handle:output" |
| 5 | the same parameter named twice (two references, or a reference and a literal) | `CODE_BADTOKEN` "... parameter \"%s\" is given twice" (R9; O-5, approved 2026-12-03) |

## Resolution and checks (Shading, in `ShaderGroupBuilder::shader()`/`node()` and `buildBxdfNetwork()`, before any key)

Every diagnostic names the statement, the consumer shader (or Bxdf), the parameter, the handle and the reason. In order:

| # | Condition | Diagnostic |
|---|---|---|
| 6 | `attributes->patterns.lookup(handle)` is null (never defined, defined in a closed scope, defined later, or a cycle) | `CODE_BADHANDLE` "... parameter \"%s\": no pattern node \"%s\" is defined in this scope at this statement" |
| 7 | the node has no parameter called `output`, or it is not an `output` parameter, or it is an array | `CODE_BADTOKEN` "... node \"%s\" (shader \"%s\") has no output \"%s\"; its outputs are: a, b, c" (or "has no output parameters") |
| 8 | the consumer has no such parameter (shader) / no such parameter (Bxdf table) | `CODE_BADTOKEN` "... shader \"%s\" has no parameter \"%s\"" |
| 9 | the consumer parameter is an `output`, an array, or `STORAGE_GLOBAL` | `CODE_BADTOKEN` naming which |
| 10 | Bxdf only: the table is older than 1.1.0, has no `buildPoint`, or `connectable[p] == 0` | `CODE_INCAPABLE` "Bxdf \"%s\": parameter \"%s\" cannot be connected" |
| 11 | the declared type differs from the consumer parameter's type | `CODE_BADTOKEN` "... declared reference %s but parameter \"%s\" of \"%s\" is %s" |
| 12 | output type vs parameter type: neither equal nor the color/point-like pair | `CODE_BADTOKEN` "... output \"%s\" of \"%s\" is %s, parameter \"%s\" is %s: the types must match" |
| 13 | a varying output into a uniform parameter | `CODE_BADTOKEN` "... output \"%s\" of \"%s\" is varying; parameter \"%s\" of \"%s\" is uniform and must be declared varying to be connected" |

Accepted with a warning: the pair `color` and `point`/`vector`/`normal`, either way: `warning(CODE_CONSISTENCY, "... implicit conversion between %s output \"%s\" of \"%s\" and %s parameter \"%s\": the three values are copied as they are and may not give the desired result\n")`,
once per connection, at the statement. For a Bxdf, an `OR_BXDF_COLOR` parameter counts as `color` and an `OR_BXDF_FLOAT` parameter as `float`; `OR_BXDF_INT` and
`OR_BXDF_STRING` parameters are never connectable.

A refused statement changes no binding, takes no instance key, leaves `pendingInstanceKey` as it was (0 outside a light statement) and defines no handle.

The reference rules apply only to a shader that loads. A `Surface` or `Displacement` with references whose shader is **not found** (or is of another type) behaves
exactly as today: the shading system's diagnostic, and the slot is bound to nothing. A `Pattern` whose shader is not found defines nothing.

## Container rule

| Output | Parameter | Run-time copy |
|---|---|---|
| varying | varying | `numFloats * numVertices` floats |
| uniform | varying | broadcast to every vertex |
| uniform | uniform | `numFloats` floats |
| varying | uniform | refused (#13) |

A Bxdf parameter is per point whatever the output's container.
