# GitHub #279: cell shading traces from hidden and back-facing grid vertices, to the ray-depth limit

Filed as GitHub #279 (bug, Bug Tracker P1) on 2026-11-28 from this text; the file stays as the text the issue was filed from.

**Labels (proposed at drafting):** performance, raytrace, spec-054 (filed with the label bug, Bug Tracker priority P1)

## Summary

With `Option "shadingrate" "string camerahits" ["cells"]` (the default after spec 054's flip), a camera hit shades the whole REYES grid of its cell. That grid can contain vertices that no camera ray sees: the far side of a closed surface where a cell straddles the silhouette, and back-facing vertices. A surface shader that traces from every shaded point traces from those vertices as well. At a back-facing vertex `faceforward(normalize(N), I)` turns the normal inward, so a reflection ray hits the inside of the same object; that hit is shaded per hit and traces again, and so on to the ray-depth limit, with every `samples` > 1 multiplying the count at each level.

The image is not affected (the vertices contribute to no visible pixel). The cost can be very large.

## Measurement (spec 054, Phase 7, macOS)

The spec 026 trace-request replay (`tests/shading_contract/replay/scenes`, 4 x 4 pixels, one sample per pixel), recorded with `cells` prepended, against the recording with `hits`:

| scene | requests (rays), `hits` | requests (rays), `cells` |
|---|---|---|
| gather | 12 (48) | 5,018,412 (11,536,680) |
| trace | 10 (28) | 50,715 (176,092) |
| environment | 3 (24) | 105 (2,442) |
| occlusion | 48 | 348 |
| indirectdiffuse | 48 | 300 |

Every `hits` request is at path depth 0; with `cells` the requests reach path depth 5.

## Why REYES is not different

The `reyes` hider shades the same grids, the hidden vertices included, and has always traced from them; the cell path makes the raytrace hider pay what REYES pays. The replay is pinned to `hits` (spec 054, Q14), so it keeps recording what it was made to record.

## Possible directions (not decided)

- Do not trace from a grid vertex whose geometric normal faces away from the camera (a `Sides 1` style cull for the traced rays only), or whose cell has no camera hit within the vertex's neighbourhood.
- Shade only the quads of a cell that hold a camera hit (a smaller unit than the cell), at the cost of REYES equivalence.
- Document it and leave it: a scene that suffers uses `hits` or a lower `Option "trace" "maxdepth"`.

## References

- `specs/054-shading-rate-all-hiders/validation.md` section 23, `lineup.md` "Recorded artifacts".
- `docs/site/content/manual/reference/hiders.md`, "Known limits".
