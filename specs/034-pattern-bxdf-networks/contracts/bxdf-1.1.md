# Contract: Bxdf interface 1.1.0 and connected Bxdf parameters

Implements FR-014, FR-015, US3. Research R11, R12. Extends spec 035's `contracts/bxdf.md`.

## ABI (`src/libshader/closures/bxdfAbi.h`, strict C17, not installed)

```c
#define OR_BXDF_ABI_VERSION OR_ABI_VERSION(1, 1, 0)

typedef struct OrBxdfTable {
        OrTableHeader header;
        const char *name;
        const OrBxdfParam *params;
        int numParams;
        OrBxdfData *(*create)(const void *const *values, const OrBxdfDiagnostics *diag);
        void (*destroy)(OrBxdfData *data);
        const OrClosureNode *(*build)(const OrBxdfData *data, const OrBxdfPoint *point, const OrClosureAllocator *alloc);
        /* 1.1.0 (spec 034). Read only when header.structSize covers them. */
        /* numParams entries or NULL: 0 the parameter cannot be connected, 1 it can, 2 it can and its minimum is exclusive */
        const unsigned char *connectable;
        /* As build, with this point's values: one entry per parameter in table order, typed and range-handled by the host (1 or 3 floats, or a
           const char *); never a NULL entry. Must return a tree bit-identical to build's when the values equal create's. */
        const OrClosureNode *(*buildPoint)(const OrBxdfData *data, const void *const *values, const OrBxdfPoint *point, const OrClosureAllocator *alloc);
} OrBxdfTable;
```

Version history row (the single source of the numbers; `DEVNOTES_DETAILS/CLOSURES.md` and the site page quote it, `Closure_DocPaths` compares):

| Version | Change |
|---|---|
| 1.1.0 | Spec 034. Additive: `connectable` and `buildPoint`, after `build`, read when `structSize` covers them. A 1.0.0 table keeps working and takes no `reference`. `OrBxdfParam` and `OrBxdfPoint` unchanged. |

`OrBxdfParam` is not changed (its stride is the ABI of every static parameter array). The built-in tables set `structSize = sizeof(OrBxdfTable)` (1.1.0),
`connectable` to 1 for every float and color parameter and 2 for `dielectric`'s `ior`, and a `buildPoint` that assembles the same private data from `values` and
calls the same lobe functions as `build`.

## Statement (`CRendererContext::RiBxdfV`, spec 035 steps, extended)

```text
1.  -P:N client: return                                            (unchanged)
2.  name -> table                                                  (unchanged)
2a. split references from literals (contracts/reference-parameters.md "Split"); a split refusal refuses the statement
3.  literals: typed, defaulted, range-handled                      (unchanged; a reference is not a literal)
3a. references: buildBxdfNetwork(table, attributes, refs, connections) -> network or nullptr (checks #6 to #13; refusal: return, nothing bound)
4.  create(values)                                                 (unchanged: the literals and defaults; a connected parameter's create value is its default)
5.  CBxdfInstance(table, data, handle); with references only: instance->network, ->connections, and an owned copy of step 3's values
    (numbers, strings copied out of the parser's arena, the pointer array: data-model.md CBxdfInstance)
6.  bindBxdf                                                       (unchanged)
7.  never takeInstanceKey()                                        (unchanged: the nodes took theirs at their own Pattern statements)
```

## Shading (`closureStep.cpp`)

`planSurfaceStep` is unchanged: with no consumer it returns IR-026's plan (substitute surface) and the network never runs (FR-015, US3.4).

`runBxdfStep(state, plan, arena)`:
```text
if bxdf->network:
    nodeLocals = context.runShaderNetwork(*network, nullptr)      // nodes once per batch, gate closed; node-to-node copies only
for each real point i:
    point = as today
    if no connection: root = table->build(data, &point, &alloc)  // byte for byte today's tree (US3.2)
    else:
        values = arena copy of instance->values (the statement's defaults and literals, owned by the instance)
        for c in connections:
            v = nodeLocals[c.sourceLayer][c.sourceEntry] at point i (or [0] when uniform), numFloats floats
            clamp each channel to [min, max]; with c.exclusiveMin a value <= min becomes nextafterf(min, +inf)
            if any channel moved and firstInFrame(c.warnKey): warning(CODE_RANGE, "Bxdf \"%s\": connected parameter \"%s\" is %g at a shading point, outside its range; it is clamped to %g (reported once per frame)\n")
            values[c.param] = v
        root = table->buildPoint(data, values, &point, &alloc)
```

- `ior` (`OR_BXDF_REFUSE` for a literal) is clamped per point when connected: the frame is never refused (Q5, US3.3).
- A connected colour is used as the shader computed it; `ColorSamples` conversion applies only to RIB literals (R11; O-3, approved 2026-12-03).
- A connected `dielectric` `ior` at or below 0 is clamped to `nextafterf(0, 1)` (R11; O-2, approved 2026-12-03).

## Hooks

`usedShaderParameters()` ORs `bxdf->network->usedParameters` into its answer (FR-017 as narrowed at plan) **only** when `CShadingContext::defaultClosureConsumer() != nullptr`, next to the existing
`PARAMETER_CS | PARAMETER_OS` term. Without a consumer the answer equals that of the same Bxdf without references, so IR-026's substitute renders byte for byte
as before (spec 035 risk R-4) and the frame's "static for shading" decision is unchanged.

## Tests

`NetworkBxdf_PerPointTrees_{rslo,slo}` (closed-form parameter per point in the trees), `NetworkBxdf_FormatsHashEqual`, `NetworkBxdf_NoReferenceTreesUnchanged`,
`NetworkBxdf_ClampOncePerFrame` (and `_Ior`), `NetworkBxdf_NoConsumerIR026Identity` (all three hiders, both formats), `NetworkBxdf_ModesNotGated`,
`NetworkBxdf_Refusals` (1.0.0 table, `connectable` 0, int/string parameter, type pairs), `Bxdf_Layout_C17` gains the two offsets.
