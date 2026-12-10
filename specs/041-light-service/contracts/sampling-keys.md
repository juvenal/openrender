# Contract: call sites and keys (FR-006, FR-007, SC-006)

## Sites (`src/common/sampling.h`, renderer-side list)

```cpp
//   0xFF30  kLightSelectSite      the light selection of a direct query                          (spec 041)
//   0xFF31  kLightDirectSite      the position or direction on the chosen light                  (spec 041)
//   0xFF32  kLightVisibilitySite  the probe ray of an exact visibility query                     (spec 041)
//   0xFF33  kLightSubpathSite     a light-subpath start: selection, position and direction       (spec 041)
//   0xFF34-0xFF3F  reserved for spec 041.
inline constexpr uint16_t kLightSelectSite = 0xFF30;
inline constexpr uint16_t kLightDirectSite = 0xFF31;
inline constexpr uint16_t kLightVisibilitySite = 0xFF32;
inline constexpr uint16_t kLightSubpathSite = 0xFF33;
```

**Collisions checked at plan (2026-12-09).** None. The sites already in use are `0xFF11` and `0xFF12` (photon), and `0xFF20` to
`0xFF2F` (057, of which `0xFF20` to `0xFF22` are used). The sibling worktree 052 reserves none. Shader sites count up from 0 in the
compiler.

## Keys (`src/libshader/lights/lightKeys.h`, header-inline, pure)

| Draw | Key | Dimension and index |
|---|---|---|
| selection, direct | `substream(pointKey, 0, kLightSelectSite, 0, depth, n)` | `get1D(dim 0, j)` |
| position or direction on light `L`, direct | `substream(pointKey, lightKey(L), kLightDirectSite, 0, depth, n)` | `get2D(dim 0, j)` |
| probe ray for sample `j` of light `L` | `childKey(pointKey, depth + 1, kLightVisibilitySite, lightKey32(L), j)` | the ray's key |
| subpath root | `SampleKey{full = path = mix(0x11A5, frame, seed, index), pixelSampleIndex = -1}` | |
| subpath selection | `substream(root, 0, kLightSubpathSite, 0, 0, 1)` | `get1D(dim 0, 0)` |
| subpath position and direction on light `L` | `substream(root, lightKey(L), kLightSubpathSite, 1, 0, 1)` | `get2D(dim 0, 0)` (position), `get2D(dim 1, 0)` (direction) |
| subpath position on a bound light | `substream(root, lightKey(L), kAreaLightPhotonSite, 0, 0, 1)` | `get2D(dim 0, 0)` (spec 057's photon-site keying, FR-019) |

The key components:
- `pointKey` is the point's `SampleKey` (`ss->pointKeys[i]`; a derivative tail vertex carries its real vertex's key, as in
  `iterateBoundAreaLight`).
- `depth` is `currentRayDepth`, and `n` is the consumer's sample count at that point.
- `lightKey(L)` is `mix(shaderNameKey(name), instanceKey)` for a classic or bound light, or the seam's key.
- `lightKey32` is `(uint32_t)(k ^ (k >> 32))`.
- The backend is `samplingConfig().backend`.

**The subpath root is also an emission query's `keys` argument** (its `full`, one per sample): a bound light's shader draws its own
`random()` and ray keys from it, not from the points of a shading call.

**Identity.** Every key is a function of (point identity, light, sample index, frame, seed) only: no counter and no thread index. So the
same calls give bit-identical numbers on one thread and on four (SC-006).
