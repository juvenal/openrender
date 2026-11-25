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

`Resource "<name>" "attributes" "string operation" "save"` saves the current attributes under a name; `"restore"` brings them back. An optional `"string subset"` restores only part of them:

| Subset | Restores |
|---|---|
| `"shading"` | shaders, surface colour and opacity, active lights, irradiance handle, photon map settings |
| `"geometrymodification"` | sidedness, detail (level of detail) |
| `"geometrydefinition"` | patch basis, name identifier |
| `"transform"` | the transformation |
| `"all"` | everything (default) |

`ResourceBegin` and `ResourceEnd` scope the saved resources.
