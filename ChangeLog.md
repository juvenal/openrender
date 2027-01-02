# Changelog

All notable changes to openRender, release by release, in plain words. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.0.0/), and versions follow
[Semantic Versioning](https://semver.org/spec/v2.0.0.html): each minor version is the merge of one milestone spec, and a
patch version is a fix ported to a release line.

A number such as (#370) is a GitHub issue and (PR #450) a pull request; "spec 042" is a feature specification under `specs/`. The technical detail
behind each line (functions, files, interface versions, tests) is in [NEWS.md](NEWS.md), [DEVNOTES.md](DEVNOTES.md), the
guides in `DEVNOTES_DETAILS/` and the spec directories. Changes to tests, CI and the documentation alone are not listed.

## [Unreleased]

What `master` holds beyond 1.4.0. It also holds every fix listed under 1.4.15.

### Added

- A machine interface for programs that drive `orender` (spec 067, #349): `orender --events <destination>` writes
  a JSON stream of messages, frame start and end, progress and statistics; `orender --capabilities` (with `--json`)
  reports what the build can do; and `sloinfo --json` describes a compiled shader.
- The first layer of RSL 2.0 (spec 044, #83): `oshader` compiles structs (members, constructors, `->`, assignment and
  comparison, structs as function arguments and results, arrays of structs) and arrays whose length changes while the
  shader runs, with `arraylength`, `capacity`, `resize`, `reserve`, `push` and `pop`. Whole arrays can be assigned and
  compared. Both work in every shader type, as `.rslo` and `.slo`, and through `libRSLShade`. In a shader that uses
  them, a bad array access (an index out of range, `pop` of an empty array, a length that is invalid or over 4096)
  reports one message for each kind and the render goes on; plain RSL 1 array indexes stay unchecked (#406). Class
  shaders and methods are refused by name until spec 045.
- `ri.h` declares the types `RtVector`, `RtNormal` and `RtHpoint` that RISpec 3.2 added, so a C program that uses
  them compiles (#563).
- `ArchiveBegin` takes PRMan's `__handleid` parameter: its value becomes the archive's name, and a RIB file written
  by openRender names the archive with it. Any other parameter given to `ArchiveBegin` or `ReadArchive` is still
  ignored, as RISpec defines none, but it now gets a warning instead of being dropped without a word (#559).

### Changed

- Development builds have a new version scheme: `orender -v` prints `1.4.0-dev.S.F`, where `S` counts the specs merged
  since 1.4.0 and `F` the fixes merged since the last spec. Nightly builds are named `v1.4.0-nightly.YYYYMMDD`.
- Internal: the hiders read the frame's settings from one per-frame value instead of the renderer's globals (spec 063,
  #344). No image, file or interface changes.
- `orender` has fixed exit statuses, listed by `orender -h`: 0 success, 1 usage, 255 error, 130 and 143 for a render
  stopped by `SIGINT` or `SIGTERM`. Ctrl-C now stops a render cleanly and closes the frame in progress. A RIB file that
  cannot be read exits 255 instead of 2, and a frame whose displays all failed reports an error and exits 255 instead
  of 0 (spec 067).
- Every newly compiled shader records its language level: 1.0 for a shader that stays within RISpec 3.2, 2.0 for one
  that uses RSL 2.0. Every object is a `.rslo` of format 2.1 or a `.slo` of format 2.3, and `sloinfo` prints the
  language of every shader. openRender 1.4 and older refuse these objects with a version-mismatch error that asks for
  a recompile: compile shaders with the `oshader` of the version that renders them (#405).
- Assigning a single value to a whole array, or an array to a single value, is a compile error, as RISpec 3.2 says.
  RSL 2.0 code compiled by spec 044 accepted `a = 2` and wrote element 0 (#405).
- **An RSL 1 shader that uses a whole array where one value is expected no longer compiles.** This covers arithmetic
  such as `a + 1` or `a += b`, a condition, a cast or constructor such as `color(a)`, `dot` and `cross`, `return a` from a
  function that returns one value, an array given to a single-value parameter (or a single value to an array
  parameter), and an array as an index or in an initialiser list. These forms used the array's first element, and RSL
  2.0 already refused most of them; now both levels do. Copying and comparing whole arrays are unchanged, and no
  shipped shader is affected (#499).
- `libRIBVector`, the library behind `orender-wire` and the preview, no longer contains the renderer's file search,
  network transfer and lock code; `libRIBRender` still does. Only a program that linked `libRIBVector` for those
  symbols is affected, and none in openRender does (#289).

### Fixed

- The `time` shading variable is right for a shutter that is not one unit long; with `Shutter 0 0.5` it reached 2 at
  shutter close instead of 0.5 (#107).
- The zbuffer hider makes a pixel transparent (alpha 0) where a matte object is the visible surface, as reyes and
  raytrace do; it was black and opaque (#367).
- A `.slo` shader with two local variables of the same name in different blocks reads the right one; the outer
  variable used to read the inner one's value after the inner block (#461).
- The statistics report that `SIGHUP` or `SIGINFO` asks for no longer crashes `orender` on macOS (spec 067).
- A PNG image whose display is closed early is a valid file (spec 067).
- An imager shader that calls `occlusion()`, `indirectdiffuse()`, `gather()`, `photonmap()` or `calculatenormal()` no
  longer crashes `orender`. An imager has no surface, so these calls use the attribute defaults and see no lights (#146).
- A function parameter written `float a[]` followed by a comma, as in `float sum(float a[], b)`, compiles (#421).
- `oshader` no longer crashes on a varying array initialiser that holds an expression, such as `{u, u + v}` (#422).
- Under the interpreter, a varying array of more than 255 floats per point holds the right values; it was wrong with no
  message (#423).
- A Pattern node whose shader calls `ambient()` no longer makes every later `ambient()` in the same shading call black,
  the Surface's own included (#490).
- `break N` or `continue N` that would leave an enclosing `illuminance` loop is refused when the shader is compiled, in
  both formats. A `.rslo` shader with one used to compile and then stop at render time with a script error, which turned
  it off for the rest of the render. Plain `break` and `continue` are unchanged (#444).
- In an RSL 1 shader, `b = a`, `a == b` and `a != b` on whole arrays copy or compare every element, and so does
  `float b[2] = a;`. They used the first element only, and a varying array gave wrong values from point to point (#405).
- A uniform array passed to a function whose array parameter is varying is read in full; only its first element was
  read correctly before. Among the shipped shaders only `supertexmap` passes an array this way (#408).
- When a surface runs its lights a second time in one shading call (two `illuminance` loops with a different axis,
  cone or category), `lightsource()` reads the light that is running. It could read another light's value, and
  `diffuse()`, `specular()` and `phong()` could take another light's `__nondiffuse` or `__nonspecular`. This holds for
  `.rslo` and `.slo`; no shipped scene was affected (#326).
- In a `.rslo` shader, when an `if` inside a loop sends some points to `break` or `continue` and the rest past it,
  the uniform statements after the `break` or `continue` no longer run once every point has left the loop. `.slo`
  shaders already behaved this way, so the two formats now agree. No shipped shader or scene is affected (#439).
- In an RSL 1 shader, a function that writes an `output` parameter now changes the array element passed to it:
  after `put(a[1])`, `a[1]` holds what `put` wrote, where it used to keep its old value. This works in `.rslo` and
  `.slo`, and no shipped shader is affected. The write is still lost when the element is uniform and the parameter
  varying (#407).
- In an RSL 1 shader, an array element can be the output of a builtin, such as `fresnel(I, N, eta, fa[0], fa[1])`,
  `setcomp(ca[1], 0, x)`, `setxcomp()`, `textureinfo()`, `rendererinfo()`, `option()`, `attribute()` or
  `lightsource()`. These calls used to fail with `Varying to uniform assignment` unless the shader was compiled as
  RSL 2.0, and with a uniform element, or a string element filled by `rendererinfo()`, the call compiled but the
  element kept its old value. The element now takes the value the builtin writes, in `.rslo` and `.slo`, and the
  shader is still an RSL 1 shader. No shipped shader is affected (#503).
- `attribute()`, `option()`, `rendererinfo()`, `surface()`, `displacement()`, `atmosphere()`, `incident()` and
  `opposite()` no longer write past the end of the variable they fill. A value too big for the variable, such as a
  color read into a float, used to overwrite the shader's other variables; it is now refused, as RISpec 3.2 says: the
  variable keeps its value, the call returns 0 and one warning is printed. An array variable still takes an array
  value. A `.slo` shader must be recompiled to read an array value into an array, and once recompiled it does not
  load in an older openRender (#121).
- The same builtins (`attribute()`, `option()`, `rendererinfo()`, `surface()`, `displacement()`, `atmosphere()`,
  `incident()` and `opposite()`) now also refuse a value too small for the variable, such as a float read into a
  color or a matrix, or one string read into a string array. Such a value used to fill part of the variable and the
  call returned 1; now the variable keeps its value and the call returns 0, as RISpec 3.2 says. A value fits when it
  has the variable's size: a color, point, vector or normal takes three floats, so a stored `float[3]` still fills a
  color. `lightsource()` is unchanged. No shipped shader or scene is affected (#504).
- `surface()`, `displacement()`, `atmosphere()`, `incident()`, `opposite()`, `attribute()` and `lightsource()` now
  fill a whole array variable. They used to copy only its first element and still return 1, and they refused an
  array of colors, points or matrices outright. A value fits by the same rule as above: numbers into numbers or
  strings into strings, with the same total size, so a stored color fills a `float[3]`, a `float[6]` fills a
  `color[2]` and a `float[16]` fills a matrix. A uniform array variable read inside a varying loop no longer reads
  past its end. A `.slo` shader that calls `lightsource()` into an array must be recompiled to get the new
  behaviour. No shipped shader or scene is affected (#505).
- An element of an array, such as `ca[0]`, can now receive an output of `gather()` (`"surface:Ci"`, `"ray:origin"`,
  `"ray:direction"`, `"ray:length"`) in an RSL 1 shader. It used to fail to compile. The element gets the value from
  every pass of the loop as a plain variable does: the `ray:` outputs on a hit or a miss, the `surface:` outputs on a
  hit only. A whole array given as an output used to compile and lose the value silently; it is now a compile error.
  `oshader` now warns when `gather()` makes a uniform variable or array varying, which it always did without a word.
  No shipped shader is affected (#511).
- A `gather()` inside the hit or miss block of another `gather()` now works, as RISpec 3.3 allows. The inner loop
  used to undo the outer one's state: a `.rslo` shader crashed the renderer and a `.slo` shader ended the outer loop
  after one pass with wrong values (#536).
- An element of an array, such as `fa[0]`, can now be a channel of `texture3d()`, `bake3d()`, `occlusion()` or
  `indirectdiffuse()` in an RSL 1 shader. It used to fail to compile. When a uniform array receives such an output,
  `oshader` makes it varying and warns. This also stops a `.rslo` crash in a shader that wrote to such an array before
  the call. No shipped shader is affected (#512).
- A `gather()` inside a branch, such as `if (u > 0.2)`, now runs its passes. It used to take its sample count from the
  first point of the batch, so when that point did not enter the branch it could run no passes at all. The count now
  comes from the first point that runs the `gather()`. A `.slo` shader must be recompiled to get the fix (#541).
- A `.slo` shader's output parameter named like a channel declared with `DisplayChannel` now writes that channel, as
  a `.rslo` shader's always did; its image used to stay black. A `.slo` output parameter that shares the name and type
  of any declared variable, a standard one such as `Cs` included, now uses that variable, as in `.rslo`. Existing
  `.slo` files work without being recompiled. One case remains: an output parameter assigned only constant values
  still stays black under `.slo` (#261, #552).
- `ctransform()` and a colour written `color "space" (...)` accept the colour space names `"XYZ"` and `"YIQ"` in
  capitals, as RISpec 3.2 spells them, and `"xyY"` as well as `"xyy"`, in the renderer and in `libRSLShade`. The
  capitals used to be unknown names: a `.slo` shader converted them as rgb and a `.rslo` shader could give black. A
  name that is still unknown warns each time and converts as rgb under both formats (#562).
- A varying expression or array element, such as `r * 2` or `a[i]`, can now be the value of a builtin's optional
  parameter: the `"blur"` and other options of `texture()` and `environment()`, `"maxdist"` of `occlusion()` and
  `indirectdiffuse()`, and the options and channel values of `texture3d()` and `bake3d()`. It used to fail to compile
  with "Varying to uniform assignment"; a plain varying variable already worked. An option that RISpec makes uniform,
  such as `"width"`, still takes a varying value with one warning when the shader runs (#543).

## [1.4.15] - 2026-12-25

1.4.0 with fifteen fixes ported from `master`, each raising the patch version by one. Only 1.4.0 and 1.4.15 are
published.

### Changed

- The default pixel filter is `gaussian 2 2`, as RISpec 3.2 says, instead of `catmull-rom`. Edges change slightly and
  depth-of-field noise falls (#166).

### Fixed

- RIB strings accept RISpec 3.2's escape sequences (`\"`, `\\`, `\n` and the others), and the RIB writer uses them, so a
  string can hold a quote. A backslash before any other character is now dropped: write a Windows path as
  `"C:\\dir"` (#370).
- The RIB reader no longer prints text it cannot parse to standard output; it reports an error instead (#373).
- The raytrace hider no longer gives a pixel outside the pixel filter's reach a share of a sample (#383).
- The shipped `glass` shader renders correctly and the same every time under the JIT (`.slo`) (#157).
- The shader compiler's optimizer no longer drops assignments that `fresnel()`, `debug()` or `texture3d()` depend on
  (#403).
- Ambient lights and area lights follow a light parameter's default when its coordinate system moves during the
  shutter (#294).
- An orthographic camera has depth of field on the reyes and raytrace hiders (#155).
- A shader asked for in two formats (`.rslo` and `.slo`) loads in the format each request asks for; the first format
  loaded used to serve every later request (#167).
- `continue` skips the rest of the loop body on every point that takes it (#437).
- `break` leaves the loop at once on every point that takes it (#438).
- `break N` and `continue N` act on the Nth enclosing loop (#433).
- `sloinfo --rslo` fails, with an error, on a file that is not a readable `.rslo` (#442).
- Cell shading on the raytrace hider no longer traces rays from points no camera ray sees, which made some scenes far
  slower (#279).
- A test of per-thread shader DSO data checks each render, not each thread (test only) (#418).

## [1.4.0] - 2026-12-24

The `direct` integrator milestone, made from `master` of 17 December 2026 (spec 042).

### Added

- `Integrator "direct"`: direct lighting of `Bxdf` materials on the reyes, zbuffer and raytrace hiders, with light
  sampling, multiple importance sampling, an `emissive` material, presence and holdout (spec 042, #81).
- `Pattern` shader nodes, and shader parameters that read another node's output, for surfaces, displacements and
  `Bxdf` materials (spec 034, #40).
- The shader compiler as a library, `libRSLCompile`, with a C and a C++ interface; `oshader` is now a front end over it,
  and a missing `#include` or an `#error` fails the compile (spec 043, #206).
- `libRSLShade`, a library that runs openRender shaders in a program that is not a renderer; a program that uses it
  and also renders must destroy every session before `RiBegin` (spec 052, #92).
- Internal: a light service that answers lighting queries for every kind of light; it is what the `direct` integrator
  uses (spec 041, #80).
- `illuminance` runs in `Interior`, `Exterior` and `Atmosphere` shaders, an extension of RISpec 3.2 (spec 059).
- Development builds print a pre-release version, so two builds of `master` can be told apart (#360).

### Changed

- A traced `shadow()` works from any shader type: it runs from the point it is given to the light (spec 060, #104,
  #148, #256, #265, #274, #276, #286).
- `L`, `Cl` and `Ol` have defined values in and around light loops, and each light's `Ol` reaches only that light's
  pass (spec 059).
- The shader compiler refuses `illuminance`, `illuminate`, `solar` and builtins used in a shader type that does not allow
  them (spec 059).
- A camera-visible point reports the ray type `camera` on every hider; reyes and zbuffer grids reported none (spec 058,
  #267).
- The shipped shader directory no longer holds the test shaders that used to sit beside the library (#290).
- Saved files (photon maps, caches, point clouds, brick maps) and the network handshake carry their own version
  numbers, independent of openRender's (#427).

### Fixed

- Small objects no longer shade in two flat tones (#291).
- Coordinate systems, and parameter defaults written in a named space, are taken at the point's shutter time, not at
  shutter open (#278, #285).
- The raytrace hider draws `Points` and `Curves`, and they cast shadows (#195).
- Implicit surfaces draw under the raytrace hider and are shaded with derivatives (#119, #144).
- A ray exactly on the shared edge of two bilinear patches hits them (#282).
- `Option "trace" "maxdepth"` also limits single-ray tests such as `visibility()` and `occlusion()` (#288).
- `gather()` with no samples runs no pass; it ran one and divided by zero (#257).
- `gather()` reads its category argument (#202).
- One-channel textures are no longer read past the end of their data (#297).
- A `texture3d()` lookup on a point cloud no longer crashes (#122).
- Normals cast into a named coordinate system are transformed correctly (#125).
- Under the JIT, `diffuse(P, N, angle)` uses its normal and angle (#245), and `occlusion()` and `indirectdiffuse()`
  write their result when there is no cache (#158).
- The shader compiler reports an error, instead of producing wrong code, when a builtin's argument cannot be resolved
  (#237, #283).
- `Surface` and `Attribute` calls inside `ObjectBegin`/`ObjectEnd` are refused, as RISpec 3.2 says (#207).
- The RIB writer writes every `Option` the renderer accepts; seven kinds of option were dropped, so a scene written
  back, or sent to a network render server, could render differently (#298).
- A reyes silhouette pixel no longer drops out now and then in multi-threaded renders (#112).
- The sampler no longer repeats the same random numbers within a pixel (#362).
- The zbuffer hider writes a matte pixel's colour as black (#364).
- `orender` reads gzip-compressed RIB files (#368).
- A RIB syntax error is reported as an error on standard error and `orender` exits with a failure status (#369).
- The light cache no longer reads released memory (#273).
- A Debug build with the JIT links (#299).

## [1.3.5] - 2026-12-30

1.3.0 with five fixes ported from `master`, each raising the patch version by one. Only 1.3.0 and 1.3.5 are published.

### Changed

- `orender -v` and `oshader -v` print a version that can carry a pre-release marker, so builds can be told apart and ordered (#360).

### Fixed

- `orender` reads gzip-compressed RIB files, and the RIB writer writes them (#368).
- A syntax error in a RIB file is reported as an error, and `orender` exits with status 255; the frame is still rendered (#369).
- The RIB writer writes every `Option` the renderer accepts; seven kinds of option were dropped, so a scene written back, or sent to a network render server, could render differently (#298).
- RIB strings follow the escape sequences of RISpec 3.2 when read and written, so a string can hold a quote; a backslash before any other character is dropped, so a Windows path is written `"C:\\dir"` (#370).

## [1.3.0] - 2026-12-25

The milestone of one shading rate on every hider, made from `master` of 29 November 2026 (spec 054).

### Added

- `ShadingRate` controls the raytrace hider too: camera hits are shaded on the same grids reyes uses.
  `Option "shadingrate" "string camerahits" ["hits"]` keeps the old per-hit shading for one release (spec 054, #94).
- Motion is shaded over the whole shutter on reyes and on the raytrace cells (spec 054, #196).
- `AreaLightSource` uses the geometry in its block as the light's emitter, on every hider and for photons (spec 057,
  #152).
- A closure model and the `Bxdf` statement with the `diffuse`, `plastic`, `conductor` and `dielectric` materials, and the
  `closuremode` option (spec 035, #41).
- An optional OpenImageIO backend for reading and baking textures, and an `oiio` display driver
  (`OPENRENDER_ENABLE_OIIO`, off by default) (spec 048).
- `GeometricApproximation "focusfactor"`: depth of field no longer makes reyes shade coarser than `ShadingRate` unless
  a scene asks for it (#205).

### Changed

- One thin-lens model serves reyes and raytrace, so their depth of field agrees; the five reyes depth-of-field images
  changed (spec 031).
- Photon maps and irradiance caches are the same at any thread count and across network renders (spec 040, #160, #161,
  #163, #164, #165).
- `quadlight.sl` and `spherelight.sl` are deprecated in favour of `AreaLightSource` with geometry.
- Internal: shader loading and the shader cache moved into the shading library (spec 033), and Geometry no longer
  depends on the hiders (spec 031).
- Saved files and the network handshake carry their own version numbers (#427).

### Fixed

- `ShadingInterpolation "constant"` is honoured (#204).
- `camerahitmode` is honoured on every hider (#117).
- `visibility()` reports occluders, so they shadow lights that use it (#169).
- `round()` rounds to the nearest integer (#208).
- Under the interpreter, `indirectdiffuse()` traces its rays (#173), and `texture()` with an optional parameter given
  as a literal no longer crashes (#268).
- Under the JIT: `lightsource()` matches the interpreter (#115); lights honour `__nondiffuse` and `__nonspecular`
  (#197); `illuminance(P)` with one argument gathers light (#126); `illuminance()` honours its category (#200); `phong()`
  reads a varying size (#113); two-argument `atan()` uses both arguments (#229); message passing fills every point
  (#203); a string parameter with a computed default is set (#192); lights no longer over-count active points (#100).
- A traced `shadow()` with no light running answers "not shadowed" instead of reading undefined data (#236).
- A light's `__category` set in the RIB is used (#199).
- `ColorSamples` reads its matrix the way RISpec 3.2 defines it (#269).
- `SolidEnd` and `ObjectEnd` restore attributes (#235).
- RSL string variables start empty instead of holding garbage (#191).
- The optimizer keeps a message-passing output varying (#209).
- CSG solids with motion blur are no longer displaced and smeared (#193).
- A `SubdivisionMesh` of more than about 2,000 faces no longer crashes (#194).
- `Points` under the zbuffer hider with `Clipping` no longer hang (#198).
- Reyes with an orthographic camera no longer floods the log with eye-split warnings (#212).
- The photon hider refracts with the right index ratio (#211).
- Reyes extra outputs (AOVs) use the right corner, and a `"P"` output is in the same space on every hider (#210, #230).
- DSO (`dlo`) objects hit by rays have defined parameters and derivatives (#234).
- A ray with an exactly zero direction component no longer misses what it crosses (#156).
- A data race between shading and rasterizing a reyes grid is gone (#127).
- The teapot in `geometry/teapot.rib` faces outward (#228).
- A failed light statement no longer changes the random numbers of the next light.
- The renderer builds without LLVM again (#16, #201).
- One-channel textures are no longer read past the end of their data (#297).

## [1.2.5] - 2026-12-30

1.2.0 with five fixes ported from `master`, each raising the patch version by one. Only 1.2.0 and 1.2.5 are published.

### Changed

- `orender -v` and `oshader -v` print a version that can carry a pre-release marker, so builds can be told apart and ordered (#360).

### Fixed

- `orender` reads gzip-compressed RIB files, and the RIB writer writes them (#368).
- A syntax error in a RIB file is reported as an error, and `orender` exits with status 255; the frame is still rendered (#369).
- The RIB writer writes every `Option` the renderer accepts; six kinds of option were dropped, so a scene written back, or sent to a network render server, could render differently (#298).
- RIB strings follow the escape sequences of RISpec 3.2 when read and written, so a string can hold a quote; a backslash before any other character is dropped, so a Windows path is written `"C:\\dir"` (#370).

## [1.2.0] - 2026-12-25

The hider table milestone, made from `master` of 12 November 2026 (spec 030).

### Added

- Hiders are chosen from a table, and a new `Integrator` statement selects how light is transported; the built-in
  `classic` integrator renders as before (spec 030, #36).
- `Interior` and `Exterior` volume shaders act on every surface's traced rays, not only on CSG solids (spec 056).
- Plug-in interfaces are versioned: display drivers (display interface 2.0), shader DSOs and procedural modules
  declare a version, and the renderer checks it when it loads them (spec 037, #26).
- `.slo` shaders can call shader DSO operands (spec 038).

### Changed

- Under the JIT, `texture()`, `environment()` and `shadow()` honour their optional parameters and match the
  interpreter (spec 027).
- `incident()` and `opposite()` read the volume shader on the side the ray comes from (spec 056).
- CSG solids no longer fog camera rays; their volume shaders act on the rays that leave them (spec 056).
- A failed network connection no longer makes `orender` exit with an error (spec 038).
- `RiDisplay` parameters of type `double`, `quad` and `mpoint` are dropped with a warning (spec 037).
- Internal: Graphics State, the texture system, the camera and motion layer, the shading contract, the separation of
  hiders from shading, the Scene Interface and the GI stores were each given clear boundaries (specs 025, 026, 027,
  028, 029, 032, 038; #24, #43). No image changed.
- Saved files and the network handshake carry their own version numbers (#427).

### Removed

- The built-in C++ `spherelight` and `quadlight`; without their compiled shaders a scene reports a missing shader
  (spec 030).
- `RiBeginLite`; use `RiBeginBackEnd` (spec 038).
- `file_base.h` is no longer installed (spec 037).

### Fixed

- Under the JIT: `specular()` matches the interpreter and honours `__nonspecular` (#111); a light parameter's default
  in a named space matches the interpreter (#123); `trace()` and `occlusion()` honour their optional parameters; an
  `if` that no point enters is skipped.
- An unknown `Option "sampling"` sampler falls back to the default (#76).
- `Geometry "dlo"` no longer crashes under raytrace (#129).
- The texture disk cache no longer aborts on Linux (#46).
- Thin pole slivers are no longer dropped by reyes and zbuffer on Linux (#57).
- A continued shadow ray keeps its destination and no longer hits geometry beyond its light (#153).
- Shader DSO operands that return nothing step through varying arguments correctly.
- Grid derivatives no longer read inactive points, `normalFix()` honours its start, and `Ci` and `Oi` always start at
  `Cs` and `Os`.
- Displaced CSG renders are the same every time.
- A traced `shadow()` with no light running answers "not shadowed" (#236).
- A one-argument `illuminance(P)` in a `.slo` surface gathers light (#126).
- One-channel textures are no longer read past the end of their data (#297).

## [1.1.5] - 2026-12-30

1.1.0 with five fixes ported from `master`, each raising the patch version by one. Only 1.1.0 and 1.1.5 are published.

### Changed

- `orender -v` and `oshader -v` print a version that can carry a pre-release marker, so builds can be told apart and ordered (#360).

### Fixed

- `orender` reads gzip-compressed RIB files, and the RIB writer writes them (#368).
- A syntax error in a RIB file is reported as an error, and `orender` exits with status 255; the frame is still rendered (#369).
- The RIB writer writes every `Option` the renderer accepts; six kinds of option were dropped, so a scene written back, or sent to a network render server, could render differently (#298).
- RIB strings follow the escape sequences of RISpec 3.2 when read and written, so a string can hold a quote; a backslash before any other character is dropped, so a Windows path is written `"C:\\dir"` (#370).

## [1.1.0] - 2026-12-25

The sampling milestone, made from `master` of 22 October 2026 (spec 039).

### Added

- A new sampler: every random number comes from the sample it belongs to, so a render no longer depends on how
  threads are scheduled (spec 039).

### Changed

- Internal: the common infrastructure (diagnostics, memory, the RenderMan vocabulary) is one shared library,
  `libRIBCommon` (spec 023).
- The shading library reaches the renderer only through its services, and the JIT honours the photon pass's
  illumination hook, so a photon render with `.slo` lights no longer crashes (spec 024).
- Saved files and the network handshake carry their own version numbers (#427).

### Fixed

- Reyes and zbuffer edges are watertight, and T-junction cracks between grids are closed (#50, #51).
- The raytrace hider's midpoint depth and camera depth are right (#47, #49), and reyes clamps its average and midpoint
  depth.
- Jittered ray origins stay above the surface.
- Photon maps are no longer freed while still in use.
- `.slo` string defaults, the compiler's prototype reads and `osProcessEscapes` no longer read or write past their
  buffers.
- Illumination hooks receive the values their operands were given.
- A no-argument `solar()` light emits photons from a fresh state.

## [1.0.5] - 2026-12-30

1.0.0 with five fixes ported from `master`, each raising the patch version by one. Only 1.0.0 and 1.0.5 are published.

### Changed

- `orender -v` and `oshader -v` print a version that can carry a pre-release marker, so builds can be told apart and ordered (#360).

### Fixed

- `orender` reads gzip-compressed RIB files, and the RIB writer writes them (#368).
- A syntax error in a RIB file is reported as an error, and `orender` exits with status 255; the frame is still rendered (#369).
- The RIB writer writes every `Option` the renderer accepts; six kinds of option were dropped, so a scene written back, or sent to a network render server, could render differently (#298).
- RIB strings follow the escape sequences of RISpec 3.2 when read and written, so a string can hold a quote; a backslash before any other character is dropped, so a Windows path is written `"C:\\dir"` (#370).

## [1.0.0] - 2026-12-24

The first milestone, domain separation, made from `master` of 8 October 2026 (spec 022). It holds everything from the
rename from Pixie to that date.

### Added

- A second shader backend: `oshader --jit` compiles a shader to LLVM bitcode (`.slo`), which the renderer turns into
  native code. The `.rslo` interpreter remains, and the format can be chosen per object, per scene or at build time
  (specs 011, 012, 014, 017).
- `sloinfo`, which describes a `.rslo` or `.slo` shader.
- `orender-wire`, a viewer for RIB scenes and for the data files a render writes (photon maps, irradiance caches, point
  clouds, brick maps), on macOS and Linux (specs 006, 016).
- Solid CSG operations: union, intersection and difference, evaluated on demand (specs 013, 021).
- Full subdivision surfaces: Catmull-Clark and Loop, every RISpec tag, `HierarchicalSubdivisionMesh` and motion blur
  (spec 010).
- NURBS trim curves that cut the same holes on every hider (spec 009).
- Blobby implicit surfaces with every field primitive and operation (spec 015).
- Imager shaders (spec 005).
- The `framebuffer` display in a helper program on macOS and Linux, with Wayland support (specs 002, 004).
- Textures from PNG, OpenEXR and RGBE (Radiance HDR) images, baked by `otexmake` or used directly, with an optional
  disk cache (specs 018, 019, 020).
- Python (`prman.py`) and Lua (`prman.lua`) bindings that write RIB.
- Structured logging, chosen with `ORENDER_INSTR_LEVEL` and `ORENDER_INSTR_OUTPUT`.
- An architecture check that keeps each part of the renderer within its allowed dependencies (spec 022).
- A documentation site built with Hugo (spec 001).

### Changed

- Compiled shaders use the `.rslo` extension; `.sdr` files still load (spec 003).
- The build installs shared and static libraries with version numbers, the RIB output library included, and every
  RenderMan library is named `libRIB*`.
- The reyes and raytrace hiders share one lens sampler, one sample generator and one compositor, and every hider shares
  one pixel-filter step (specs 007, 008).
- The display drivers for TIFF, PNG, OpenEXR and RGBE share one implementation.
- The code base moved to C++20 and C17, with 64-bit portable reading and writing of photon maps, point clouds and deep
  shadow maps.
- Saved files and the network handshake carry their own version numbers (#427).

### Removed

- The old Qt/FLTK user interface in `src/gui/`.

### Fixed

- The raytrace hider's depth of field is no longer biased toward the lens centre (spec 007).
- Under the JIT, a point no light reaches no longer gets garbage light from `diffuse()` and `specular()`.
- A shader parameter's default in "shader" space is right under the JIT.
- The JIT's `vtransform()`, `ntransform()` and `transform()` convert in the right direction.
- The compiler's common-subexpression pass no longer corrupts code across `if`/`else` branches.
- The compiler refuses `Ps` in a surface shader.
- Exposure is applied before the imager shader runs, as RISpec says.
- Comparing a varying element of a `uniform string` array no longer crashes the interpreter.
- The teapot's dark spot at its apex, motion blur of a rotating camera, and stale pixels from a skipped bucket are
  fixed.
- Buffer overflows from `sprintf` are gone.

## Before version numbers (February 2025)

openRender began as a rename of Pixie, Okan Arikan's RenderMan-compliant renderer, on 10 February 2025: a CMake build
and install, the documentation converted to Markdown, and semantic versioning. Version numbers are tracked from 1.0.0
above.
