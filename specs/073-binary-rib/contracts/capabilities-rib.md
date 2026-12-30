# Contract: the `rib` object of `orender --capabilities`

**Spec**: FR-028, SC-010 | Rule from the #405 work: each tool keeps its own schema number.

## Schema step

Only the capability report moves, additively, from 1.0.0 to **1.1.0**. `orender --events` stays at 1.0.0. `sloinfo --json` is the #405 pull request's (1.1.0 there).

## The object

| Member of `rib` | Type | Meaning |
|---|---|---|
| `formats` | array of strings | the formats a writer can produce and the readers decode: `"ascii"`, `"binary"` |
| `compressions` | array of strings | `"gzip"` when the build has zlib, otherwise an empty array |
| `asciiStyles` | array of strings | `"indented"`, `"wide"` |

`rib` is required in `capabilities.schema.json` (title "orender --capabilities --json 1.1.0"; `schema` is `"1.1.0"`; the three members are required inside it, no additional properties).

## Text report

One new line after the existing ones, in the order the object's members have:

```
RIB: formats ascii binary; compressions gzip; ascii styles indented wide
```

## Documents and checks that move

- `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`: the version statement lists each output with its number (the event stream 1.0.0, the capability report 1.1.0, `sloinfo` as the #405 pull request leaves it), the `rib` object is documented, and the sentence that the event stream and the capability report share a number is replaced.
- `tests/machine_interface/test_capabilities_cli.cmake` pins `"1.1.0"` for the capability report; the events and `sloinfo` tests keep their numbers.
- `MachineInterface_SchemaMutation` renames `rib` and each of its three members in turn; every copy must be refused. `MachineInterface_DocPaths` and its mutation run compare the guide, the help and the man page with the code.
