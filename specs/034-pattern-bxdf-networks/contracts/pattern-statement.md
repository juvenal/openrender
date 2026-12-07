# Contract: the `Pattern` statement (Scene Interface, renderer core, bindings)

Implements FR-001, FR-003 to FR-008. Research R4, R13, R14.

## RIB

```text
Pattern "<shader>" "<handle>" <parameterlist>
```

- `rib.l`: the keyword `Pattern` returns `RIB_PATTERN`.
- `rib.y`: one rule, `RIB_PATTERN RIB_TEXT RIB_TEXT ribPL { RiPatternV($2, $3, numParameters, tokens, vals); }`. There is no one-string form: a missing handle
  is a syntax error (`Pattern "checker" "float frequency" [8]` fails to parse at `[8]`).
- The parameter list takes literals (`"float frequency" [8]`) and references (`"reference float scale" ["n1:result"]`, contracts/reference-parameters.md).

## C API (`src/ri/parse/ri.h`, `ri.cpp`)

```c
RtVoid RiPattern(RtToken name, RtToken handle, ...);
RtVoid RiPatternV(RtToken name, RtToken handle, RtInt n, RtToken tokens[], RtPointer params[]);
```

`RiPatternV` runs `checkAttribute("RiPattern", VALID_BXDF_BLOCKS)` (an error inside `ObjectBegin`, RISpec 3.2 section 5.10, GitHub #207, the `Bxdf` rule) and
forwards to `renderMan->RiPatternV(name, handle, n, tokens, params)`.

## Back-ends

| Back-end | `RiPatternV` |
|---|---|
| `CRiInterface` (base) | ignores the statement, no diagnostic (the preview and every light session inherit it, as for `RiBxdfV`) |
| `CRibOut` | writes `Pattern "name" "handle"` and `writePL(n, tokens, params)` on one line, in statement order (D5) |
| `CRendererContext` | the steps below |

## `CRendererContext::RiPatternV` steps

1. `CRenderer::netNumServers > 0`: return (a `-P:N` client never shades; the servers parse the RIB). FR-004.
2. `name` null or empty: `error(CODE_BADTOKEN, "RiPattern: the shader name is missing\n")`, return.
3. `handle` null or empty: `error(CODE_BADTOKEN, "RiPattern \"%s\": the handle is empty; a reference could never name it, the statement is refused\n", name)`, return.
4. Split the parameter list into literals and references (contracts/reference-parameters.md "Split"). A malformed reference refuses the statement.
5. `ShaderGroupBuilder group(*CRenderer::shadingSystem); group.begin();` then one `group.connect(handle_i, output_i, nullptr, parameter_i, declaredType_i)` per reference.
6. `group.node(request, currentAttributes, currentXform, *this, nLiterals, literalTokens, literalValues)` with `request.type = kAnyShaderType`. `node()` checks everything below on
   the `find()` description, before `bind()` (the node rules first, then the reference checks), and refuses, with one diagnostic and no key:
   - a shader that is not found (today's `CODE_NOSHADER` text from the shading system);
   - a shader whose type is not surface: `error(CODE_NOSHADER, "RiPattern \"%s\" \"%s\": shader \"%s\" is a %s shader; a pattern node must be a surface shader whose output parameters are its results\n", ...)`;
   - a parameter that is a declared global variable: `error(CODE_CONSISTENCY, "RiPattern \"%s\" \"%s\": parameter \"%s\" of shader \"%s\" has the name and type of a declared global variable; a pattern node may not write a global, rename the parameter\n", ...)` (R4);
   - any reference check of contracts/reference-parameters.md.
7. `CShaderInstance *node = group.end();` (a `CShaderGroup` when the node has references).
8. `getAttributes(TRUE)->patterns.define(handle, ShaderGroupRef::adopt(node))`. A same-scope redefinition replaces the entry in place; a group bound earlier keeps
   the node it resolved (it holds its own reference: US1.3).

The node takes exactly one instance key, in `ShadingSystem::bind()` (FR-008). `pendingInstanceKey` is never set by `Pattern` (its handle is not a light handle), so
a following light computes its own key (US4.6).

Inherited, not changed (FR-021): the key is the statement's ordinal, and `RiWorldBegin` resets the ordinal to 0 when there is no `FrameBegin`, so a pre-world node and the world's default surface
(bound by `RiWorldBegin` next) share ordinal 0 and an instance key (corrected 2026-12-05 at implement: measured, a pre-world node shares ordinal 0 with the world's default surface, not with the first user shader) (a pre-world `Displacement` does the same today). `Network_Keys_PreWorldSharesOrdinal` pins it; tasks.md T113 drafts an issue for the maintainer.

## Python and Lua (`src/python/prman.py`, `src/lua/prman.lua`)

```python
def Pattern(self, name, handle, parameterlist=None):
    # Pattern "name" "handle" <parameters>: the handle is mandatory (spec 034)
```
```lua
function Ri:Pattern(name_str, handle_str, parameterlist)  -- error() when handle_str is nil or ""
```

A missing or empty handle raises at the call (`ValueError` in Python, `error()` in Lua): the helper never writes a statement the parser rejects. A reference
parameter is an ordinary entry: `{"reference color Kd": "chk:Cout"}` writes `"reference color Kd" ["chk:Cout"]`.

## Documentation

`DEVNOTES_DETAILS/RIB_GUIDE.md` (the statement, the handle rule, the connection string, the scope rule), `DEVNOTES_DETAILS/BINDINGS_GUIDE.md` (the helper),
a site page `docs/site/content/manual/reference/patterns.md` linked from `docs/site/content/manual/_index.md`. `Network_DocPaths` checks all four.
