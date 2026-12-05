# Handoff to the docs session (spec 060, T145)

This spec edits the site pages of its own branch only (`sl-functions.md`, `attributes.md`, `raytraced-shadows-and-reflections.md`, `raytracing-in-sl.md`,
the two raytraced-shadow tutorials, the Volume Shading row of `renderman-rispec.md` and the Interior & Exterior section of `solid-csg-operations.md`).
It does not touch `docs/hugo-viewport`, and nothing here depends on that branch's merge. Two lines of that branch's text name a rule this spec changes;
the wording to use, once the docs session rebases onto master with spec 060 merged, follows.

## `docs/site/content/manual/reference/interior-and-exterior-shaders.md`

Line 30 (the list of rays) now reads, on the docs branch:

> The rays are those a surface shader spawns with `trace()`, `environment("raytrace", ...)`, `gather()`, `transmission()` and a ray-traced `shadow()`.

Replace with:

> The rays are those a shader spawns with `trace()`, `environment("raytrace", ...)`, `gather()`, `transmission()` and a ray-traced `shadow()`: a surface's
> traced `shadow()` runs inside `illuminance`, toward the position of each light of the loop, and a light's runs inside its `illuminate` or `solar` block, toward the light.
> The volume belongs to the surface whose shader made the call, also for a light's call (the side of the surface the shader is shading).

Line 40 (the segments) says a ray that hits nothing ends "at the light or destination of `transmission()` or `shadow()`". Replace that clause with:

> at the destination of `transmission()`, or, for a traced `shadow()`, at the light's position (for a surface's call, the position of the light of the `illuminance` pass: a distant light's is a point beyond the
> scene's bound, a bound area light's the emitter point sampled for that pass)

The side rule is unchanged: the sign of `dot(direction, N)` of the global `N` at the call, with `lightSideN` (the snapshot taken before the lights ran) for a light's call.

## The four page images

The four page images are rendered by the scenes in `specs/060-shadow-consistency/tools/page-scenes/` (copies of the docs branch's `raytraced-shadows.rib`, `soft-raytraced-shadows.rib` and `softdistant.sl`)
through `tools/page_images.sh`, which writes the SHA-256 of each output tif (the page image is its PNG conversion). The hashes are in the two files below; the starting tree and the final tree of
spec 060 give the same four, so **no page image moves** and the docs session re-renders nothing for this spec.

| Image | Before (the starting tree) | After (the final tree) |
|---|---|---|
| `raytraced-shadow-opaque` | `40fcdf1f14d248017f4fd8192190e9332af892f06a11d1cabab4af52bcee6d28` | the same |
| `raytraced-shadow-opacity` | `9d4d3e8f1f0a1e1021219e8a1c8c8495f532af750879ded3f154077220e03ac1` | the same |
| `soft-shadow-1-sample` | `967d302f89205e7c23d1b0cd6521f7423c91fdab2b9165f01e67742ec0779e14` | the same |
| `soft-shadow-64-samples` | `960cbc6d62411c324b465a6a0cf4c025579aec4642cbb47c736019ae52326760` | the same |

(`tools/page-images-before.sha256`, `tools/page-images-after.sha256`.) The scenes pass `Ps` to the call, so FR-006's rule (the origin is the argument point) leaves them as they were.

## Statements on the docs branch to check when it rebases

- Any statement that a traced `shadow()` is defined only in a light, or that one ray runs "straight at the light" from each shaded point: none was found on this branch; the docs branch's tutorial pages
  were not read. The rule is now the table in `manual/reference/raytraced-shadows-and-reflections.md`.
- `shadow("shadow", ...)` is deprecated (a warning once per shader); `"raytrace"` is the name to show.
