# Data Model: RSL 2.0 Layer 2, Class Shaders

**Spec**: [spec.md](spec.md) | **Plan**: [plan.md](plan.md) | **Research**: [research.md](research.md)

Nothing here is a database. These are the entities the compiler, the loaders and the engine share. File names are the plan's; a name that does not exist yet is marked NEW.

## ClassObject (the compiled object)

One `.rslo` or `.slo` object that holds a class shader. A classic shader is the same object with one entry and no class record.

| Field | Meaning |
|---|---|
| name | The shader name, as for a classic shader |
| kind | `surface`, `displacement`, `light`, `volume`, `imager` (derived from the methods, FR-002); also the shader type word of the object |
| format | `.rslo` 2.2.0 or `.slo` 2.4.0 when `entries` is not empty; otherwise 2.1.0 / 2.3.0 |
| marker | "2.0" for a class object |
| variables | One table: globals the shader reads or writes, parameters, members, temporaries |
| init | The init section: parameter defaults, member initialisers in declaration order, then the body of `construct()` |
| entries | The ordered list of `Entry` (below); empty for a classic shader |

Validation: a kind is chosen by exactly one family of methods; `surface` and any of `prelighting`, `lighting`, `postlighting` do not mix; a class with no pipeline method is refused (046).

## Entry

Cited by tasks as `Entry.name` and `Entry.order` (T036, T048, T066).

| Field | Meaning |
|---|---|
| name | `begin`, `displacement`, `opacity`, `surface`, `prelighting`, `lighting`, `postlighting`, `light`, `volume`, `imager` |
| code | The inlined code of the method, as the IR text a classic `Code:` section holds |
| order | Position in the fixed pipeline order (the order of the call-site ordinals) |

`construct` is not an entry: it is the tail of the init section and is run by the construct step. `begin` is an entry run by the engine before the first stage that runs. A user method and a
private function are not entries (they are inlined where called). The table is stored in the object (`#!class` and the `.slo` class node) and read by the loaders into the payload.

## Member

A `CVariable` of the instance's variable list.

| Field | Meaning |
|---|---|
| name, type, array shape | As any variable (fixed array, struct leaves, resizable header) |
| storage | `STORAGE_MEMBER` (NEW) with the uniform, varying or constant word of the declaration |
| public | Visible to message passing (FR-014): a basic type or a fixed array of one |
| initialValue | The member's constant initialiser, if it has one (FR-010, D36); the prologue at the head of `begin` sets a non-`constant` `uniform` or `varying` member to it at the start of every call (Q23) |
| defaultValue | What `prepare()` copies into the locals of a call: the **member snapshot** (below) for a `constant` member or a member with no initialiser, owned by the instance; unused for a member with an initialiser, which the prologue sets |
| constant | Written only by the init and `construct()`; a later write is a compile error (FR-009) |

A member is not a parameter: not settable by a statement, not in `usedParameters`, not in `sloinfo`'s `parameters` (it is in `class.members`).

## MemberSnapshot

The values at the end of `construct()` of the `constant` members and of the members that have no initialiser: one lane per member, in instance storage allocated outside the init's arena region (strings through `persistString`). It is written
once per instance, by the construct step, and read by every call's `prepare()`. A member that has an initialiser is not in the snapshot: its value at the start of a call is the initialiser, set by the prologue (Q23). A resizable member's snapshot is the empty array (D33, Q24).

State transitions of an instance: `bound` (instance made, parameter defaults set) then `parameterised` (`setParameters` ran) then `constructed` (construct step ran, snapshot written). A
`libRSLShade` instance returns to `parameterised` on a later `setParameters`.

## Call (a shading call of a class instance)

| Field | Meaning |
|---|---|
| locals | One buffer for the call: parameters, members, temporaries, copied from the defaults and the snapshot; shared by all stages of the call |
| stages | The entries that run, in the pipeline order of [contracts/runtime-pipeline.md](contracts/runtime-pipeline.md) |
| began | Whether `begin` has run in this call (it runs before the class's first stage; its head is the prologue of the initialised members) |

Everything a call writes to a member is in `locals` and is gone when the call ends (FR-009). Two calls never share `locals`.

## Stage

A named position the engine runs: `Begin`, `Displacement`, `Opacity`, `Surface`, `Prelighting`, `Lighting`, `Postlighting`, `Light`, `Volume`, `Imager`. A classic shader has one stage whose
entry is its `Code:` section.

## ClassRecord (`.rslo`) and ClassNode (`.slo`)

The persistent form of kind, entries and members; exact text in [contracts/formats-and-api.md](contracts/formats-and-api.md). The loader reads it into `CClassDescription` (NEW, in
`shaderPayload.h`): kind, entry names and offsets (`.rslo`: code-area index of each section; `.slo`: the JIT function pointer of each), member list.

## DisplacementStageFlag

`CAttributes::surfaceDisplaces` (NEW, derived): true when the bound surface is a class with a `displacement` entry. `hasDisplacementStage()` is `displacement() || surfaceDisplaces`. Filled by
the hook member of `SShaderParameterHooks` (NEW) in `checkParameters()`, so it follows every `bind*()`.

## ClassMetadata (tools)

`ShaderMetadata::shaderClass`: kind, ordered entry names, members (name, type, storage, public). Empty for a classic shader, so every record of the 138 shaders is unchanged.

## Where each constrained field is enforced (the tasks cite these as `data-model.md` `Entity.field`)

| Field | Constraint | Tasks |
|---|---|---|
| `ClassObject.kind` | one family of methods; derived from the methods (FR-002) | T048, T084 |
| `ClassObject.format` | 2.2.0 / 2.4.0 when `entries` is not empty, else 2.1.0 / 2.3.0 | T050, T091 |
| `ClassObject.marker` | "2.0" for a class object (and for an object with a plain `break`/`continue` in a light construct, Q26) | T050, T091, T025 |
| `Entry.name`, `Entry.order` | the ten names; fixed pipeline order, equal to the call-site ordinals | T036, T048, T066 |
| `Member.storage` | `STORAGE_MEMBER` in `src/common/rendererc.h` (the only place the storage enumerators are spelled) with the uniform, varying or constant word | T048, T062 |
| `Member.public` | a basic type or a fixed array of one only (D8) | T048, T068 |
| `Member.constant` | written only by the initialiser and `construct()` (D9) | T048, T063 |
| `Member.initialValue` | a constant (D36); reset at the head of `begin` (Q23) | T048, T062 |
| `Member.defaultValue`, `MemberSnapshot` | `constant` and no-initialiser members only; a resizable member's snapshot is empty (D33) | T062, T063 |
| `Call.locals` | one buffer per call, never shared; members private to the call | T066, T070 |
| `DisplacementStageFlag` | derived by the State hook in `checkParameters()` | T064, T066, T067 |
