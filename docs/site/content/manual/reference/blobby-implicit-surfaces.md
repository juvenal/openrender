---
title: "Blobbies"
---

A blobby is an implicit surface. You declare primitive fields (ellipsoids, segments, constants and a repelling ground plane) and combine them with operators. The surface is where the combined field equals 0.4.

openRender turns each `Blobby` into an ordinary polygon mesh once, when the statement is read. The reyes, zbuffer and raytrace hiders then render that mesh like any other primitive.

## The Blobby statement

```
Blobby nleaf [ code ] [ floats ] [ strings ] ...parameterlist...
Blobby nleaf [ code ] [ floats ] ...parameterlist...
```

Both forms are accepted. The second form has no strings array.

- `nleaf` is the number of primitive fields. It is also the number of values that a `varying` or `vertex` parameter supplies.
- `code` is the instruction stream: an opcode followed by its operands.
- `floats` and `strings` are the pools that the instructions index into.

Instructions are numbered from 0 in the order they appear. A later instruction refers to an earlier one's result by that number. A reference to the same instruction or a later one is rejected. The result of the last instruction is the field of the whole primitive.

## Primitive fields

| Opcode | Operands | Reads | Field |
|---|---|---|---|
| `1000` | float index | 1 float | a constant value everywhere |
| `1001` | float index | 16 floats | ellipsoid: a 4x4 matrix that maps the unit sphere onto it |
| `1002` | float index | 23 floats | segment: two endpoints (6 floats), a radius, then a 4x4 matrix |
| `1003` | string index, float index | 1 string, 4 floats | repelling ground plane read from a depth file |

Every opcode of 1000 or more takes one leaf slot, the constant and the repeller included. A field's leaf index is its position among those instructions.

The ellipsoid and the segment use the bump `(1 - R²)³` for R up to 1 and 0 beyond. The support is bounded, so two blobs more than their combined size apart do not blend.

The segment field is the bump convolved along the segment. Segments that share endpoints and are added make a smooth tube with no bulge at the joints. A segment with coincident endpoints acts as a sphere of the given radius.

The repeller's depth file is looked up on the texture search path. If it is missing or unreadable, the renderer reports an error naming the file and the repeller contributes nothing.

A singular ellipsoid or segment matrix contributes no field. It is not an error.

## Operators

| Opcode | Operands | Result |
|---|---|---|
| `0` | count, then that many results | add |
| `1` | count, then that many results | multiply |
| `2` | count, then that many results | maximum |
| `3` | count, then that many results | minimum |
| `4` | two results | subtract: first minus second |
| `5` | two results | divide: first divided by second |
| `6` | one result | negate |
| `7` | one result | identity |

Opcodes 0 to 3 take an operand count first. Opcodes 4 to 7 take their operands with no count.

Add makes blobs blend into one smooth shape. Maximum takes the union of the separate surfaces, so parts touch and crease without swelling together.

Opcodes 4 and 5 follow RISpec 3.2 by default. `Option "blobby" "string opcodeorder" ["appnote"]` swaps them, so 4 divides and 5 subtracts. Any value other than `"rispec"` or `"appnote"` is reported and the default is kept.

Any other opcode is rejected with an error. That includes the reserved ranges and any DSO-defined field: openRender has no DSO blob opcodes.

## Per-blob values

A `vertex` or `varying` parameter gives one value per primitive field. The renderer blends those values across the surface, and each operator blends them the way it combines the fields:

| Operator | Values on the surface |
|---|---|
| add, multiply | each operand's values, weighted by its share of the positive field |
| maximum, minimum | the winning operand's values |
| subtract, divide | the first operand's values only |
| negate | none |
| identity | the operand's values |

A subtracted blob's colour never shows on the surface it carves.

## Fidelity

```
Attribute "blobby" "float tolerance" [0.03]
```

The tolerance is the edge length of the extraction lattice, in the primitive's object space. If you do not set it, the renderer derives a size from the primitive's extent and from its smallest field. A tolerance of zero, or one larger than the whole primitive, is reported and the derived size is used instead. A tolerance so small that it would need more than 1500 cells across the primitive is reported and raised to that limit.

## Sample image

{{< figs >}}
{{< fig src="images/blobbies.png" caption="An orange lobe with a crater blends into a gold lobe and a blue tube" >}}
{{< /figs >}}

The large orange ellipsoid and the gold one are added together with a blue segment. A small fourth ellipsoid, coloured magenta, is subtracted from the sum. It carves a shallow crater into the top of the orange lobe. The colours blend where the fields meet, and no magenta appears anywhere.

## Recreate this image

The scene uses the reyes hider and the shipped `plastic`, `ambientlight` and `distantlight` shaders, so there is nothing to compile.

The scene, `blobbies.rib`:

```
##RenderMan RIB-Structure 1.0
# Blobbies: two ellipsoids and a segment summed into one surface, with a third
# ellipsoid subtracted to carve a crater into the large lobe. Each primitive
# field carries its own colour; the colours blend where the fields blend, and
# the subtracted field's magenta never appears.
version 3.03
Display "blobbies.tif" "file" "rgb"
Format 640 480 1
PixelSamples 4 4
Hider "reyes"
Projection "perspective" "fov" 35
Clipping 0.1 1000
Translate 0 0 7.5
Rotate -40 1 0 0
WorldBegin
    LightSource "ambientlight" 1 "intensity" [0.2]
    LightSource "distantlight" 2 "intensity" [0.9] "from" [5 5 -5] "to" [0 0 0]
    Surface "plastic"
    Attribute "blobby" "float tolerance" [0.03]
    Blobby 4 [
        1001 0
        1001 16
        1002 32
        1001 55
        0 3 0 1 2
        4 4 3
    ] [
        1.8 0 0 0  0 1.8 0 0  0 0 1.8 0  -1.4 0 0 1
        1.4 0 0 0  0 1.4 0 0  0 0 1.4 0  -0.2 0.35 0 1
        0.4 -0.1 0  2.4 -0.1 0  1.0  1 0 0 0  0 1 0 0  0 0 1 0  0 0 0 1
        0.8 0 0 0  0 0.8 0 0  0 0 0.8 0  -1.4 0.65 0 1
    ] [ "" ]
    "vertex color Cs" [
        0.9 0.35 0.15
        0.95 0.8 0.2
        0.2 0.45 0.9
        1 0 1
    ]
WorldEnd
```

The code array, one instruction per line:

| Instruction | Code | Meaning |
|---|---|---|
| 0 | `1001 0` | orange ellipsoid, floats 0 to 15 |
| 1 | `1001 16` | gold ellipsoid, floats 16 to 31 |
| 2 | `1002 32` | blue segment, floats 32 to 54 |
| 3 | `1001 55` | magenta ellipsoid, floats 55 to 70 |
| 4 | `0 3 0 1 2` | add results 0, 1 and 2 |
| 5 | `4 4 3` | subtract result 3 from result 4 |

Save the scene in an empty folder. From that folder, with `R` set to the root of a built openRender checkout, render it:

```
R=/path/to/openrender
export SHADERS=".:$R/build/shaders"
export DISPLAYS="$R/build/src/display/file"
$R/build/src/orender/orender blobbies.rib
```

The image is written to `blobbies.tif` in that folder.

## Known limitations

- The surface threshold is fixed at 0.4. You cannot set it.
- Features thinner than a lattice cell can pinch off into separate pieces. A smaller tolerance resolves them.
- A blobby in a motion block gets two motion samples. Motion that changes the topology is not followed faithfully.
- The 4/5 order of RISpec 3.2 and of PRMan Application Note 31 disagree. openRender follows RISpec unless you set the option above.
