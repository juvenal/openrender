---
title: "Baking 3D Textures"
---

Any shader data can be baked into point clouds and 3D textures, with no uv mapping needed. `bake3d()` writes a point cloud, `otexmake -texture3d` converts it to a brick map, and `texture3d()` reads either. A point cloud is held entirely in memory and has no levels of detail. A brick map stores the data at several levels of detail and is paged in as needed. Making a brick map takes a while, but the file can then be reused for many frames.

## bake3d

```
float bake3d(string filename, string channels, point P, normal N, ...)
```

`channels` lists the channels in one comma-separated string (`"CoutDiff,CoutSpec"`); declare each with `DisplayChannel`, for example `DisplayChannel "color CoutDiff"`. `P` is the sample position and `N` tells nearby surfaces apart; pass `N = 0` for volume data. The data follows as name-value pairs.

Optional parameters of `bake3d()` and `texture3d()`:

| Parameter | Default | Meaning |
|---|---|---|
| `"radius"` | from the grid | the radius of each sample; when absent, half the summed lengths of the micropolygon's two edges |
| `"radiusscale"` | 1 | scales the computed or given radius; in `texture3d()` a larger radius blurs the lookup |
| `"interpolate"` | 0 | `bake3d()`: 1 bakes micropolygon centres instead of corners, which avoids duplicate points along grid seams |
| `"coordsystem"` | `"world"` | the space the points are stored in and looked up in |

A varying parameter with any other name is data. A uniform one with an unknown name is ignored with a warning.

```
color Cd = ...;
bake3d("cloud.ptc", "CoutDiff", P, N, "CoutDiff", Cd);
```

## Brick maps

```
otexmake -texture3d cloud.ptc surftexture.bm
otexmake -texture3d -maxerror 0.004 cloud.ptc surftexture.bm
```

| Option | Default | Meaning |
|---|---|---|
| `-maxerror` | 0.002 | how uniform a brick must be to be left out |
| `-radiusscale` | 1 | scales the radius of every point of the cloud |
| `-maxdepth` | 10 | the deepest level of the octree |

The brick map is an octree: each level holds a coarser copy of the level below it. Where a brick's data barely varies, the coarser level already represents it, and the brick is not stored. `-maxerror` sets the limit, as the standard deviation of a channel relative to its mean, taken over the channel that varies most. Too large a value looks blocky; too small a value stores more bricks with no visible gain.

The same conversion runs from RIB with `MakeBrickMap`, which takes a list of point clouds, the output file and `"maxerror"`. Only the first point cloud of the list is read. `-radiusscale` and `-maxdepth` are available from `otexmake` only. Put `MakeBrickMap` outside `WorldBegin` and `WorldEnd`: it resets the brick-map memory that the frame's own lookups use.

```
MakeBrickMap ["cloud.ptc"] "surftexture.bm" "maxerror" [0.004]
```

`orender-wire` opens point clouds and brick maps, and switches channels and draw modes from its Data menu.

{{< figs >}}
{{< fig src="images/Cornell_brickmap.png" caption="A brick map made from the Cornell box point cloud, drawn as boxes in orender-wire" >}}
{{< /figs >}}

## texture3d

```
texture3d(string filename, point P, normal N, ...)
```

Reads a point cloud or a brick map. The name-value pairs are checked against the channels in the file, so no channel list is needed; a name the file does not hold is an error. `"radius"` and `"radiusscale"` blur the lookup.

```
color Cd = 0;
texture3d("cloud.ptc", P, N, "CoutDiff", Cd);
```

Bake and look up in different frames, or in different renders. Within one frame, `bake3d()` and `texture3d()` on the same file name share one point cloud:
- While `bake3d()` is still writing the cloud, `texture3d()` finds nothing in it, and every channel it reads is 0. The cloud is written to its file, and can be looked up, only at the end of the frame.
- Once `texture3d()` has loaded a cloud from its `.ptc` file, the cloud is read-only for the rest of the frame. A `bake3d()` into it stores nothing and warns once, naming the file.

## Reference positions

To bake an object that moves or deforms, bake and look up on a rest pose instead of `P`. Give the primitive a `vertex point` variable with the rest positions, `"vertex point __Pref" [...]`, and pass it to both calls. The shader declares a parameter of the same name:

```
surface bake_pref(string filename = ""; varying point __Pref = 0)
{
    normal Nn = normalize(N);
    color Cd = Cs * diffuse(Nn);
    bake3d(filename, "CoutDiff", __Pref, Nn, "CoutDiff", Cd);
    Ci = Cd;
    Oi = 1;
}
```

The lookup uses `texture3d(filename, __Pref, normalize(N), "CoutDiff", Cd)` in the same way.
