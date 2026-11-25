---
title: "Baking 3D Textures"
---

Any shader data can be baked into point clouds and 3D textures, with no uv mapping needed. `bake3d()` writes a point cloud, `otexmake -texture3d` converts it to a brick map, and `texture3d()` reads either. A point cloud is held entirely in memory; a brick map has levels of detail and is paged in as needed.

## bake3d

```
float bake3d(string filename, string channels, point P, normal N, ...)
```

`channels` lists the channels in one comma-separated string (`"CoutDiff,CoutSpec"`); declare each with `DisplayChannel`, for example `DisplayChannel "color CoutDiff"`. `P` is the sample position and `N` tells nearby surfaces apart; pass `N = 0` for volume data. The data follows as name-value pairs. Optional parameters:

- `"radius"`: the radius of validity; computed from the grid derivatives when absent.
- `"radiusscale"`: scales the computed or given radius.
- `"interpolate"`: 1 bakes micropolygon centres instead of corners, which avoids duplicates along seams.

```
color Cd = ...;
bake3d("cloud.ptc", "CoutDiff", P, N, "CoutDiff", Cd);
```

## Brick maps

```
otexmake -texture3d cloud.ptc surftexture.bm
otexmake -texture3d -maxerror 0.004 cloud.ptc surftexture.bm
```

`-maxerror` (default 0.002) controls the compression of the octree; too large a value looks blocky.

`orender-wire` opens point clouds and brick maps, and switches channels and draw modes from its Data menu.

{{< figs >}}
{{< fig src="images/Cornell_brickmap.png" caption="A brick map made from the Cornell box point cloud, drawn as boxes in orender-wire" >}}
{{< /figs >}}

## texture3d

```
texture3d(string filename, point P, normal N, ...)
```

Reads a point cloud or a brick map. The name-value pairs are checked against the channels in the file, so no channel list is needed. `"radius"` and `"radiusscale"` blur the lookup.

```
color Cd = 0;
texture3d("cloud.ptc", P, N, "CoutDiff", Cd);
```
