# Contract: The Allowlist, the Metric, and What Spec 064 Inherits

Lines are those of `tests/architecture/allowlist.txt` (18 to 159 today: 7 include and 135 link). Counts were made with a copy of
archcheck's counter; baseline task B-1 replaces them with archcheck's own on both platforms.

## Deletions per phase

A phase deletes exactly the lines whose last reference left the object in that phase: archcheck fails both on an unlisted edge and on
a stale line.

| Phase | Object | Lines deleted | Number |
|---|---|---|---|
| 3 | `trace.cpp` | the include line; `clipPlanes`, `maxGridSize`, `maxRayDepth`, `hierarchyMutex`, `root` | 6 |
| 3 | `photon.cpp` | `maxGridSize`, `numEmitPhotons`, `flags`, `world`, `allLights`, `worldBmin`, `worldBmax` | 7 |
| 3 | `compositor.cpp` | `clipMax` | 1 |
| 4 | `raytracer.cpp` | `numSamples`, `numExtraSamples`, `bucketWidth`, `bucketHeight`, `xBuckets`, `depthFilter`, `pixelXsamples`, `pixelYsamples`, `xSampleOffset`, `ySampleOffset`, `opacityThreshold`, `zvisibilityThreshold`, `flags`, `clipMax`, `xPixels`, `yPixels`, `shootStep` | 17 |
| 5 | `reyes.cpp` | every link line except the six in the hand-off below | 32 |
| 5 | `zbuffer.cpp` | `bucketWidth`, `bucketHeight`, `pixelXsamples`, `pixelYsamples`, `xSampleOffset`, `ySampleOffset`, `clipMin`, `clipMax` | 8 |
| 6 | `stochastic.cpp` | `imagePlane`, `invImagePlane`, `dSampledx`, `dSampledy`, `numSamples`, `numExtraSamples`, `bucketWidth`, `bucketHeight`, `xBuckets`, `yBuckets`, `depthFilter`, `pixelXsamples`, `pixelYsamples`, `xSampleOffset`, `ySampleOffset`, `opacityThreshold`, `zvisibilityThreshold`, `flags`, `clipMin`, `clipMax`, `pixelLeft`, `pixelTop` | 22 |
| | | **Total** | **93** |

If M-1 is answered with (b), `stochastic.cpp`'s `depthFilter` line stays (cluster B, read by the generated header): 21 lines go in Phase 6,
50 stay, and 79 references with 24 members remain.

The header line of the DB-011 block (`(142)`) is corrected in the same phase as the lines.

| | Start | 3 | 4 | 5 | 6 |
|---|---|---|---|---|---|
| Lines | 142 | 128 | 111 | 71 | 49 |
| References moved in the phase | | 24 | 56 | 199 | 146 |
| Hiders references | 503 | 479 | 423 | 224 | 78 |

Moved references per file: `compositor.cpp` 2, `photon.cpp` 12, `trace.cpp` 10; `raytracer.cpp` 56; `reyes.cpp` 134, `reyes.h` 36,
`zbuffer.cpp` 23, `zbufferQuad.h` 5, `zbufferPoint.h` 1; `stochastic.cpp` 136, `stochasticQuad.h` 6, `stochasticPoint.h` 3,
`stochasticPrimitives.h` 1. Total 425.

## The hand-off to spec 064: the 49 lines that stay

Clusters: **D** the film's channel layout, **E** the pixel filter, **F** work dispatch and commit, **G** the `-P:N` send, **H** the
deep-shadow output, **W** the two writes of `raytracingFlags` (Q1).

### Link lines (43)

