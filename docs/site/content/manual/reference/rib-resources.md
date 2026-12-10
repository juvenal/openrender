---
title: "RIB Resources"
---

## Inline archives

`ArchiveBegin "<name>" ... ArchiveEnd` records a RIB fragment that `ReadArchive "<name>"` (or `DelayedReadArchive`) can recall later in the same render, also from inside other archives.

```
ArchiveBegin "riblet.rib"
  Attribute "dice" "rasterorient" 0
  Attribute "cull" "backfacing" 0
  Attribute "cull" "hidden" 0
  Surface "complexShader"
ArchiveEnd
ReadArchive "riblet.rib"
Sphere 1 -1 1 360
```

## Attribute resources

`Resource "<name>" "attributes" "string operation" "save"` saves the current attributes and transformation under a name; `"restore"` brings them back. Without an `"operation"` the call restores. An optional `"string subset"` restores only part of them:

| Subset | Restores |
|---|---|
| `"shading"` | the shaders, surface colour and opacity, the active lights and the area-light binding, the shading rate, the texture coordinates, the irradiance handle and file mode, the photon map names, the shader format, the blobby tolerance, the user attributes and the attribute flags (visibility, sidedness and the other on/off attributes) |
| `"geometrymodification"` | level of detail; it can make the object two-sided, but not one-sided |
| `"geometrydefinition"` | patch basis and step, name identifier |
| `"transform"` | the transformation |
| `"hiding"` | nothing: it is accepted and has no effect |
| `"all"` | everything (default) |

A call takes one subset. Each `"subset"` parameter replaces the one before it, so with several only the last counts. Saving always records everything; the subset matters only when restoring.

A restore finds the most recent save of the name, looking through the enclosing resource blocks too. `ResourceBegin` and `ResourceEnd` scope the saved resources: `ResourceEnd` forgets the ones saved inside the block.

Errors, each reported and the call ignored:

- a type other than `"attributes"`, or no parameters;
- an unknown operation, subset or parameter;
- a restore of a name that was never saved (`Named resource "<name>" not found`).
