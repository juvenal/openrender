---
title: "Application Note #31 — Blobby Implicit Surfaces"
weight: 31
sidebar: references
---

openRender draws blobby implicit surfaces with `Blobby`, as the RenderMan Interface Specification 3.2 defines it. Everything about them in openRender is on the manual page [Blobbies](/manual/reference/blobby-implicit-surfaces). This note points you to its parts, and to the one place where this note and RISpec disagree.

- **The statement.** The instruction stream, the float and string pools, and how instructions refer to earlier results: [The Blobby statement](/manual/reference/blobby-implicit-surfaces#the-blobby-statement).
- **Primitive fields.** Ellipsoids, segments, constants and the repelling ground plane read from a depth file: [Primitive fields](/manual/reference/blobby-implicit-surfaces#primitive-fields).
- **Combining fields.** Add, multiply, maximum, minimum, subtract, divide, negate and identity: [Operators](/manual/reference/blobby-implicit-surfaces#operators).
- **Shading a blobby.** Values given per blob, reference positions, and what `u`, `v`, `s` and `t` hold: [Per-blob values](/manual/reference/blobby-implicit-surfaces#per-blob-values).
- **How finely it is drawn.** `Attribute "blobby" "float tolerance"`: [Fidelity](/manual/reference/blobby-implicit-surfaces#fidelity).
- **Errors and what remains to do.** [Diagnostics](/manual/reference/blobby-implicit-surfaces#diagnostics) and [Known limitations](/manual/reference/blobby-implicit-surfaces#known-limitations).

The page also has a scene you can render: [Sample image](/manual/reference/blobby-implicit-surfaces#sample-image).

## Opcodes 4 and 5

This application note and RISpec 3.2 give the two combining opcodes 4 and 5, subtract and divide, in opposite orders. openRender follows RISpec by default: 4 subtracts and 5 divides. For RIB written from the application note's table, set:

```
Option "blobby" "string opcodeorder" [ "appnote" ]
```

The option applies to the whole scene. See [Blobby options](/manual/reference/options#blobby-options) and the [Operators](/manual/reference/blobby-implicit-surfaces#operators) section of the Blobbies page.

## Compatibility

`Blobby`, its primitive fields and its combining opcodes are part of RISpec 3.2, with the opcode order above. openRender has no fields defined by plug-ins: such an opcode is rejected with an error. `"opcodeorder"` and `"tolerance"` are openRender's own.

{{< pixar-original "/references/pixars-renderman/rispec-32/appnotes/an-31" "RISpec 3.2.1" "/references/pixars-renderman/rispec-33/appnotes/an-31" "RISpec 3.3 draft" >}}