| Object | Symbol | Cluster |
|---|---|---|
| `compositor.cpp` | `sampleDefaults` | D |
| `compositor.cpp` | `compChannelOrder` | D |
| `compositor.cpp` | `nonCompChannelOrder` | D |
| `compositor.cpp` | `numExtraCompChannels` | D |
| `compositor.cpp` | `numExtraNonCompChannels` | D |
| `photon.cpp` | `dispatchJob` | F |
| `photon.cpp` | `raytracingFlags` | W |
| `raytracer.cpp` | `dispatchJob` | F |
| `raytracer.cpp` | `commit` | F |
| `raytracer.cpp` | `sampleOrder` | D |
| `raytracer.cpp` | `sampleDefaults` | D |
| `raytracer.cpp` | `compChannelOrder` | D |
| `raytracer.cpp` | `nonCompChannelOrder` | D |
| `raytracer.cpp` | `numExtraChannels` | D |
| `raytracer.cpp` | `numExtraCompChannels` | D |
| `raytracer.cpp` | `numExtraNonCompChannels` | D |
| `raytracer.cpp` | `pixelFilter` | E |
| `raytracer.cpp` | `pixelFilterMode` | E |
| `raytracer.cpp` | `pixelFilterWidth` | E |
| `raytracer.cpp` | `pixelFilterHeight` | E |
| `raytracer.cpp` | `pixelFilterKernel` | E |
| `raytracer.cpp` | `netClient` | G |
| `raytracer.cpp` | `sendBucketDataChannels` | G |
| `raytracer.cpp` | `raytracingFlags` | W |
| `reyes.cpp` | `dispatchJob` | F |
| `reyes.cpp` | `commit` | F |
| `reyes.cpp` | `sampleOrder` | D |
| `reyes.cpp` | `numExtraChannels` | D |
| `reyes.cpp` | `netClient` | G |
| `reyes.cpp` | `sendBucketDataChannels` | G |
| `stochastic.cpp` | `sampleDefaults` | D |
| `stochastic.cpp` | `nonCompChannelOrder` | D |
| `stochastic.cpp` | `numExtraNonCompChannels` | D |
| `stochastic.cpp` | `pixelFilter` | E |
| `stochastic.cpp` | `pixelFilterMode` | E |
| `stochastic.cpp` | `pixelFilterWidth` | E |
| `stochastic.cpp` | `pixelFilterHeight` | E |
| `stochastic.cpp` | `pixelFilterKernel` | E |
| `stochastic.cpp` | `deepShadowFile` | H |
| `stochastic.cpp` | `deepShadowIndex` | H |
| `stochastic.cpp` | `deepShadowMutex` | H |
| `stochastic.cpp` | `tsmThreshold` | H |
| `zbuffer.cpp` | `pixelFilterKernel` | E |

By cluster: D 17, E 11, F 5, G 4, H 4, W 2.

### Include lines of `renderer.h` (6)

| File | Why it stays |
|---|---|
| `compositor.cpp` | cluster D |
| `photon.cpp` | `CJob`, `dispatchJob`, W |
| `pixelFilter.h` | `pixelFilterKernel` |
| `raytracer.cpp` | clusters D to G, W |
| `reyes.h` | supplies `renderer.h` to `reyes.cpp`, `stochastic.cpp` and `zbuffer.cpp`; moving it into them would add lines (FR-010) |
| `occlusion.cpp` | names no `CRenderer` member; the include may simply be unneeded. Not touched here: spec 064 decides with a build |

### References with no allowlist line of their own

Types and constants leave no link edge, but the metric counts them and `renderer.h` is needed for them: `CRenderer::CJob` (3 each in
`photon.cpp`, `raytracer.cpp`, `reyes.cpp`; F) and `CRenderer::FILTER_MODE_PRECOMPUTED` (1 each in `raytracer.cpp` and
`stochastic.cpp`; E).

References left per file (78): `stochastic.cpp` 29, `raytracer.cpp` 28, `reyes.cpp` 9, `compositor.cpp` 5, `photon.cpp` 5, `zbuffer.cpp`
1, `pixelFilter.h` 1.

This list states what is left. It designs nothing of spec 064's host interface (FR-016).

## The registry and the baseline (Phase 7)

- DB-011: Size (49 lines: 6 include, 43 link), Evidence (the metric and the include count), a History entry with the spec and the date,
  Tracking (064 resolves it). It stays Open.
- `metrics-baseline.txt`: Hiders and TOTAL are lowered to archcheck's figures in each of Phases 3 to 6. Phase 7 adds the comment with the
  attribution of research R10.
