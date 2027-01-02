<!-- SPECKIT START -->
For additional context about technologies to be used, project structure,
shell commands, and other important information, read the current plan
<!-- SPECKIT END -->

# openRender

RenderMan-compliant photorealistic renderer, C++20, LGPL-2.1. Evolved from
Pixie (Okan Arikan). Supports RIB parsing, Reyes and ray-tracing hiders, its
own RSL shading language with an LLVM JIT backend, multi-threaded and
network rendering, and TIFF/PNG/OpenEXR/RGBE output. Current maintainer:
Juvenal A. Silva Jr.

## Build

```bash
cmake --build build --config Release
```

From-scratch configure/build steps live in `COMPILING.txt` / `INSTALL.md`.
Key CMake options: `USE_FLEX_BISON`, `INSTALL_SELFCONTAINED`,
`OPENRENDER_COMPAT_SOVERSION`, `OPENRENDER_PYTHONDIR`, `OPENRENDER_LUADIR`,
`OPENRENDER_ENABLE_JIT` (default ON), `OPENRENDER_LLVM_MIN_VERSION` (default 15),
`OPENRENDER_ENABLE_OIIO` (OpenImageIO image backend and the `oiio` display driver,
default OFF, needs OpenImageIO 3.0 or newer),
`OPENRENDER_TSAN` (ThreadSanitizer, off by default), `OR037_RECAPTURE` (test baselines).

**Version marker (GitHub #360).** `orender -v` prints `X.Y.Z-dev.S.F` (`1.4.0-dev.S.F` while master is 1.4; `X.Y.Z` is `project(openRender VERSION ...)`): `S` counts the spec merges since the minor and `F` the fix merges since the last spec; a spec's completion PR raises `S` and sets `F` to 0, a fix PR raises `F`, and a milestone spec's completion PR moves the minor and starts again at `dev.0.0`. The marker is the default of `OPENRENDER_VERSION_PRERELEASE` in the root `CMakeLists.txt` (the rule is in `DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md`); `-D`, then the environment variable (empty = no marker), override it; only string forms carry it (`Version_Banner`, label `version`).

**flex and bison are mandatory.** No pre-generated parser sources are kept in
the repo, so there is nothing to fall back to; the old `USE_FLEX_BISON=OFF`
option promised a fallback that could only ever fail and has been removed.
macOS needs Homebrew's bison (the system one is 2.3); the system flex is fine.

**macOS builds vendor libpng/libtiff/zlib/OpenEXR/LLVM via vcpkg when
`VCPKG_ROOT` is set — Homebrew otherwise.** Homebrew's bottles are pre-built
for whatever macOS SDK Homebrew's own CI happened to run on, not for this
project's actual `CMAKE_OSX_DEPLOYMENT_TARGET` (13.3), so a Homebrew-linked
binary silently can't honor that floor (`ld` warns about this at link time —
that's the warning to trust, not dismiss). Run `scripts/setup-vcpkg-macos.sh`
once to clone+bootstrap a shared vcpkg checkout (default `~/.vcpkg`) and get
the `export VCPKG_ROOT=...` / `export VCPKG_INSTALLED_DIR=...` lines to add
to your shell profile yourself — the script never edits it for you. With
those set, the root `CMakeLists.txt` auto-detects the toolchain file, host
triplet (`arm64-osx-openrender`/`x64-osx-openrender`), and overlay triplets
before `project()`, so a bare `cmake -B build -S .` picks up vcpkg with zero
extra flags; every worktree pointed at the same `VCPKG_INSTALLED_DIR` shares
one compiled tree instead of each paying for its own. Leaving `VCPKG_ROOT`
unset falls back to Homebrew exactly as before. See `vcpkg.json` and
`CMake/vcpkg-triplets/*.cmake` for the manifest/triplet definitions.

**LLVM is vendored core-only** (`default-features: false`, `features:
["default-targets"]` in `vcpkg.json`) — no clang/lld/mlir/tools/bindings,
just the component libraries `llvm_map_components_to_libnames` needs (core,
orcjit, native, bit{reader,writer}, support) plus the host's native codegen
backend. That trims a lot off the default vcpkg `llvm` port's build (which
pulls in clang+lld+tools by default), but it's still by far the most
expensive thing in this manifest: measured at **~110 minutes** for a from-
scratch build on Apple Silicon, versus low single-digit minutes for the four
image/format libs combined. It's a one-time cost per baseline bump (vcpkg's
binary cache reuses it after that), but budget for it — don't `rm -rf
~/.vcpkg` or bump `builtin-baseline` without expecting to pay it again.
Building LLVM pins every core near 100% for that whole stretch; if that's a
problem (thermal, sharing the machine), throttle the actual build processes
with `renice`/`taskpolicy -b`, not `-j1` — vcpkg has already fixed the
parallelism for that invocation by the time `cmake -B` returns control to
you, so there is no flag to pass in after the fact.

CI builds these libraries with `.github/actions/vcpkg` and caches the installed tree; the key hashes `vcpkg.json` and the platform's
triplet files, so even a comment edit in a triplet rebuilds LLVM. The macOS jobs and the self-contained Linux archive use it; the Linux test
jobs and the `.deb` packages use the distribution's libraries, LLVM 18 included. `.github/workflows/package.yml` builds and tries the packages.

**CMake floor is a flat 3.19** (what the JIT and a future OSL integration
target). `-DOPENRENDER_ENABLE_JIT=OFF` skips LLVM detection entirely and builds
the interpreter alone; it no longer affects the CMake floor. **Supported
baseline is Ubuntu 24.04** (cmake 3.28, GCC 13, LLVM 18) — 22.04's GCC 11 has no
`<format>` and 20.04's GCC 9.4 has no `<source_location>`, so neither can build
this tree with stock toolchains. Never write `find_package(LLVM <N>)` — LLVM's config-version file
treats a requested version as an exact major.minor match, not a minimum, so it
silently rejects every newer LLVM; find version-less and compare
`LLVM_PACKAGE_VERSION` by hand.

## Running a render

```bash
SHADERS="$(pwd)/openrender/shaders" \
ORENDERHOME="$(pwd)/openrender" \
DISPLAYS="$(pwd)/openrender/displays" \
GEOMETRIES="$(pwd)/openrender/geometry" \
build/src/orender/orender <rib>
```

Test scene with a `Display` statement: `examples/rib/camera-dof.rib`.
Env var is `ORENDERHOME` (not the old `PIXIEHOME`, since commit `fe9b4cf`).

**Deploy-tree gotcha:** the `openrender/` directory at repo root is a
disposable, gitignored deploy tree only refreshed by `cmake --install`
(which needs prefix workarounds to run without sudo locally). A plain
`cmake --build` does **not** refresh the compiled `.slo`/`.rslo` shaders
inside it.

**Where the compiled shaders actually live:** `${CMAKE_BINARY_DIR}/shaders/` —
59 `.rslo` (+ 59 `.slo` when the JIT is on), produced by `shaders/CMakeLists.txt`
as a **build** step. The tracked `shaders/` tree holds only `.sl` sources and
`includes/`; compiled objects never land next to them. `cmake --install` copies
the build-tree objects into the deploy tree — it no longer compiles anything.

**`shaders/` is the shipped library only; test shaders go in `tests/shaders/probes/` (GitHub #290).** The 79 probes and
fixtures written for tests live there, are compiled the same way into `${CMAKE_BINARY_DIR}/tests/shaders/probes`
(`OPENRENDER_PROBE_SHADER_DIR`, target `openrender_probe_shaders`) and are never installed. A test that renders sets
`SHADERS=${OPENRENDER_TEST_SHADERPATH}` (the shipped build directory, then the probes), never the raw
`${CMAKE_BINARY_DIR}/shaders`, or a probe silently fails to load. A suite's own shaders (`tests/visual/shaders`,
`tests/arealight/shaders`, ...) are unchanged. The 138-shader checks read both directories, so "138" is 59 shipped + 79 test:
a new `.sl` in either needs a reference for each check that globs them: `tests/shaders/references/<name>.rslo`
(`ShaderCompilerImmutability`), the lines for its `.rslo` and `.slo` in `src/libshader/tests/reference/{macos,linux}/shaders.sha256`
(`Shaders_BytesUnchanged`; captured on each platform with `check_shaders_bytes.cmake` and `-DRECAPTURE=ON`) and its
`sloinfo` record in `tests/shaders/references/sloinfo137/` (`Sloinfo_Output137`, `ShaderMetadata_Shipped`), and the count
of 138 in `Compiler_Bytes137`, `Compiler_Detection`, `Compiler_MetadataEqualsReader`, `Sloinfo_Output137` and `ShaderMetadata_Shipped` moves with it.

So `cmake --build && ctest -L visual` works from a clean clone, with no install
step and no dependency on the gitignored `openrender/` deploy tree. Verified by
renaming `openrender/` aside and running the suite: 191/191.

**Library names (spec 033).** The shading engine library is `libRSLRuntime` (it was `libshader_shading`), the inspection library
`libRSLInfo` (it was `libshader_runtime`; it also holds the shader-metadata API), `libshader_jitmeta` is the internal static
`libRSLJitMeta`. The old names resolve for one release in three forms: CMake ALIAS targets (`libshader_shading`, `libshader_runtime`,
`libshader_runtime_static`, `rslo`, `rslo_static`, `libshader_jitmeta`), exported aliases (`openRender::shader_shading`,
`shader_runtime`, `shader_runtime_static`) and compatibility symlinks next to the new files; a binary linked against
`libshader_shading.1.dylib`/`.so.1` or `libshader_runtime.1.dylib`/`.so.1` must be relinked. In an incremental tree the OLD real files
and `CMakeFiles/libshader_*.dir` stay on disk after the rename: `Link_RenameAliases` fails on them until they are removed.
The shader compiler library is `libRSLCompile` (it was `libshader_compiler`; spec 043). The old names resolve for one release in the same three forms: the
CMake ALIAS targets `libshader_compiler` and `libshader_compiler_static`, the exported aliases `openRender::shader_compiler` and `shader_compiler_static`
(defined in `openRenderConfig.cmake.in`), and the compatibility symlinks `libshader_compiler.{dylib,so,a}`; a binary linked against
`libshader_compiler.1.dylib`/`.so.1` must be relinked. In an incremental tree the OLD real files stay on disk after the rename and `Link_RenameAliases`
fails on them until they are removed. Its public headers are `RSLCompile.h` (strict C17) and `RSLCompile.hpp` (C++20), installed with the other public
headers (`OPENRENDER_PUBLIC_HEADERS`), and the package targets are `openRender::RSLCompile` and `RSLCompile_static`.
Compiler API 1.1.0 (spec 044) adds `OrRslcCapabilities::rsl2Layers` and reports RSL 2.0 layer 1 as compilable; an object that uses a layer-1 construct is `.rslo` format 2.1.0 or `.slo` format 2.3.0 and carries the language marker `2.0`.
The shading runtime library is `libRSLShade` (spec 052; it has no older name, so there are no aliases): shared only, one new target, installed as `openRender::RSLShade` with `RSLShade.h` (strict C17) and `RSLShade.hpp`
(C++20) in `OPENRENDER_PUBLIC_HEADERS`. It is Shading's second target: it links `libRSLRuntime` (the engine), `libRIBCommon` and `libRIBShadeop`, **never `libRSLInfo`**, and carries private, hidden copies of the State and
Texturing sources it needs; only the `orRsls*` functions of the header leave it (`exports.txt` on macOS, `exports.map` and `--exclude-libs` on Linux: `Shade_SymbolTable`).

**Dependency tracking is now real**, which retires the old staleness trap:
editing a `.sl` recompiles it, editing any `.slh` recompiles the shaders, and
**rebuilding `oshader` recompiles every shader**. A green `-slo` run after an
emitter change is now genuine evidence. (`.slh` dependencies are deliberately
coarse — all shaders depend on all headers; a full 214-object rebuild measured ~1.4s at `-j4`.)

An ABI/signature mismatch between stale bitcode and current runtime C++
(`op_*`/`rsl_*` functions) is still not caught at build or link time if you
somehow hand-place an old `.slo`; it reads garbage arguments at JIT call sites,
typically surfacing as a crash with implausible values (e.g. a negative array
stride) deep in a runtime function that itself has no bug.

**Corrected 2026-09-12 — `wood`, `blue_marble` and `brushedmetal` `.slo` are
NOT "stale/broken on master".** This file previously said to expect those
three `-slo` variants to fail independently of your change. Measured: all 69
`.slo` were regenerated from scratch and the full suite passed **191/191**,
with those three moving by −0.15, −1.39 and −0.24 block-avg-diff against a
threshold of 20 — i.e. within sampling noise, on both old and fresh bitcode.
Do not pre-emptively distrust a green result on them.

**`oshader -I <path>`/`-D <symbol>` (space-separated) fixed (GitHub #12).**
Both flags previously only read their value from the same argv token
(`-Ipath`/`-Dsymbol`); the customary space-separated form (`-I path`) silently
registered an empty value and left the path/symbol to misparse as a phantom
second source file, failing with `Output file specified with multiple input
files...` whenever `-o` was also given. Both forms now work; a bare trailing
`-I`/`-D` with nothing following prints `<flag> expects a path`/`a symbol`
and is skipped rather than silently misparsed. The `SHADERS_INCLUDE`
environment variable (documented in `oshader --help`) remains a valid
alternative to `-I` but is no longer required as a workaround.

## Repository layout

```
├── CMake/                CMake modules
├── doc/, docs/            Documentation
├── examples/rib/          Example + test RIB scenes
├── geometry/              Geometry examples
├── man/                   Manual pages
├── shaders/               Default RSL shaders (the shipped library only; test shaders: tests/shaders/probes/)
├── specs/NNN-feature/      Spec-kit feature specs (see Dev Workflow below)
├── src/
│   ├── common/             Infrastructure → libRIBCommon (shared + static): algebra/math, diagnostics,
│   │                       arena, RI vocabulary + tokens, CVariable/variable grammar, stats, sampling,
│   │                       plug-in version check (pluginAbi.{h,cpp})
│   ├── ri/                 RenderMan interface implementation (the renderer core)
│   │   └── transport/      the integrators and capabilities (spec 030); since spec 042 the direct integrator (directIntegrator.*: the estimator over an OrRenderWork), the transport services table (transportServices.h), the film (film.h), renderDispatch.*; the frame consumer is src/ri/render/directFrameConsumer.*
│   ├── libshader/
│   │   ├── compiler/        RSL compiler (formerly src/oshader) → libRSLCompile (shared and static): the public C API public/RSLCompile.h and the C++20 wrapper public/RSLCompile.hpp, the implementation of the API in api/, the parser and emitters
│   │   ├── runtime/         the .rslo INSPECTION parser (rsloGet/rsloDelete, rslo.h), an object library inside libRSLInfo; NOT the loader
│   │   ├── metadata/        the shader-metadata API (include/openrender/ShaderMetadata.h, internal) and its readers → libRSLInfo (shared + static;
│   │   │                    formerly libshader_runtime)
│   │   ├── shading/         the shading engine AND both shader loaders (parseShader in rslo.y, parseSloShader), ShadingSystem (the facade, cache and format
│   │   │                    precedence), IShaderBackend, the group builder and its group (shaderGroup.{h,cpp}: ShaderGroupBuilder, CShaderGroup) and network (shaderNetwork.{h,cpp}: CShaderNetwork), bundles.{h,cpp} → libRSLRuntime (formerly libshader_shading)
│   │   ├── lights/          the light service (spec 041) → libRSLRuntime: CLightService, the light ABI (lightAbi.h, 1.0.0), the registry, the ten kinds (analyticLights, meshLight, classicLight), the seam
│   │   ├── shade/           libRSLShade (spec 052): the shading runtime library for a host that has no renderer. public/RSLShade.h (strict C17) and RSLShade.hpp (C++20), api/ (sessions, handles, loading,
│   │   │                    parameters, scenes, evaluation, diagnostics), adapter/ (the host-services adapter, the batch source, the texture host), probe/ (the light probe shader embedded in the library);
│   │   │                    private copies of the State and Texturing sources compiled in, hidden → libRSLShade (shared only), libRSLShade_internal (static, not installed, for the white-box tests)
│   │   └── include/         RSLShading.h, RSLShadingState.h (API headers) and the internal ShaderMetadata.h (not installed)
│   ├── oshader/            RSL→.rslo/.slo compiler CLI: a front end over RSLCompile.h and nothing else (oshader, oshader --jit)
│   ├── rslo/, rsloinfo/, sloinfo/   Shader inspection CLIs (rslo/ holds only the ALIAS targets `rslo`/`rslo_static`; sloinfo reads shaders through ShaderMetadata.h only; src/sloinfo/sloinfoJson.{h,cpp} writes its `--json`, spec 067)
│   ├── orender/            Main renderer executable; the machine interface (spec 067): eventStream.{h,cpp} (`--events`), capabilityReport.{h,cpp} (`--capabilities`), cancelSignals.{h,cpp} (SIGINT and SIGTERM), exitStatus.h (the exit-status table)
│   ├── preview/             orender-wire scene wireframe viewer (libribpreview + macOS/Linux frontends)
│   ├── display/            Display Outputs: dsply.h (display interface 2.0.0), file/framebuffer/openexr/rgbe drivers
│   ├── shadeop/            Shader DSO Operands → libRIBShadeop (shadeop.h 1.1.0, declaration parser, scan, per-thread data)
│   ├── procedures/         Geometric Procedures: dlo.h, implicit.h, the one loader for dlo/implicit/DynamicLoad
│   ├── include/            orplugin.h / orplugin.hpp, the shared plug-in convention (installed)
│   ├── otexmake/, precomp/  Texture / precomputation tools
│   ├── python/, lua/        Language bindings
│   └── gui/                 REMOVED (legacy GUI deleted; see DEVNOTES.md)
├── tests/                  Unit + visual regression tests
└── DEVNOTES.md / DEVNOTES_DETAILS/   Living status doc + deep-dive guides (see below)
```

## Architecture

### Hider system
`CHider` (`src/ri/hiders/hider.h`) is the base of every hider (spec 029). It owns its thread's
`CShadingContext` (Shading, `final`, no virtuals), declares `renderingLoop()`, and is the context's tracer and,
for Geometry, its ray-side context (`IRayContext`, spec 031; `CReyes` also implements the dicing interface `IDicer`). Implementations:
- `CReyes` (bucket rasterizer) → `CStochastic` (motion blur, DOF) and `CZbuffer` (classic depth buffer)
- `CRaytracer` — primary camera rays (no native motion blur support yet — open issue)
- `CPhotonHider` — photon map pass

Hiders are chosen through a registry (spec 030): `hiderRegistry()` (`src/ri/hiders/hiderRegistry.{h,cpp}`) holds one table per hider
kind (`OrHiderTable`, `hiderAbi.h`, version 2.0.0, internal until spec 051): its name and aliases, the capabilities it provides, the
dispatcher that drives it and `create`/`destroy`. `renderer.cpp:beginFrame()` resolves the `Hider` name, builds one hider per thread
through the table and never names a concrete hider (`Registry_CoreNamesNoHider`). Adding a hider = a class inheriting `CHider` plus a
table defined in the hider's own source file and its getter added to `registerBuiltinHiders()` (`builtinHiders.cpp`); a hider outside
the core registers itself with `OR_REGISTER_HIDER(getter)` (`hiderAbi.hpp`) and the core is not edited at all. Every hider derives from
`CHider`, whose constructor installs the Hiders' `IIrradianceSampler` on the context it owns (spec 032), so a table's `create` inherits it.

### Shading pipeline
```
.sl source → oshader (rslo.y grammar + IR passes: DCE, ConstFold, CSE, UniformLifting)
           → .rslo (interpreter bytecode)  or  .slo (LLVM JIT bitcode, via `oshader --jit`)
           → ShadingSystem (find or load by name, per-format backend: IShaderBackend, one cache)
           → a shader instance (CShaderInstance; CProgrammableShaderInstance is what the two built-in backends make), bound to CAttributes
             through ShaderGroupBuilder (a group of one layer is its layer's instance)
           → per-point execution: varying[][] float buffers (interpreter)
             or native code via shared op_*/rsl_* C-linkage ABI (JIT)
```
Shader format precedence, evaluated in `ShadingSystem::resolvePreference()`: `Attribute "shade" "shaderformat"` (per-primitive)
> `Option "shaderformat"` (scene-wide) > `OPENRENDER_DEFAULT_FORMAT` (a `#define` in `config-cmake.h.in:37`, "rslo"; not an environment
variable). The preferred format is tried first, then the others by priority; a format the build cannot offer warns once and the next loads.

Key files: `src/ri/patches.cpp` (tessellation, computes `Ng`), `src/ri/patchUtils.h`
(`normalFix()` — repairs degenerate `Ng`), `src/ri/shading.cpp` (3 `Ng→N` fallback
sites), `src/ri/shaderFunctions.h` (built-ins), `src/ri/zbufferQuad.h`.

### Attributes system (4 layers, all must stay in sync when adding a token)
1. Token constants — `src/ri/ri.h` / `ri.cpp`
2. RIB parsing — `RiAttributeV()` in `src/ri/rendererContext.cpp`
3. Storage/query — `CAttributes` in `src/ri/attributes.h/cpp` (`find()`)
4. Pre-declaration — `CRenderer::initDeclarations()` in `src/ri/render/rendererDeclarations.cpp`, which fills Graphics State's `CDeclarations` (`src/ri/state/declarations.cpp`) (required, or RIB parser rejects the attribute with "Parameter not declared" before it ever reaches step 2)

### Graphics State handles (spec 025)
`CAttributes` and `COptions` hold other domains' objects only as opaque,
reference-counted handles (`ShaderGroupRef`, `MapRef`, `src/ri/state/stateHandles.h`):
`CShaderInstance` derives from `CShaderGroupRefTarget`, `CPhotonMap` from
`CMapRefTarget` (through Shading's `CPhotonMapRefTarget`), and the owning domain turns a handle back into its own type with
an inline accessor (`shaderInstanceOf`, `lightInstanceOf` and `photonMapOf`, all Shading's). The
shader slots are private and written through `bind*()`; a `bxdf` slot, a
Surface/Bxdf last-bound record (`governingMaterial()`) and a scoped pattern-node
table (`patterns`) exist for later specs. See gotcha 24.

### Texture system (spec 027)
`CTextureSystem` (`src/ri/texture/textureSystem.h`) owns Texturing's state for one
frame: the tile cache and the per-thread budgets (`TexturePerthread`), the file
families, and the load lock. The core creates it in `beginFrame()`
(`CRenderer::textureSystem`, with a `CSearchPathResolver` over `texturePath` as its
`CTextureFileResolver`) and deletes it in `endFrame()`. Handles are opaque
(`TextureHandle`); a lookup takes a caller-built `TextureOpt` (the options and the
position in the sample stream, which the caller writes back with
`commitTextureDraws()`) and the thread's `TexturePerthread`, never a shading context.
Shading reaches textures only through `CRendererServices::textureSystem()` and
`libshader/shading/textureCalls.{h,cpp}`; the 3D channel operations go through
`texture3dResolve/Lookup/Store` on the services. The RGBE codec lives in
`libRIBCommon` (`src/common/rgbe.{h,cpp}`). See gotcha 25.

### Plug-in ABIs (spec 037)
Every plug-in family declares an interface version, `OR_ABI_VERSION(major, minor, patch)` =
`MAJOR<<16 | MINOR<<8 | PATCH` (MINOR and PATCH are 8 bits; a change that needs more is a MAJOR
change), through an exported query symbol (`orDisplayAbiVersion`, `orShadeopAbiVersion`,
`orDloAbiVersion`, `orImplicitAbiVersion`, optional `orDynamicLoadAbiVersion`) declared by a
`*_DECLARE_VERSION()` macro. The version-history table in each family header's comment is the single
source of its numbers; `DEVNOTES_DETAILS/PLUGIN_ABI.md` and the display guide quote it
and `PluginAbi_DocPaths` compares them. One routine, `checkPluginVersion` (`src/common/pluginAbi.cpp`,
`libRIBCommon`), makes every load decision: a supported MAJOR loads, a newer MINOR loads with one
warning, any other MAJOR is rejected, and a module without the symbol loads as 1.0.0 with one warning
and is rejected from openRender 1.2.0 (`OR_PLUGIN_UNVERSIONED_SUNSET`); DynamicLoad never warns.
Display 2.0.0 is a function table (`OrDisplayPlugin`: `start`/`data`/`finish`) over a per-display
context and a `const` `OrDisplayInfo` snapshot; `CDisplayHost` (`src/ri/render/displayHost.*`) loads
and drives it, and MAJOR 1 modules and `RiCustomDisplay` run through the confined adapter
(`displayV1Adapter.*`, the only files that name a v1 display type). Shader DSO operands live in
`libRIBShadeop` (`src/shadeop/`, shared and static like `libRIBCommon`): one hand-written declaration
parser (the flex/bison `dso` grammar is gone), one scan, per-thread operand data (`shadeop` 1.1.0).
`src/procedures/` is the one loader for `dlo`, `implicit` and DynamicLoad modules, reference-counted,
with a frame reference that keeps a DynamicLoad generator's module until the frame's geometry is
destroyed (the hook is installed at `RiBegin` like the services). Texturing reaches the AOV channel
registry through `CTexture3dChannelSource` (`texture3dChannels.*`), not the renderer core. The legacy
families keep their `SHADEOP_*`/`DLO_*`/`IMPLICIT_*` macro prefixes on purpose; the convention and
display 2.0.0 use `OR_*`/`Or*`. The public headers come from one list,
`OPENRENDER_PUBLIC_HEADERS` (`CMake/openRenderPublicHeaders.cmake`), installed into
`OPENRENDER_INCLUDE_INSTALL_DIR` (`<ORENDERHOME>/include` self-contained, `include/openRender` FHS);
`file_base.h` is not installed. See `DEVNOTES_DETAILS/PLUGIN_ABI.md` and gotcha 27.

### Image I/O utility library (spec 048)
Constitution 1.5.0 adds the class **ImageIO** (`src/imageio/`, `libRIBImageIO`): the first *utility library*, a library that depends on Infra only and
that exactly two domains may use, Texturing (the OIIO decode and bake, `imageInputOiio.*`, `texmake.cpp`'s `COiioBakeSink`) and Display Outputs (the `oiio`
display driver, `src/display/oiio/`). It is built only with `-DOPENRENDER_ENABLE_OIIO=ON` (`HAVE_OIIO`, defined on `ribRender_obj` only, never in `config.h`), is
shared only, and is the one image of the install tree that carries OpenImageIO (`ImageIO_SingleCopy`); only `orimageio::` leaves it (`exports.txt` on macOS,
hidden visibility and `--exclude-libs` on Linux), and its header `orImageIO.h` names no OIIO type. `Option "imageio" "backend" ["legacy"|"oiio"]` and the per-call
`"string imageio"` parameter of the four `Make*` calls select the backend (the call wins over the Option, then `legacy`); `otexmake -imageio`; `Display ... "oiio"`
is the driver. The legacy path is the default and is unchanged: with OIIO off every image, file and hash is identical (the per-platform legacy bake hashes,
`tests/unit/imageio/fixtures/bake/legacy-bake-{macos,linux}.sha256`). See `DEVNOTES_DETAILS/IMAGE_IO.md` and gotcha 45.

### Scene Interface services and the active context (spec 038)
The Scene Interface (`src/ri/parse/`, `src/ri/output/`, the generated parsers) includes no renderer-core
header and references no `CRenderer`/`CRendererContext` symbol (`SceneInterface_NoCoreInclude`, `_RibOutNoCore`).
The declared variables are Graphics State's `CDeclarations` (`src/ri/state/declarations.{h,cpp}`, reference
counted, acquired by `CRiStandardSession` or by `CRenderer::initDeclarations()`); the grammar reaches variable
lookup and file search through two Scene-owned services (`CRiDeclarationService`, `CRiFileSearchService`,
`parse/riServices.h`) that the renderer core implements (`CCoreDeclarationService`/`CCoreFileSearchService`) and
that a program without a renderer gets from `CRiStandardSession`. The `if` evaluator is `riEvaluateCondition`
(`parse/riCondition.h`). `riHooks.h` lives in `src/ri/parse/`. The active RI context is installed explicitly
(`riInstallContext`, `riUninstallContext`, `riPreviousContext`); a back-end registers a named factory
(`RiRegisterBackEnd`) and a program starts it with `RiBeginBackEnd`/`RiEndBackEnd` (the preview registers
itself as `"preview"`). `libRIBVector` compiles only the Core files in
`tests/architecture/ribvector-core-residual.txt`, a list that only shrinks (it holds no file since spec 064). See gotchas 29 to 33.

### Volume shader segments (spec 056)

`Interior` and `Exterior` volume shaders run for every surface, once per ray segment, for the rays a surface shader
spawns with `trace()` (and `environment("raytrace")`), `gather()`, `transmission()` and ray-traced `shadow()`. The step
belongs to Shading (`libshader/shading`): `CSegmentRay` and `CSegmentBundle` (`bundles.{h,cpp}`) are the base of the trace,
transmission and gather bundles, which call `attenuateHits()`/`attenuateMisses()` from their `postShade()`, and
`CShadingContext::shadeVolumeSegments()` (`shading.cpp`) runs the shader in a state of its own (`volumeSegment`) over the
segments. The volume is chosen by the spawning surface (the shaded object of the state that runs the builtin) and the side
of the ray against that surface's `N` at the call (`CTraceLocation::sideN`; a light's `shadow()` reads the snapshot
`lightSideN` taken before the lights run). `Atmosphere` is a different thing and unchanged: camera rays, never matte. No
services member, no `ITracer` change and no `kRendererServicesVersion` step. Nothing about it is CSG-specific:
`selectVolumeShader` and `ATTRIBUTES_FLAGS_SOLID_FRAGMENT` are gone. See gotcha 36.

### GI stores (spec 032)
The irradiance cache and the photon map are passive storage in Texturing: `CIrradianceCache` (`src/ri/texture/irradianceCache.{h,cpp}`,
through `irradianceStore.h`) and `CPhotonStore` (`photonStore.{h,cpp}`) hold records, answer lookups, write and read their files, and
name no shading context, hider, renderer or data viewer. Shading's `libshader::irradianceLookup` (`irradianceCalls.{h,cpp}`) does the
lookup, the miss hand-off and the insert for the interpreter and the JIT; the sampler that computes a new sample is the Hiders'
`CIrradianceSampler` (`hiders/irradianceSampler.cpp`), installed on every hider's context and as the process default through Shading's
`IIrradianceSampler`. Hiders reach a photon map through Shading's `photonMapAccess.h`; Core's header-only `CPhotonMap`
(`render/photonMap.h`) composes the store, the handle target and the data viewer's adapter (`dataviewer/photonMapView`). Since spec 040
the cache is a read-only fixed part, a Shading batch scope and a canonical end-of-frame commit, a lookup of the photon map is a pure function, and
both stores are byte-identical across runs, thread counts and `-P:N` (`common/giHash.h` supplies the hashes). See gotcha 37.

### Hider and integrator registries, the Transport domain (spec 030)
There are ten domains since constitution 1.4.0: **Transport** (`src/ri/transport/`) holds the integrators (the transport strategies a
frame is rendered with) and the capability vocabulary hiders and integrators negotiate with (`capability.h`: `rasterization`,
`display-output`, `display-channels`, `deep-shadow-output`, `illumination-hook`, plus reserved names). It includes Infra only today;
Hiders may include it (`hiderAbi.h` does) and Transport includes no Hiders, Scene Interface or Core file
(`ArchFixture_transport_*`). `integratorRegistry()` holds the built-in `classic` (the default: it executes nothing, every image is
unchanged) and the integrators a program registers with `OR_REGISTER_INTEGRATOR`; both registries share the name and alias rules of
`common/kindRegistry.h` (exact, case-sensitive, a collision refuses the whole table). The Scene Interface carries an `Integrator
"<name>" [parameters]` statement (`RiIntegrator`/`RiIntegratorV`, `rib.y`, `ribOut`; ignored silently by the preview) stored in
`COptions` (`integrator`, `integratorHandle`, `integratorParameters`); the name is resolved at frame begin, like the hider's. The
renderer core keeps the frame's choice in one slot, `frameTransport()` (`render/rendererTransport.{h,cpp}`: the resolved hider and
integrator, the integrator instance and the hider's traits), written only by `CRenderer` before the render threads start and after
they are joined. See gotcha 38.
Since spec 042 `Integrator "direct"` is a rendering integrator (integrator interface 2.1.0, light ABI 1.1.0; gotcha 56): the table's `render` slot lights the visibility samples a hider hands it. Since spec 064 the integrator interface is 2.2.0 (the film's layout, filter and deep output; gotcha 61).

### The hiders' frame value (spec 063)

The hiders read 45 former `CRenderer` statics through `hiderFrameValue()` (`src/ri/hiders/hiderFrameValue.{h,cpp}`; 38 members) and `frameParams()` (7), never through `CRenderer::`. `HiderFrame_MovedNames` (`-L architecture`) fails on a `CRenderer::<name>` for any of the 45 names of `tests/architecture/hider_frame_moved_names.txt` in any file of `src/ri/hiders/`, comments included. See `DEVNOTES_DETAILS/HIDER_FRAME.md` and gotcha 58.

### The hider host and the film (spec 064)

The hiders ask the renderer core for their work, their bucket commits (and the `-P:N` send) and their primary-visible-ray flag through `IHiderHost` (`src/ri/hiders/hiderHost.h`, implemented by the core in `render/rendererHost.cpp`), and read the channel layout, the pixel filter and the deep shadow tile writer from `hiderFilm()`, an `OrTransportFilm` at integrator interface 2.2.0 (`src/ri/transport/film.h`). No hider names the 23 `CRenderer` names of `HiderHost_MovedNames` or includes `renderer.h`; DB-011 is Resolved. See `DEVNOTES_DETAILS/HIDER_HOST.md` and gotcha 61.

### Closure model, the BSDF table, closuremode and Bxdf (spec 035)
A **closure tree** (`src/libshader/closures/`, closure ABI 1.0.0, `closureAbi.h`) is arena-allocated plain data laid out like OSL's
(`OrClosureComponent` 16 bytes, `OrClosureMul` and `OrClosureAdd` 24; the block offset 16 is the compatibility figure): components with a
three-channel weight and a parameter block, added and multiplied. The registry (`closureRegistry.h`) holds eight built-ins named as OSL names them
(`diffuse`, `oren_nayar`, `microfacet`, `reflection`, `refraction`, `transparent`, `holdout`, `uniform_edf`); `ClosureTreeBuilder` makes nodes on the
batch's arena and refuses a bad weight or block once per frame; `closureFlatten` and the accessors read a tree. Tree weights are **not**
premultiplied by `Os`: the consumer applies `Oi = Os`. `OrBsdfTable` (`bsdf.hpp`, the math in `bsdfMath.cpp`/`bsdfComponents.cpp`, D19) evaluates,
samples and gives the density of a flattened tree, stateless and bit-identical on any thread.

`Option`/`Attribute "shade" "closuremode"` (`color` default, `both`, `closures`; the attribute wins) is a new token through the four layers.
`CShadingContext::shade()` keeps its code with an inline fast test (no attribute or scene mode and no governing Bxdf), `planSurfaceStep()`, the
surface block through `runSurfaceStep()` when the plan builds trees, and `deliverClosures()` before the batch's arena is released
(`closureStep.{h,cpp}`); `ClosureFrame` (per frame, next to `setSamplingConfig`) holds the scene mode and the once-per-frame keys. `IClosureConsumer`
gets the trees (valid only during `consume`; `closureTreeCopy()` keeps one), `IShaderBackend::emitsClosures`/`executeClosures` have default bodies
(no shipped shader is capable, FR-017). Under `closures` the **lighting gate** (`CShadingState::lightingSuppressed`) is read at four funnels only:
`iterateLights`, the three ambient sites through one check, `irradianceLookup`, and `gather()` (`gatherHeaderBegin` and `gatherSample`).

`Bxdf "name" ["handle"] <pl>` binds a built-in Bxdf (`diffuse`, `plastic`, `conductor`, `dielectric`: Bxdf interface 1.1.0, `bxdfAbi.h`,
`bxdfRegistry`, `builtinBxdfs.cpp`) in the attributes' bxdf slot (`CBxdfInstance`); the last-bound record says whether Surface or Bxdf governs.
It is invalid inside `ObjectBegin` (`VALID_BXDF_BLOCKS`) and takes no instance key. Interim rules (`closureInterim.cpp`, each owned by the spec
that replaces it, precedence IR-026, IR-017, IR-018): IR-017 a surface that cannot emit closures renders as colour; IR-018 `closures` with no
consumer; IR-026 a governing Bxdf with no consumer renders the substitute surface. Since spec 034 a float or colour parameter can be connected to a pattern node (`"reference float Kd" ["a:f"]`): interface 1.1.0 adds `connectable` and `buildPoint`, and `runBxdfStep` builds each point's tree from that point's values (gotcha 52). See `DEVNOTES_DETAILS/CLOSURES.md` and gotchas 49 and 52. Since spec 042 the interim rules are the `classic` cell rules (`Integrator "direct"` lights a Bxdf and never fires IR-017, IR-018 or IR-026; gotcha 56): the consumer returns `Ci` and `Oi` (`wantsOutput()`), the `emissive` Bxdf is the fifth built-in and `closureTreeHasTransparent` is a new accessor.

### Geometry interfaces and the lens (spec 031)
Geometry's dice and intersect take Geometry-owned interfaces that the hiders implement: `IDicer` (`geometry/dicer.h`: `drawObject`, `drawGrid`, `drawPoints`, `probe`, `inFrustum`, `rayContext()`) for dicing, `IRayContext` (`geometry/rayContext.h`: `threadIndex()`, the scratch arena, the varyings, `shade`/`displace`, `saveShadingState`/`restoreShadingState`) for intersection and tessellation, and `IObjectSink` (`geometry/objectSink.h`) for the objects `instantiate()` creates; a new Geometry file includes nothing from Hiders or Shading. The frame limits Geometry reads are a `CGeometryFrame` (`geometry/geometryFrame.h`: thread count, `maxGridSize`, `maxEyeSplits`, `flags`, `raytracingFlags`, projection, image plane, pixel size and origin, `clipMin`, and `lens`) that the core builds in `beginFrame()` **after the hiders' constructors have run** (its `raytracingFlags` copies a static those constructors set) and installs until `endFrame()`; with nothing installed it is all zero and `geometryFrame()` never returns null. See gotcha 39.

### Coordinate / matrix conventions
Column-major matrices, `element(row,col) = row + 4*col`. `from` = local→world,
`to` = world→local = `from^-1`. The REYES vertex buffer stores **sample
coordinates**, not pixel coordinates — `camera2samples()` uses `dSampledx`;
un-projecting uses `/ dSampledx`, not `* dxdPixel`.

## Testing

```bash
ctest --test-dir build -L visual --output-on-failure   # 87+ scene visual regression, 8x8 block-avg diff metric (thresholds 20-40/255)
ctest --test-dir build -L visual -E slow                # skip slow tests (motion-3-reyes, ~3 min)
ctest --test-dir build -L libshader                     # compiler unit tests, `ShaderMetadata_Shipped` (spec 033)
ctest --test-dir build -L common                        # libRIBCommon: sink, arena, vocabulary, state ownership
ctest --test-dir build -L shading_parity                # JIT/interpreter parity, renderer-services routing, the illumination hook
ctest --test-dir build -L texture_tile -j2              # texture system: cache, resolver, concurrency, sample-stream cursor (opt-in disk-cache scripts included)
ctest --test-dir build -L texture_only                  # Texturing-only program: links libRIBCommon alone and reproduces the starting tree's lookups
ctest --test-dir build -L state                         # Graphics State: handles and counts, last-bound record, pattern table, channel registry, light order, vocabulary
ctest --test-dir build -L gi_split                      # GI split (spec 032): loopback of the remote channels, the files, the keys, getCache's kind check
ctest --test-dir build -L gi_split_threads              # opt-in: photon keys at -t:1 against -t:4
ctest --test-dir build -L '^gi_determinism$' -j4         # spec 040: the photon store, the cache store, the accept rule, a miss's record, the batch clamp, the files (22 tests)
ctest --test-dir build -L '^gi_determinism_long$' -j2    # opt-in: the 30-run photon forms (3 tests)
ctest --test-dir build -L plugin_abi -j4                # plug-in ABIs (spec 037): headers, versions, display host and v1 adapter, shadeop module, procedures, install layouts, doc checks
ctest --test-dir build -L light_service -j4             # spec 041: the light kinds, the registry, the service, the classic adapter, the bound light, the emission, visibility, the keys, LightService_DocPaths{,_Mutation}
ctest --test-dir build -L '^direct$' -j4                # spec 042: the direct integrator (the matrix, D20, MIS, parity, emission, presence, holdout, the doc checks; 281 tests)
ctest --test-dir build -L '^direct_matrix$' -j4         # spec 042: the 16 base cells and the extension rows (fallback token, volumes, area lights, atmosphere, emissive, presence, holdout)
ctest --test-dir build -L '^direct_d20$' -j4            # spec 042: deferred lighting on reyes and zbuffer (the pin, the tree field, the corner rule, the sample-point scope, the bucket resolve)
ctest --test-dir build -L '^direct_mis$' -j4            # spec 042: the power heuristic, evalDirect, intersectEmitters, MIS agreement and the delta-lobe rows
ctest --test-dir build -L '^direct_parity$' -j4         # spec 042: the three camera hiders agree under Integrator "direct"
ctest --test-dir build -L '^direct-cost$' -j1           # opt-in (configure with -DOPENRENDER_042_COST_TESTS=ON): the cost figures of SC-010, never pass or fail on a number
ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4   # the everyday full run: everything except the opt-in determinism sweep and the 30-run forms
ctest --test-dir build -L '^determinism$' -j2           # default determinism set (173): harness, tie and derivative tests, one demanding scene per family
ctest --test-dir build -L '^determinism-sweep$' -j2     # opt-in full sweep (1091 entries, 915 + the 80 of spec 060, the 33 of spec 034, the 36 of spec 042, the 24 of spec 044 and the 3 glass-sphere `-slo` entries of GitHub #157; ~13 min on macOS and ~26 min on Linux at -j2): before each merge, and for the Linux validation
ctest --test-dir build -L networks -j4                  # spec 034: Pattern and reference parameters (Reference_*, Pattern_*, Network_Refusal_*, NetworkProbe_*, Network_Formats_*, Network_Lazy_*, Network_Isolation_*, NetworkBxdf_*, NetworkShutterSpace_*, Network_DocPaths; the 33 DeterminismSweep_network- and the 6 Parity_network- entries carry their own labels)
ctest --test-dir build -L volume                        # spec 056: volume shader segments (the VolumeProbe_ hand-computed pixel checks, VolumeDiffer_, Parity_volume-, Determinism_volume-)
ctest --test-dir build -L shadow060 -j4                # spec 060: the traced shadow() from every shader type, solar, parameters, deprecations, MakeShadow and same-name, the still frame (Shadow060_*, 421 tests; `-L shadow276` is the fix-276 half, 144)
ctest --test-dir build -L arealight -j4              # spec 057: area-light geometry (AreaSampling_*, the closed-form AreaLightProbe_*, AreaLight_ThreadIdentity*, soft-shadow Parity_/Visual_ scenes, AreaLight_QuadlightAgreement{,-slo}, AreaLight_PhotonSmoke, AreaLight_DocPaths; 200 tests, 80 of the sweep's entries carry a Determinism name too)
ctest --test-dir build -L closures                      # spec 035: the tree, the registry, the BSDF numerics, the modes, the Bxdf statement and Bxdfs, Closure_DocPaths (125 tests)
ctest --test-dir build -L closuremode                   # spec 035: closuremode as a statement and as state, the plan and the interim rules, the lighting gate, the area-light and photon cases, ClosureDet_* (59 tests)
ctest --test-dir build -L bxdf                          # spec 035: Bxdf_Layout/Registry/Tree_*, the statement tests, Closure_Interim_IR026_*, Closure_Bxdf_* (37 tests)
ctest --test-dir build -L cellshading -j4   # spec 054: the cell-shaded camera hits (CellSet_*, CellMap_*, CellTime_*, CellFoot_*, ReyesStrata_*, ZbufferTime0_Unchanged, ShadingTime_StaticDecision, AreaLightProbe_EmitterMotion-*-cells_*, Parity_*-cells, Cell_DocPaths)
ctest --test-dir build -L '^machine_interface$' -j4      # spec 067: --events (the stream, frames, progress, stats, diagnostics, the interleave), --capabilities, sloinfo --json, the exit-status table, SIGINT and SIGTERM, the schema mutations and MachineInterface_DocPaths (66 tests; the slowest 7.3 s)
ctest --test-dir build -L '^hider_host$' -j4             # spec 064: the hider host (HiderHost_Default/Lifetime/WorkEquivalence/CommitOrder/NetCommitSequence/RayFlags/Drives_*/NoCoreReach/NoCoreSymbols, HiderHost_DocPaths{,_Mutation}; 15 tests)
ctest --test-dir build -L '^hider_film$' -j4             # spec 064: the film description (HiderFilm_Default/Layout/Filter/IntegratorFrame/Deep_*, FilmAbi_C17; 8 tests); HiderHost_MovedNames and HiderHost_SlotWriters are in `-L architecture`
ctest --test-dir build -L camera_ray_type -j4       # spec 058: the origin classification (ShadingContract_OriginClassification), the camera ray type matrix (ShadingContract_CameraRayType_*, 6 settings), the closure cells coverage (ClosureMode_RayType_raytrace-cells) and the source scan (CameraRayType_SourceScan{,_Fixture}); 10 tests, 9 without the JIT
ctest --test-dir build -L rslcompile                    # spec 043: oshader's characterised output, the bytes of the 138 shaders, the API contract, concurrency, detection, metadata, the package consumer, Compiler_DocPaths
ctest --test-dir build -L '^rslcompile-package$'        # opt-in (configure with -DOPENRENDER_RSLCOMPILE_PACKAGE_TEST=ON): the consumer from a scratch second tree with the layout opposite to the build tree's
ctest --test-dir build -L rslshade                      # spec 052: libRSLShade (109 tests on macOS, 108 on Linux): the API, the engine parity (relative to the engine's own result), the host services, textures, lights, scenes, outputs, failures, sessions, lifetimes, handles, threads, the package and the documents (Shade_DocPaths)
ctest --test-dir build -L '^rslshade-package$'          # opt-in (configure with -DOPENRENDER_RSLSHADE_PACKAGE_TEST=ON): the package consumer from a scratch second tree with the layout opposite to the build tree's (Shade_PackageConsumerFHS)
ctest --test-dir build -L '^rsl2$' -j4                  # spec 044: RSL 2.0 layer 1 (the front end, the refusals, fixed and resizable arrays, structs, the formats, the probes by value on three hiders and both formats, the malformed corpus, the consumers, Rsl2_DocPaths{,_Mutation}; 1659 tests)
ctest --test-dir build -L link                          # spec 029: libRSLRuntime self-contained, the static consumer, no workaround text; `Link_RenameAliases`, `Link_InfoRuntimeNotCoLinked` (spec 033); `Link_ShadeCompileRuntime`, `Link_ShadeRendererCoLink`, `Link_ShadeInfoMutation` (spec 052)
ctest --test-dir build -L registry                      # spec 030: the hider and integrator registries (lookup, collisions, pair check and refusal, parameters, the frame abort paths, test-double hider)
ctest --test-dir build -L geometry_contract             # spec 031: Geometry's five contract programs (a dicer, a ray context, a host and a sink double; no hider, no Shading)
ctest --test-dir build -L camera                        # spec 028 and 031: the camera layer, the lens model, the signed circle of confusion, the lens ray
ctest --test-dir build -L hiders                        # spec 031: Hiders_ReyesBucketBoundCoversCoC
ctest --test-dir build -L shading_system                # spec 033: the ShadingSystem facade (precedence, cache, bind order, third backend, one-layer group, bind-time spaces, shipped metadata)
ctest --test-dir build -L shaderformat                  # spec 033: the shader-format precedence characterisation (rslo and slo trees, JIT-less record)
ctest --test-dir build-oiio -L imageio                  # spec 048 (OIIO-on tree): decode parity and differences, selection, bake parity and exclusions, display parity, single copy
ctest --test-dir build -L '^link-package$'              # opt-in (configure with -DOPENRENDER_LINK_PACKAGE_TEST=ON): an installed openRender package consumed statically (scratch configure, builds a second tree)
```

`-L imageio` registers different tests with OIIO off (`ImageIO_AbsentBuild`, `ImageIO_SelectWithoutOIIO`, `ImageIO_CiHasNoOiio`, `ImageIO_VcpkgManifest`) and on (the rest); the OIIO-on tree is a separate build directory (`build-oiio`) with its own vcpkg install directory.

**`-L` is a regular expression.** `-L determinism` also selects every `determinism-sweep` test (the whole sweep); anchor it
(`-L '^determinism$'`). The sweep tests carry no `visual` or `regression` label, so `-L visual` and `-L regression` skip them.

`-L direct` also selects `direct_matrix`, `direct_d20`, `direct_mis`, `direct_parity` and the opt-in `direct-cost`: use `-L '^direct$'`. Spec 042 adds 36 entries to the determinism sweep
(`DeterminismSweep_direct-<scene>-<hider>-<format>`, from `tests/direct/determinism-scenes.cmake`, which takes `add_determinism_sweep` and its variables from `tests/visual`): the sweep is 1064
entries, the default determinism set (`-L '^determinism$'`) 179, the everyday run (`-LE 'determinism-sweep|gi_determinism_long'`) 5869 tests on the branch tip of spec 044 (4030 when spec 042 was written).

The `plugin_abi` references (`tests/plugins/**/reference`) are captured once on the pre-change tree;
`cmake --build build --target plugin-abi-capture-baselines` writes a missing one and refuses to
overwrite an existing one unless configured with `-DOR037_RECAPTURE=ON`. `-DOPENRENDER_TSAN=ON`
(forces `OPENRENDER_ENABLE_JIT=OFF`) builds with ThreadSanitizer; run `-L plugin_abi` in that tree
(use a separate build directory).

**REYES shading vs. sampling trap:** `ShadingRate` controls micropolygon grid dicing; `PixelSamples` controls visibility sampling *only*. Cranking `PixelSamples` alone does not supersample shading on a REYES/stochastic render: a shading pattern aliases into the
coarse grid before pixel sampling ever sees it. Since spec 054 the same is true of the raytrace hider (its camera hits are cell-shaded on the same grids): the cure on every hider is a smaller `ShadingRate`. The raytrace hider is no longer the
shading ground truth for a pattern finer than the rate; `Option "shadingrate" "string camerahits" ["hits"]` restores the old per-hit shading (for one release) where per-hit supersampling is wanted.

## Dev workflow

**Every change reaches `master` through a pull request.** The process is `DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md`; the rules that bind a session:
- Work on a branch in a worktree under `../openrender-worktrees`: `fix/<N>-<slug>` for a bug, `NNN-name` for a spec, `ci/...` or
  `docs/...` otherwise. Several specs that land together go in one PR from an integration branch (`integrate-<a>-<b>`).
- The session commits in the maintainer's name, pushes the branch and opens the PR; a bug fix does so once the maintainer has
  approved its last checkpoint. The maintainer merges. No commit or PR text carries an attribution line.
- `master` takes a PR, merged with a merge commit, only when `master-gate` (`.github/workflows/gate-master.yml`: macOS and Linux,
  every test but `tests/ci/nightly-only.txt` and `tests/ci/skips.txt`, about 15 to 19 min) passes on the PR. The branch need not
  be up to date with master: a moved master starts no new gate run, and the gate runs again on master after every merge. A PR that
  conflicts with master merges master in and pushes, which runs the gate again. No approval is required and no one can bypass it
  or push to master. A flaky failure is never retried automatically.
- Issues close from the PR: its body lists every `Closes #N`, and the commit that resolves an issue carries it. Grep every
  message for fix, close or resolve next to an issue number before pushing.
- A fix or spec PR puts its detail in `NEWS.md` and the dev notes, never in `ChangeLog.md`: the plain-English, per-release
  `ChangeLog.md` is edited only by the documentation session (orender-docs-and-site), which the author tells about each merge or port. This holds on `master` and on the
  release lines from `release/1.5` on; on `release/1.4` and older the port PRs (orender-clearance) keep writing the line's `ChangeLog.md`.
  No version is published until its `ChangeLog.md` section is on the release line: no dry run or publish run starts without it.
- No test requires a release file to state anything (`ChangeLog.md`, `NEWS.md`, `README.md`, `INSTALL.md`, `AUTHORS.md`, `COPYING.md`, `LICENSE.md`,
  `DEVNOTES.md`: the documents CMake installs). A fact a test needs a document to state goes in `docs/constraints/<spec>.txt` (`key: value`
  lines, `docs/constraints/README.md`), which the test compares with the header, the contract or the tree; the release files are updated from
  it by hand and nothing checks that they agree. The one scan that reads them, `Docs_NoSiteDependency`, only forbids a link to the site. The
  `DEVNOTES_DETAILS/` guides keep their own `*_DocPaths` checks.
- A test CI cannot run goes in `tests/ci/skips.txt` with its platform and an open issue, through a PR like any change.
- Versions follow milestones (SemVer): the minor steps at a milestone and stays compatible within the major, a breaking
  change needs a new major. Each minor is a spec's merge: 1.0 spec 022 (domain separation), 1.1 spec 039 (sampling), 1.2 spec 030
  (hider and integrator tables, `classic`), 1.3 spec 054 (one shading rate), 1.4 spec 042 (`direct`); 1.5 comes with spec 047 (RSL 2.0),
  1.6 with 049 (OSL), 1.7 with 050 (`pathtrace`) and 1.8 with 051 (runtime plug-ins). A milestone spec's completion PR sets `project(openRender VERSION ...)` and resets the marker to `dev.0.0`; each version is a tag
  `vX.Y.Z` with its packages published, created only after the maintainer confirms its commit and name; the one exception is a patch `vX.Y.N` (`N >= 1`)
  of the newest line from `release/1.5` on, which `patch-release.yml` publishes every night, without the maintainer's confirmation, from a dry run it started itself (on `release/1.4` it rehearses only).
- `nightly.yml` publishes `vX.Y.Z-nightly.YYYYMMDD` (X.Y.Z from `CMakeLists.txt`) from master when the full suite passes and
  keeps the newest 14.
- The branch and tag rules are files in `.github/rulesets/`: `master`; `release/**`, PRs only through `release-gate` (the full
  suite); tags `v*` cannot be moved or deleted, nightly tags excepted. A rule takes effect only once a repository admin applies
  it with `scripts/ci/apply-rulesets.sh --apply` after its PR merges; `--check` compares the files with GitHub.

Larger features go through GitHub spec-kit (`speckit.*` skills): a spec
lives in `specs/NNN-feature-name/` alongside a matching git branch. Existing
feature branches: `001-hugo-docs-migration`, `002-wayland-display-driver`,
`003-update-shader-extension`, `004-macos-framebuffer-output`,
`005-imager-shader-support`, `006-scene-wireframe-viewer` (orender-wire),
`007-dof-disk-sampling`, `008-hider-parity-convergence`,
`009-nurbs-trim-curves`, `010-full-subdivision-support`,
`011-jit-opcode-parity` (LLVM JIT opcode-coverage parity sweep), ...,
`021-deferred-csg-evaluation` (deferred, on-demand CSG evaluation,
superseding spec 013's resolution), `030-hider-and-integrator-registry` (hider and integrator registries, the Transport domain).

`DEVNOTES.md` is the living status/status-table doc — check it first for
"what's done / in progress" and for planned future work. `DEVNOTES_DETAILS/*.md`
hold deep dives: `OSHADER_UPDATES.md`, `RIB_GUIDE.md`, `FRAMEBUFFER_GUIDE.md`,
`BINDINGS_GUIDE.md`, `GEOMETRY_STATEMENT.md`, `HIDER_PARITY.md`,
`RISPEC_GAPS.md`, `CXX20_MIGRATION.md`, `BUGS.md`, `VERIFICATION_LINUX_PREVIEW.md`,
`PATH-TRACING_HIDER.md` (PBR + OSL feasibility analysis, not started),
`DOMAIN_BOUNDARIES.md` (constitution Principle VIII violation registry — check
it before adding any cross-domain dependency).

**Architecture check (spec 022):** `ctest --test-dir build -L architecture` runs
`archcheck` (`tests/architecture/`) over a *complete* build: it fails on any
include or link edge outside Principle VIII's allowed-dependency table that
`tests/architecture/allowlist.txt` doesn't name against an Open registry entry,
and on stale allowlist lines. How to read it, classify a new file and retire a
fixed violation: the "Architecture check" section of
`DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`. The label also covers `Shading_CoreNoBackendNames`,
`Shading_JitMessagesThroughServices` and `Sloinfo_MetadataApiOnly` (spec 033), each with a
`_Fixture` run that must fail.

## Spec-kit agent rules

The per-stage spec-kit agents (`speckit-<stage>-agent`, defined in the
maintainer's `~/.claude/agents/`) are project-neutral and read this section
explicitly before running a stage. Keep openRender-specific agent rules here,
not in the agent definitions.

- Work only inside the spec's worktree under
  `/Volumes/Projects/Development/CLI/openrender-worktrees/`, never in the main
  checkout.
- Before designing, read this file, `DEVNOTES.md`, the relevant
  `DEVNOTES_DETAILS/*.md` and `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`; respect
  constitution Principle VIII and never add an include or link edge its
  allowed-dependency table forbids.
- Builds and tests: every build, test run and render sweep goes through
  `~/.claude/bin/cpujob <label> <command>`, which holds one machine-wide
  lock, runs the job under `nice -n 19` and kills it after `CPUJOB_TIMEOUT`
  seconds (default 2700, exit 124). Use
  `cpujob <label> cmake --build build --config Release -j4` and
  `cpujob <label> ctest --test-dir build -j4 --output-on-failure`; the
  determinism sweep and other long runs use `-j2`. `cpujob` refuses `-j8`,
  a bare `-j` or any count above 4. Never run a test binary directly: a
  hung one has no timeout.
- Implement and converge go one tasks.md phase at a time, and CI validates
  each phase. Before reporting a phase, run these locally on macOS:
  - the build;
  - the phase's own test labels, with red/green and mutation evidence;
  - `ctest --test-dir build -L architecture`.
  Do not run the everyday suite locally, and do not validate on Linux per
  phase.
- After each phase report, the coordinator commits the phase in the
  maintainer's name and pushes the spec branch. After the first implement
  phase it opens a draft PR against master, and every later phase goes onto
  that PR. CI then runs `master-gate` on macOS and Linux, about 15 to 19
  minutes: every test except those in `tests/ci/nightly-only.txt`, which run
  nightly. The next phase starts only when that run is green. Any failure is
  reworked on the branch first.
- Three things are left out of the gate. Run all three locally, on macOS and
  Linux, once at the end of converge, before the final commit:
  - the tests named in `tests/ci/nightly-only.txt`;
  - the determinism sweep (`-L '^determinism-sweep$' -j2`);
  - the byte oracle (`tools/oracle.py` at the repository root, shared by
    every spec).
  A new spec runs the shared `tools/oracle.py --spec specs/NNN-...` and keeps
  its records in its own `oracle/` directory; a spec that already carries a
  copy keeps it.
- `master` is protected. A PR merges only when `master-gate` passes on it;
  the branch need not be up to date with master. Merge master into the spec
  branch only when it conflicts, or when a change on master affects the spec.
- Run clang-format with the repo's `.clang-format` on an edited file only if
  it was clang-format clean before.
- Never write a task that depends on the merge (no post-merge steps, no
  merge-commit hashes). Registry entries move to Resolved with the spec number
  and the date. Issues close through `Closes #NN`: the final converge commit
  carries it, and so does the PR body, which lists every issue the spec
  closes, the spec's own included.

## Known gotchas (hard-won, not written elsewhere)

1. **`C_EPSILON`** (`common/algebra.h`) = `1e-6`. `normalFix()` has two
   *different* thresholds that must not be conflated: the outer threshold
   (detects a degenerate vertex) stays `< C_EPSILON²`; the inner threshold
   (accepts a neighbor candidate) must be `> 0`, **not** `>= C_EPSILON²` —
   the stricter inner check was rejecting valid tiny-magnitude neighbors and
   caused a dark-apex artifact on the teapot knob.
2. **`specular()` halfway-vector NaN:** when `V + L = (0,0,0)`
   (anti-parallel), `normalizev(halfway)` → NaN. IEEE 754 `NaN > 0` is
   `false`, so it silently vanishes instead of erroring. Guard with
   `dotvv(halfway,halfway) > 0` before normalizing.
3. **macOS JIT symbol dead-stripping:** `op_*`/`rsl_*` functions in
   `libRSLRuntime` are only called from JIT-generated code, so `ld`
   *could* dead-strip them (no static call graph reaches them) — but in
   practice every current `.slo` test resolves its symbols at JIT bind time
   via LLVM's `DynamicLibrarySearchGenerator::GetForCurrentProcess()` alone,
   with no observed failures. `CLLVMJitEngine::addProcessSymbol()` exists as
   an intended additional-retention mechanism but currently has zero
   callers; the `jitSymbolRetain.cpp` file once cited here as wiring it up
   via a `__attribute__((constructor))` does not exist in the repo
   (corrected 2026-08-21 — see `DEVNOTES_DETAILS/OSHADER_UPDATES.md`). If a
   newly-added `op_*` symbol ever fails to resolve at bind time, wire up
   `addProcessSymbol()` for real then, rather than assuming it's already
   wired.
   `op_dso_call` (spec 038, a `.slo` shader's call of a DSO operand) is one more JIT-only entry resolved the
   same way; it adds no flat-namespace import.
4. **LLVM LLJIT init:** requires `InitializeNativeTarget()` /
   `AsmPrinter`/`AsmParser` before `LLJITBuilder().create()` — failure is a
   silent `nullptr`, not a crash or exception.
4a. **Never call `BasicBlock::getTerminator()` to test whether a block is
   terminated.** Its contract changed in **LLVM 23**: through LLVM 22 it
   returned `nullptr` for an unterminated block, but 23 made it
   `assert(hasTerminator())` and then `return &InstList.back();`
   unconditionally. Under `NDEBUG` the assert is gone, so it hands back the
   last *non-terminator* instruction and the idiom
   `if (!bb->getTerminator()) B.CreateRetVoid();` silently reads as "already
   terminated" — `oshader --jit` then emitted functions with no `ret void` and
   every shader failed module verification (`Basic Block in function 'X' does
   not have terminator!`, exit 3, 0/69 compiled) while LLVM 18 stayed fine.
   LLVM 23's replacements `hasTerminator()` / `getTerminatorOrNull()` do
   **not** exist in LLVM 15 (`OPENRENDER_LLVM_MIN_VERSION`), so the portable
   test — and what LLVM 23's own `hasTerminator()` is built from — is
   `!bb->empty() && bb->back().isTerminator()`. It lives in one helper,
   `currentBlockHasTerminator()` in `llvmEmitter.cpp`; keep it the only place
   that answers this question. Building at `-O0`/Debug surfaces the class of
   bug instantly, because LLVM's own assertion fires; a Release build hides it
   completely (this is *our* `NDEBUG`, not the installed LLVM's).
5. **RSL return-type inference:** a function's return type is inferred from
   its *first* `return` statement. An early `return <uniform literal>`
   followed by a later `return <varying expr>` fails with "Can not assign
   varying to uniform". Use one terminal `return` with a conditionally
   reassigned local instead.
6. **Multi-threaded raster early-outs are dangerous:** the old
   `CStochastic::rasterBegin` `nullBucket` early-out assumed "no queued
   objects → skip `fb[][]` init" — false under multithreading, since another
   thread could inject into the active queue after the check, compositing
   stale fragment data from the previous bucket. Treat any similar early-out
   in the raster path with suspicion.
7. **Camera rotation motion blur:** linear (LERP) interpolation of vertex
   positions traces a chord, not the arc a rotating camera actually sweeps
   (29% shorter for a 90° turn). Fixed via SLERP-based quaternion
   interpolation (`slerpq()` in `common/mathSpec.h`), gated by
   `CRenderer::cameraHasRotation`.
8. **ArcballCamera avoids quaternion decomposition** of the view matrix on
   purpose — it fails for `det = -1` cameras (e.g. `examples/rib/teapot.rib`'s Y/Z-swap
   camera). Uses direct 4×4 matrix composition instead.
9. **Default RIB projection is ORTHOGRAPHIC** per RISpec when no
   `Projection` statement is given (not perspective) —
   `ribGeometryContext.h:151`.
10. **`illuminate(P, axis, angle)`'s 3-argument cone test takes any axis, but the axis must point
   from the light TOWARD the receivers.** (Corrected 2026-11-23: this gotcha used to say the axis had
   to be the global `N`.) Measured on master with a light lighting a plane below it, under `.rslo` and
   `.slo` alike: a uniform local `vector`, a varying local vector, a normal computed from corner cross
   products, and that normal written into `N` first all light the plane identically; only the same axis
   negated lights nothing (no compile or runtime error, `Cl` is never set), which is the cone test
   working as specified. `shaders/spotlight.sl`, `shadowspot.sl` and `uberlight.sl` have always passed
   a local axis. The 2026-09-19 port of `spherelight`/`quadlight` (writing the normal into `N`) almost
   certainly hit a reversed cross product, not an `N` restriction: check the cross-product order (the
   sign) of a computed axis before anything else. Not needed for a light bound by `AreaLightSource`
   (spec 057, gotcha 46): there `N` is the emitter's own normal.
11. **`illuminate()`'s own `L` sign convention is `N.normalize(L)` for a
   Lambertian-emitting light surface, not `-N.normalize(L)`.** A
   hand-derived formula that manually computed `L` in C++ and negated it
   (as the old hardcoded `CQuadLight::illuminate()` did) does not carry
   the same sign once ported to RSL's `illuminate()` block, since RSL sets
   up `L` itself. The wrong sign compiles and runs with no error — it just
   produces a negative (clamped-to-black) `Cl` for every point. Confirmed
   by direct render testing; `shadowarea.sl`/`rayarea.sl` already use the
   correct `N.normalize(L)` form. A bound area light (gotcha 46) uses the same
   form in the shipped `arealight.sl`.
12. **`random()`/`urandom()` under the LLVM JIT were broken, now fixed —
   generalized into a full builtin-function coverage sweep (spec
   017-jit-builtin-function-coverage, closed 2026-09-20).** The original
   symptom (found 2026-09-19 the first time a shipped shader —
   `spherelight`/`quadlight` — used `random()` in a per-sample loop: the
   interpreter rendered correctly, the JIT produced visibly wrong output
   with no error) turned out to be one instance of a general defect:
   `llvmEmitter.cpp`'s `emitFunction()` silently skipped *any* RSL
   builtin function absent from its `kHandledOpcodes[]` allowlist — zero
   IR emitted, no diagnostic. `random`/`urandom` (issue #1, fixed prior
   to spec 017) plus 43 more (issue #3 — 25 originally inventoried,
   including `visibility`/`transmission`/`trace`/`occlusion`/
   `indirectdiffuse`/`comp`, the ones that actually blocked
   `quadlight`/`spherelight`; 18 more found mid-implementation) hit this
   same gate. All 45 are now JIT-handled (`printf()`, discussed below,
   was already in `kHandledOpcodes[]` before this spec and is a separate
   case, not part of this count). The gate is hardened into a
   build-time error naming the mnemonic instead of a silent skip; the
   coverage guard
   (`LibShader_OpcodeCoverage`) covers the full `OPCODE_*`+`FUNCTION_*`
   mnemonic universe and is 100% green. **That green result proves every
   reachable mnemonic has a dispatch case — not that every case emits
   real IR.** `printf()` (GitHub #11) is a confirmed exception: covered
   by the guard, but its dispatch case is a no-op, predating this spec.
   Four residual issues came out of this work, filed not fixed (out of
   this spec's mandate) — most consequential first: **GitHub #8** (a
   JIT-wide correctness defect, not specific to any function:
   `collapseArgs`'s uniform fast path passes a null tags array whenever
   an instruction's destination and operands are all uniform, so an
   `if`-gated assignment to a uniform variable executes unconditionally
   under JIT regardless of the branch condition — this is silently wrong
   output in *any* JIT shader hitting that shape, not just the functions
   spec 017 touched), **#9** (`setcomp()`/`comp()` use inconsistent
   matrix-index formulas), **#10** (JIT `transform()`'s matrix-argument
   overload dispatches as the string-space overload), and **#11**
   (`printf()`, above). See `specs/017-jit-builtin-function-coverage/`
   for the full inventory and verification detail.
   A `.slo` `illuminance()` honours its category argument (GitHub #200) through `op_illuminance_begin_v3`, emitted only for the 4- and 6-operand forms; a `.slo` compiled
   before that from a category form still calls `_v2` and runs every light until it is recompiled. `rsl_run_lights` and `rsl_run_category_lights` are gone. Since spec 059 the interpreter's 6-operand `illuminance(category, P, axis, angle)` honours its category too (it used to run every light).
   `gather(category, ...)` reads its category in both backends (GitHub #202; RISpec 3.3 section 13): `""` and `"illuminance"` are the plain gather (every image unchanged), `"samplepattern"` makes the sample rays, records the `ray:` outputs and traces none (every active point takes the else block once per sample; the `surface:` outputs are left alone), and any other name warns once per shader (`CODE_BADTOKEN`, from `gatherHeaderBegin`) and gathers as `"illuminance"`. The JIT calls `op_gatherHeader_v3` (a trailing category string) only when the operand is not the literal `""` or `"illuminance"`, which keeps `op_gatherHeader_v2` and the bytes of every such `.slo`; a `.slo` compiled before #202 ignores the category until it is recompiled. No `.rslo`/`.slo` format, opcode or services step.
13. **CSG is spatial trimming through a generic region hook (spec 021).**
   Every leaf of a solid's operand carries a `CRegionPredicate`
   (`CObject::region`, `object.h`), inherited by mesh children through
   `setChildren()`. The analytic intersectors, the `CPatch::dice` region
   stage and `CTesselationPatch` all consult it; nothing is pre-baked at
   `RiSolidEnd`. The hook and the REYES coverage mask must keep **generic**
   names: `reyes.cpp` references them, and hiders may not name CSG types
   (constitution Principle VIII). Geometry's interface headers (`rayContext.h`, `dicer.h`, `objectSink.h`, `geometryFrame.h`) mention neither CSG nor Region (FR-019, grep-checked): the hook's generic names stay where
   `reyes.cpp` reads them, and `CRegionPredicate`, `regionCoverage` and `CCSGSolid`'s entry points keep their names.
14. **CSG classification bypasses ray filters and is orientation-independent.**
   Point membership is crossing parity along fixed directions (with a
   fallback and a majority vote), counted by each surface's own
   `countCrossings()`, never through `trace()`'s visibility/ray filters.
   `CCSGResolvedOperand::buildIndex()` builds a per-operand bound hierarchy:
   a linear scan over a mesh operand's thousands of surfaces made
   `blobby-csg-difference` REYES ~35x slower than master and timed out its
   parity test. Free-form (NURBS/subdivision/bicubic) crossings live in
   `geometry/surfaceCrossings.cpp`, compiled into both `libRIBRender` and `libRIBVector`: the dispatch and stub pair is gone (spec 031).
15. **Trims drop straddling patches; CSG must keep them.** The trim stage in
   `CPatch::dice` discards patches still straddling a trim at
   `maxEyeSplits`. The CSG region stage instead dices MIXED patches at a
   seam shading rate (`kRegionSeamShadingRate = 0.25`), splits up to
   `kRegionMaxSplitDepth = 24`, and at the cap keeps the patch at halved
   divisions; dropping it would open cracks along the seam.
16. **The REYES coverage mask comes from undisplaced P.** The P-only grid's
   P is already displaced and in sample space, so `shadeGrid` fills
   `CRasterGrid::coverage` through the generic `CObject::regionCoverage()`
   hook **before** `displace()`. A quad is absent only when none of its
   corners is accepted, and absent quads get the sentinel bound
   `{INT_MAX, INT_MIN, INT_MAX, INT_MIN}` in `bounds[]` *and*
   `quadStratumBounds` (the motion path culls by the latter alone).
17. **Geometry never calls the renderer core: use `CGeometryHost`.**
   `instantiate()` hands its output to `addObject()`, which the renderer
   core owns, so a solid captures its per-instance leaves and procedural expansions through the Geometry-owned `CGeometryHost` (`geometry/geometryHost.h`: `capture()`, `expand` for a delayed object or instance,
   `findCoordinateSystem`, `locateTextureFile` for a file a primitive reads, `releaseAtFrameEnd()`/`frameEnded()`), implemented and registered by `CRendererContext`, and reports the objects it creates to an `IObjectSink` (`geometry/objectSink.h`, which the core
   implements). Never reach `CRenderer`/`CRendererContext` from Geometry (Principle VIII): DB-004 is Resolved (GitHub #27, the last use was `blobbyRepeller.cpp`'s depth-file lookup, now `geometryLocateTextureFile()`, which
   takes the name as written when no host is installed), and `Geometry_NoHiderShadingNames` has no exception left. The instance state holds a reference to every captured object until `endFrameResources()` runs in `CRenderer::endFrame()` before `root->destroy()`: REYES consumes objects by refcount,
   while raytracing frees the hierarchy regardless of it.
18. **Captured CSG leaves carry absolute transforms.** A leaf recorded inside
   a solid block holds the full current transform, so the definition
   rebases every leaf into the outer frame snapshotted at the outermost
   `SolidBegin` (`CCSGDefinition::finalize`); applying the solid's own
   transform on top without rebasing would place it twice. `SolidBegin` does
   not scope the transform: use `TransformBegin`/`End` around a leaf's
   own offset.
19. **Geometry is one library for the renderer and for `libRIBVector` (spec 031).** The Geometry bodies that used to live in `render/geometryDispatch.cpp` (`CSurface::regionCoverage`,
   `CCSGSolid::dice`, the `CSurface`/`CObject` virtuals) are in `src/ri/geometry` and compiled by both libraries; `geometryDispatch.cpp` and its stub no longer exist, and neither does any other
   `vector/*Stub.cpp` (spec 032 deleted the irradiance one). A Geometry file includes no Hiders or Shading header and names no `CReyes`/`CShadingContext`: `Geometry_NoHiderShadingNames` scans the directory,
   comments included, and `Geometry_RibVectorNoStubs` checks `libRIBVector`'s undefined symbols (no exemption).
20. **The RIB lexer must be reset with `riblex_destroy()`.** `parserCleanup()`
   (`parse/rib.y`, run by every `RiEnd`) used to set `yy_init = 1`, which
   flex 2.6 reads as "already initialized": the first RIB parse of any
   later `RiBegin`/`RiEnd` session in the same process wrote through a NULL
   lexer buffer and segfaulted. orender runs one session per process and
   never hit it; in-process tests do (`RibParse_SessionsReadArchives`).
   The lexer has no default rule (`%option nodefault`, GitHub #373): a character no rule matches is `RIB_UNKNOWN_CHARACTER`, a bad token the parser reports through `riberror` (an error on stderr), never flex's `ECHO` to stdout.
   `\r` is white space, so a CRLF file still reads. A new rule set must keep a catch-all or flex refuses it (`RibLexer_NoEchoToStdout`).

21. **`gen_scenes.py` copies headers between CSG scenes.**
   `specs/021-deferred-csg-evaluation/tools/gen_scenes.py` derives
   `csg-nurbs-sheet-{expected,instanced}-raytrace.rib` from
   `csg-nurbs-sphere-union-raytrace.rib`'s body, header comment included.
   Check those two diffs after any regeneration.
22. **`libRIBCommon` is the only definer of process-wide state (spec 023).**
   Diagnostics, `globalArena`, `stats`, the RI tokens and the other
   infrastructure live in `src/common`, built as a **shared** `libRIBCommon`
   plus a static archive. Every library and program in one process must bind
   them from the same shared copy: `ribRender_static` therefore links the
   shared `openrendercommon`, never `openrendercommon_static`, because
   `libRSLRuntime` is shared-only and binds to the shared library; a
   second copy would hold a second arena and diagnostic sink
   (`Common_StateOwnership` checks for this). The RI libraries re-export
   `libRIBCommon` on macOS (`openrender_reexport_common()` in
   `src/ri/CMakeLists.txt`), so programs linked when the tokens still lived
   in `libRIBRender` keep resolving them. `ri.h` still declares every
   `RI_*` token although `src/common/riVocabulary.h` declares them too: the
   public header stays byte-identical, and
   `Common_VocabularyConsistency` fails if the two lists and
   `riTokens.cpp` drift apart. Add a token in all three.
23. **Shading reaches the renderer only through its services (spec 024).**
   `CRendererServices` (owned by Shading, implemented by
   `CRendererServicesImpl` in the renderer core) is registered with
   `CShadingContext::setDefaultServices()` in `CRenderer::beginRenderer()`
   and deregistered last in `endRenderer()`: at `RiBegin`/`RiEnd`, never per
   frame. Imager and default shaders load before the first `beginFrame()`,
   so a per-frame registration would leave their lookups with no services.
   A substitute installed after `RiBegin` therefore survives
   `RiWorldBegin`. The shading library's DSO, filter, step-filter,
   global-ID and variable lookups go through `libshader::lookup*`
   (`serviceLookup.h`); never call `CRenderer::` or include `renderer.h`
   from `src/libshader` (`ctest -L architecture` fails on it). With no
   services installed each lookup returns not-found and warns once per kind,
   and `parseCategories()` skips a category it could not resolve instead of
   storing ID 0. The illumination hook is one query,
   `rendererIlluminationHook()`, evaluated at every illuminate/solar begin
   and end by both the interpreter macros and the JIT `jit*Begin`/`End`
   functions; with it on, they only call the context's `IIlluminationHook`
   (`illuminationHook.h`), which the photon hider installs on the context it
   owns; with none installed the calls are no-ops. They touch no
   tags, counts or `L`. The photon hider never sets `costheta`, so no code
   reached from the hook path may read it. `solar()` with no arguments is
   the label-only `solar` instruction and emits `op_solar0_begin`; the
   emitter fails on `illuminate`/`solar` operands it cannot resolve rather
   than skipping them. The bind-time init of a shader's parameter defaults (a
   named-space default such as `point "shader" (1,2,3)`) is Shading's too
   (`libshader::bindCoordinateSystem`, `rsloInit.cpp`/`sloBackend.cpp`) and asks
   `getMatrix{..., phase = Bind}`; an unknown space is the identity with no
   diagnostic (GitHub #134).
24. **Graphics State holds handles, not other domains' objects (spec 025).**
   `CAttributes`/`COptions` store `ShaderGroupRef`/`MapRef` and resolve them
   only through the resolving domain's inline `static_cast` accessors
   (`shaderInstanceOf`, `lightInstanceOf` in `libshader/shading/shaderRefs.h`;
   `photonMapOf` in `libshader/shading/photonMapAccess.h`, which returns a `CPhotonMapRefTarget *`: Core's `CPhotonMap` derives from it). `src/ri/state` never includes `shader.h`,
   `render/photonMap.h`, `dsply.h` or `blobbyField.h` (`ctest -L architecture` fails
   on it); its display-parameter and blobby-order values are
   `stateVocabulary.h`'s, kept equal to the plug-in ABI by
   `State_VocabularyConsistency`. The five slots are private: every bind goes
   through `bind*()`, which recomputes `usedParameters`; `RiWorldBegin` uses
   `setDefaultSurface()`, which leaves the Surface/Bxdf record alone (FR-024,
   or `classic` output would change). `usedParameters` and `findParameter`
   are computed in Shading (`shaderParameters.cpp`) behind
   `shaderParameterHooks.h`, installed in `rendererShadingServicesInit()` and
   **never** from `rendererDeclarations.cpp` (ribVector compiles that file and
   does not link libRSLRuntime); with no hook installed `usedParameters`
   is 0 and `findParameter` is `nullptr`, so a State-only test that binds
   doubles must run with no `RiBegin` session open. The AOV/channel registry
   is a Graphics State `CChannelRegistry`; Texturing reaches it through
   `CTexture3dChannelSource` (`texture3dChannels.*`, spec 037), and
   `CRenderer::retrieveDisplayChannel` no longer exists. `CAttributes`
   copies and `restore()` now keep the active lights in RIB order; they used
   to reverse them on every push. `lightInstanceOf()` returns the base
   `CShaderInstance *` (no downcast: `createCategories`, the flags, `prepare()`,
   `illuminate()` and `requiredParameters()` are on the base, whichever backend
   made the light).

   Since spec 034 the pattern table (`CAttributes::patterns`, `state/patternTable.h`) holds nodes as `ShaderGroupRef` too: a plain `CShaderInstance`, or a `CShaderGroup` for a node
   that has references; `patternNodeOf()` (`shaderRefs.h`) is the checked cast (a `dynamic_cast`: `nullptr` for a `CBxdfInstance` or a State double). Spec 025's note that the hooks
   `static_cast` every slot target to `CShaderInstance` holds: a group is one. `CShaderGroup::parameters` aliases its terminal's, so `findShaderParameter` reaches the terminal only.
25. **The texture system is per frame, and its load lock is the core's
   `shaderMutex` (spec 027).** `CRenderer::textureSystem` exists from
   `beginFrame()` to `endFrame()`; `textureSystem()` of the services is `nullptr`
   between frames, and with none installed a lookup returns the `fill` value and
   warns once per builtin. The core passes `&CRenderer::shaderMutex` as the system's
   `loadMutex`. It is a plain, non-recursive mutex, so **nothing that holds it may
   call `handle()`**: the services getters that hold it (`getCache`, `getTexture3d`,
   `getPhotonMap`) never reach a texture handle, a new caller that does is a
   self-deadlock, and a debug build asserts a re-entry of `handle()`. A consumer
   outside a renderer must call `globalArena.init()` first (`RiBegin` does it):
   synthesizing an unbaked PNG/EXR/RGBE source decodes into it, behind a
   process-wide function-local mutex in `texture.cpp`. `environment()` and `shadow()`
   trace **by name** (`environment()`: `"raytrace"` or `"reflection"`; `shadow()`: `"raytrace"`, and the deprecated `"shadow"`, which warns once per shader, spec 060),
   never because a handle is missing. Since spec 060 (GitHub #104) the system keeps **one name family per kind**: `handle(name, Texture)` searches and inserts the texture family,
   `handle(name, Environment)` the environment family (environments, shadow and deep shadow maps), so one file name used by `texture()` and by `shadow()` holds one object of each kind in either order;
   a name that cannot give the kind asked for is the existing `Failed open ...` error with a substitute of that kind, and `Info` answers a real object of either family (environments first), else loads an
   environment, then a texture, into the family of what it loaded (a substitute left by a failed lookup is its answer only when nothing loads). `MakeShadow` reads the tiled TIFF the `"shadow"` display's in-place bake
   leaves under the display's name (`CTiffImageInput::readImage` reads tiles), takes a TIFF by its header for a suffix `sourceFormat()` does not know (a `.z` depth file; a known suffix is never second-guessed), and the
   `texmake.cpp` bakes write nothing for a failed `readImage` (`readSourceImage()`: one `Failed to read the source image` error). Under the JIT, `texture()`, `environment()` and
   `shadow()` bind their optional parameter lists with
   `jitParameterList<CTextureLookup/CEnvironmentLookup>` and build their footprint
   with the helpers the interpreter's macros call (`libshader::textureCorners`,
   `environmentCorners`); the entry points are `op_*_v3`, so a `.slo` compiled before
   spec 027 must be rebuilt. A shader's own parameter or local now shadows an RSL
   global of the same name in the JIT's variable table (it used to lose to the
   global). `specular()`'s per-point term is one function shared by the interpreter
   (`SPECULAREXPR`) and the JIT (`callSpecular`), `libshader::specularAccumulate` in
   `libshader/shading/specularTerm.h` (GitHub #111). `.slo` and `.rslo` renders of it
   are therefore bit-identical: the same precision, the same guard on the halfway
   vector, and roughness read per point (`op_specular_batch` takes the operand
   strides). A light's `__nonspecular` scales the highlight linearly,
   `(1 - ns) * pow(N.H, 10/roughness)`, as it does in `phong()`. Before #111 the
   interpreter applied it inside the power, so a fractional value all but removed
   the highlight.
   `phong()` shares its term the same way (GitHub #113): `libshader::phongReflect` and `phongAccumulate` in `specularTerm.h`, called by the interpreter's
   `PHONGEXPR` and by `callPhong`, and the JIT's `op_phong_batch_v2` takes the operand strides, so a varying `size` is read per point. A `.slo` compiled before #113
   still calls `op_phong_batch`, which reads `size[0]`, until it is recompiled.
   Nothing under `src/ri/texture` names the shading context, the renderer core or the data viewer since spec 032
   (`CTexture3d` has `lookupPointBased` with a `CPointBasedLookup`, and the viewers are adapters the data viewer owns:
   `pointCloudView`, `brickMapView`, `irradianceCacheView`, `photonMapView`). `CTexture3d`'s old six-argument
   `lookup(..., CShadingContext *)` and `CPointHierarchy::Options` are gone: Shading hands the hierarchy the solid-angle limit
   per lookup. `ShadingSystem`'s shader cache has its own `std::mutex` (held across find, load and insert, never across a
   backend's `initialise()` or a services call); it is never `shaderMutex`, so the texture rule above does not constrain it.

26. **`FrameParams` is installed for exactly one frame, and every motion site
   keeps its own expression (spec 028).** The renderer core builds the
   immutable `FrameParams` (`state/frameParams.h`) in `beginFrame()`
   (`beginFrameParams()`, `render/rendererFrame.cpp`, after the sampling
   configuration and before any hider context exists) and uninstalls it in
   `endFrame()` (`endFrameParams()`) once the last render thread is gone.
   Everything else reads it through `frameParams()` (lock-free; with nothing
   installed it returns a default value), and the raytracer takes its camera
   rays from `frameCamera()`, an `ICamera` (`CFrameCamera`,
   `state/camera.{h,cpp}`), never from `CRenderer::imagePlane`/`aperture`/...
   A field is a copy of the core static of the same meaning and is never
   recomputed (spec 031 added `dSampledx` and `dSampledy`, the samples per screen unit that
   the lens scatter and its bounds use, and removed the `cocFactor*` copies: the lens values are the `aperture`, `focaldistance`, `invFocaldistance`, `focallength` and `fstop` fields, read through `openrender::LensModel::fromFrame`): the shutter scale is the stored `invShutterTime`, read through
   `motion::shutterRate()`/`toShutterRate()`. Geometry evaluates every
   intersection-time shutter lerp through the header-only
   `geometry/motion.h`, but **each site keeps its own precision and
   expression shape**: `atTimeD` (double, rounded to float), `atTimeF`
   (float; subdivision), `atTimeV`, or `atTime<double>` for double keys (the
   NURBS patches, the fused polygon forms). `CBSplinePatchGrid`'s
   mixed-precision lerp has no entry point and stays in place in
   `bsplinePatchgrid.cpp`. Another grouping or width changes the last bit,
   and Clang and GCC contract a multiply-add differently (FMA), so the
   byte-identical images depend on the shapes; `Motion_Replay_*` (12,943
   recorded calls, `tests/unit/motion/replay/{macos,linux}.txt`) is the
   guard, and a red replay means a site's expression moved, never a reason
   for a tolerance. The camera-motion synthesis for an object stays in the
   core, in `CRendererContext::addObject` (Reyes shares it, spec 031), and an
   object with its own transform motion still gets no camera motion blur
   (GitHub #106, preserved with #107, #108 and #110). Reyes rotates the camera through
   `motion::cameraRotationAt` since spec 031 (the one function the raytrace side uses; `Motion_CameraSlerpEquivalence` pins it); Reyes's motion bounds are untouched, and DB-009 is Resolved.
   Reyes and the stochastic rasterizer read the frame (`frameParams()`, once per function or grid, never per sample) instead of `CRenderer::aperture`, `cameraHasRotation`, `relRotQ`, `relTrans`, `dSampledx/y` and the lens statics.

27. **Plug-in modules are `dlopen`ed images; test and write them accordingly (spec 037).**
   A loaded image runs its destructors at process exit, so a test that checks "unloaded after
   `finish`" asserts the order of log lines, not that a destructor ran at that moment. The test
   fixtures are plain C with no thread-local storage (a TLS block would change what an unload
   releases). The v1 adapter's `thread_local` display binding is scoped to one `displayStart` call
   and is not a "current display": nothing in the host reads a global one (there is none), and a
   lookup outside `displayStart` answers `NULL` and logs once. The shadeop scan order is
   lexicographic by module file name within a directory, in search-path order across directories,
   and the renderer and `oshader` share the one scan; `osEnumerate` order is never relied on. A
   DynamicLoad generator's module is held by a frame reference released after `root->destroy()`.
   `checkPluginVersion` is the only version check: a new family adds an `SPluginFamily`, never a
   second check.

28. **Shading's boundary is one versioned interface; the tracer is the hider that owns the context (specs 026, 029).**
   `CRendererServices` is version 2.9.0 (`kRendererServicesVersion`, `rendererServices.h`, with
   `serviceTypes.h`, `tracer.h` and `shaderGlobals.h`; `getPhotonMap` returns `IPhotonLookup *`; `getCache` answers only irradiance caches
   (Core's `getCache` answers `nullptr` for a name registered as another 3D kind, #104), and Shading converts the answer with `irradianceStoreOf()`; the headers document
   every member, so read them before writing an implementer or a double). The attribute, option and renderer-info
   builtins ask `getAttribute`, the message-passing builtins (`surface()` ... `lightsource()`) ask
   `getMessage` and every coordinate-system lookup asks `getMatrix`; the 26 option getters and the
   two coordinate-system lookups are gone. One request is made per call, with `name[0]`, before the
   per-lane copy. The shaded object and the executing shaders reach an implementer only as opaque
   `ObjectHandle`/`ShaderHandle` made by `CShadingContext::objectHandle()`/`shaderHandle()`; a null
   object (the imager) answers not found and is never dereferenced. A stored value that cannot be
   copied into the shader's destination (`TypeMismatch`) is refused: the destination is left
   untouched, the builtin returns 0 and warns once. The five object sources test whether the copy is safe;
   `lightsource()` applies RISpec 3.2 section 15.8's rule exactly (the parameter has the destination's type:
   one float, three floats, sixteen floats or a string) in both backends (GitHub #115). Both read the light the
   illuminance loop is on (`currentLight`), take a mutable parameter from that light's saved state, return 1 or 0
   per point, leave the destination unchanged on 0 and refuse a varying parameter into a uniform destination;
   the JIT does it in `op_lightsource_param` (`jitLightsourceParameter`), and a `.slo` compiled before #115 still
   calls `op_lightsource_f` (the last light that ran, float only) until it is recompiled. The trace calls go through `ITracer` (`tracer.h`), answered by
   the hider that owns the context: each `CHider` installs itself with `setTracer()`, and
   `libshader::traceRay`/`traceBundle` (`traceCalls.h`) ask the context's tracer first and the
   services' `tracer()` only for a context with no owner (the contract doubles); the renderer's
   services answer `nullptr`. With neither, they warn once and treat the rays as misses. There is no
   per-frame slot and no adapter any more (spec 029). The depth rule lives in the context's
   `enterRayLevel()`/`leaveRayLevel()`; the hider passes `CRenderer::maxRayDepth`. `libRSLRuntime`
   is self-contained: it links with undefined symbols as an error (`--no-undefined` on Linux, ld64's
   default on macOS) and has no flat-namespace import, so there is no load stub and no `-force_load`
   in the package; a new undefined reference fails its link. `shade()` consumes `ShaderGlobals`, with
   its ray type and hit mode taken from the situation table `classifyShading()`, since spec 029
   (gotcha 35). The `.slo` loader lives in Shading (`sloLoader.{h,cpp}`); the loaders are `IShaderBackend`s
   (`rsloBackend.cpp`, `sloBackend.cpp`); `CShadingContext::execute(CShaderInstance *, float **)` dispatches to the
   instance's backend and `interpret()` is the `.rslo` bytecode loop. A primitive hit mode
   returns from `shade()` before the point-key and displaced-point test observers fire, so a
   scene with only primitive hits reports nothing. A change to the interface steps
   `kRendererServicesVersion` and adds a history entry (MAJOR: breaking; MINOR: a non-breaking
   addition; PATCH: a bug fix only), but MAJOR stays at 2 until spec 055: nothing versioned has been
   distributed, so 2.x is unstable and a MINOR step may break, saying so in its entry. Every
   implementer `static_assert`s MAJOR 2.
   `getDSO` also serves the `.slo` loader since spec 038 (`sloLoader.cpp` binds the DSO operands of a JIT module
   with `libshader::lookupDSO`, on every load); that was a wording change of the member, so
   `kRendererServicesVersion` stayed 2.0.0 at spec 038, is 2.1.0 since spec 029 and 2.2.0 since spec 032 (a MINOR step that is breaking within 2.x: `getCache` answers `nullptr` on a kind mismatch; otherwise additions: `photonMapAccess.h`, `irradianceSampler.h`, `irradianceCalls.h`, `boundDraws()`). It is 2.3.0 since spec 031 (a MINOR step that is breaking within 2.x: `CShadingContext`'s Geometry-facing
   `shade(CSurface *, ...)`, `displace()`, `displaceEstimate()` and `setProducer()` and `IShadingProducer` are removed, and `EShadingDim` moved to `common/shadingDim.h`), and 2.4.0 since spec 033 (a MINOR step,
   additive with defaults: `MatrixRequest::phase` (`EMatrixPhase::Bind` for a shader's bind-time init), `MessageRequest::destBytes`
   (non-zero: the renderer answers `TypeMismatch` before writing when the stored value needs more bytes, any source; the JIT's
   `op_lightsource_f`, kept for a `.slo` compiled before #115, asks with 64), `getShaderName` (`shadername(type)` asks it; no services or an `Unavailable` answer: `""` plus one
   warning). No double or implementer changes to compile.) It is 2.5.0 since spec 040 (a MINOR step that is breaking within 2.x: `IPhotonStore`'s
   `resetPhotons`, `balancePhotons`, `isModifying`, `setModifying` and `storePhoton` are replaced by `storePhotonForFrame` and `writePhotons`;
   `CIrradianceStore::lookupCached` takes an accept function and a batch view in place of a draw callback, `insertRecord` is replaced by
   `addPending` and `clampAgainstFixed`). It is 2.6.0 since spec 057 (a MINOR step, non-breaking for implementers and doubles: `ITracer::occluded(context, ray, excludeLight)` with a default body, and `areaLightSampler.h`: `AreaLightMode`, `AreaLightInfo`, `IAreaLightSampler`, installed on a context with `CShadingContext::setAreaLightSampler()`; a context with no sampler runs every light as a classic light). It is 2.6.1 since GitHub #115 (a PATCH step, no member changed: the Light source of `getMessage` applies RISpec's exact same-type rule and can answer `TypeMismatch`; both backends ask with `wantVariable` true and the call's expected type). It is 2.7.0 since GitHub #278 (a MINOR step, additive: `MatrixAnswer::from1`/`to1`, the shutter-close key of a space that moves, null when it does not, and a trailing `MatrixRequest::scratch` for a key the renderer synthesizes under camera motion; key 0 is answered as before and a bind-time request gets no key 1; Shading blends the two keys at each point's shutter fraction, `key0 * (1 - t) + key1 * t`, with the inverse for `to`, through `CSpaceCursor` in `spaceCursor.h`, saved before `complete()` range-corrects `time`). It is 2.8.0 since GitHub #285 (a MINOR step, additive: a Bind-phase `getMatrix` request also answers the shutter-close key (`from1`/`to1`, the synthesized one in `scratch`) for "shader", "current", "world" and named systems, not for "object" or "light"; `libshader::BindTimeScope` makes `bindCoordinateSystem` blend the keys at a time; the bind-time init marks an instance whose lookups answered a key 1 (`CProgrammableShaderInstance::movingDefaults`) and `shade()` and `iterateLights` call `refreshMovingDefaults()` after `complete()`, which runs the init again through `IShaderBackend::initialiseAt` per distinct shutter fraction into thread-private scratch). It is 2.9.0 since spec 058 (GitHub #267; a MINOR step that is breaking within 2.x, no member, field or enumerator changed: `ShaderGlobals::rayType` is `Camera` for every batch shaded because the camera sees it, in every camera hider and on every path (a REYES or z-buffer grid or point set, a raytrace cell, a raytrace per-hit camera hit), where it used to be `None` for the rasterised grids, points and cells; `None` now means "no ray" only, so a consumer that tested `None` for a grid batch tests `Camera`, and `rayType == None || rayType == Camera` becomes `rayType == Camera`; `RayType::None` keeps the value 0 and the layout is unchanged). Spec 060 changes no member of the interface and steps no version. It is 2.10.0 since spec 042 (a MINOR step, additive with a default body: `IAreaLightSampler::intersectEmitters`, the nearest point of a bound light's emitter tables along a ray, for the direct integrator's MIS; no implementer or double changes to compile). It is 2.10.1 since GitHub #504 (a PATCH step, no member changed: `MessageRequest::destBytes`, when non-zero, is the destination's exact size and the five object sources refuse a stored value of any other size, and `queryServiceAttribute` does the same for `attribute()`, `option()` and `rendererinfo()`; a smaller value used to be copied in part with a return of 1; "matches" is `lightsource()`'s class and count, type tags are not compared, so a stored float[3] still matches a color). It is 2.10.2 since GitHub #505 (a PATCH step, no member changed: a numeric destination of more than one item of its kind, a `float[3]`, a `color[2]` or a `matrix[2]`, is asked with `expected` Float and its exact `destBytes`, and a stored value matches when it has the same class and the same total count, tags ignored, so a `float[3]` and a `color` match each way and a `float[6]` and a `color[2]` too; the interpreter's copy macros and the JIT's `jitParameterFinish` copy the whole destination; a uniform array destination is stepped by its own step, 0, in a varying loop; for the Light source a non-zero `destBytes` is an array destination whose exact size and class decide, a scalar `lightsource()` states 0 and keeps the exact type rule of #115, `op_lightsource_param_v2` is emitted only for an array destination, and `op_lightsource_f` asks with 0).
29. **The active RI context is installed explicitly (spec 038).** `CRiInterface`'s constructor assigns nothing:
   not `renderMan`, not the diagnostic sink. `riInstallContext(ctx)` makes it the active one (and attaches the
   diagnostics), `riUninstallContext(ctx)` / the destructor of an installed context hands both back to the
   previous context, `riPreviousContext(ctx)` answers which one that is, and archive nesting uses it
   (`savedRenderMan` is gone). Installing an installed context is a `CODE_BUG` report. Nothing outside
   `src/ri/parse/` may assign `renderMan` (`SceneInterface_ActiveContextAssignments` scans `src/` and `tests/`).
   Reports raised while `CRendererContext` constructs happen before the install, so they reach the sink
   installed before `RiBegin` and never set `RiLastError` (an accepted behaviour change, NEWS).
30. **Declarations are Graphics State's, reference counted (spec 038).** `CDeclarations` holds the declared
   set and the global numbering; `CRenderer::retrieveVariable`/`declareVariable` and `initDeclarations()`
   are forwarders in the renderer core, and `notifyGlobalVariable` (the per-thread shading contexts' update) is
   the one thing the table still asks of the core, installed as an observer by `initDeclarations()`. A program
   without a renderer holds a `CRiStandardSession`: the standard declarations and a file search that finds a
   path as written or through the search path, with no network and no temporary directory. Never call
   `CRenderer::initDeclarations()` from the Scene Interface, the preview or the data viewer.
31. **Named back-ends register themselves (spec 038).** `RiRegisterBackEnd(key, factory)` is called by a static
   initializer in the back-end's own translation unit; `RiBeginBackEnd(key, arg)` starts a light session
   (`CRiStandardSession`, `RiInit`, the factory, `riInstallContext`; no `.orenderrc`, no network, no
   `RiTini`) and `RiEndBackEnd` ends it. An unknown key reports "Back-end ... is not available in this build" and
   returns `nullptr`. In a static archive the linker keeps the registering object only if something references it:
   `libribpreview` forces `ribpreview_load` into every link (`target_link_options(... -u ...)`), so keep the
   registrar in the translation unit that defines the entry point a consumer calls. The render back-end is the same
   case (spec 029, P-Q17): `rendererContext.cpp.o` registers the default context factory and nothing in a
   program that calls only `Ri*()` names it (`ri.cpp` may not), so `ribRender_static` carries an INTERFACE
   `LINKER:-u,ribrender_context_anchor` option (`src/ri/CMakeLists.txt`; the anchor is a C-linkage function in
   `rendererContext.cpp`). Without it a plain static link stopped registering a back-end when spec 038 removed
   `ri.cpp`'s references to the renderer core (`Link_StaticConsumer`).
32. **The compiler owns its builtin tables (spec 038).** `src/libshader/compiler/builtinTables.cpp` defines
   `kOpcodeParamTable` and `kAllFunctionMnemonics`; it is generated by
   `test_libshader_compiler_table_drift --emit`, never edited by hand, and `LibShader_CompilerTableDrift` fails with
   the first differing row when the engine's `scriptFunctions.h`/`scriptOpcodes.h` change (regenerate the file).
   The compiler's include path holds no Scene Interface, renderer or shading-engine directory
   (`Compiler_IncludeBoundary`): `src/CMakeLists.txt` adds those directories to every directory below `src`, so
   `src/libshader/compiler/CMakeLists.txt` filters them out of its own directory property.
   The compiler's builtin tables are still generated and drift-tested. Spec 043 adds that the compiler does not link `libRSLInfo` (its compile-time metadata
   is filled from its own data with the header-only `ShaderMetadata.h`, `api/metadata.cpp`) and that `Compiler_MetadataMirror` compares that header's structure
   with the C mirror in `RSLCompile.h` member by member (`public/metadata-mirror.txt`).
33. **A `.slo` shader can call a DSO operand (spec 038).** `oshader --jit` lowers a `DSO name ("proto") dest args`
   instruction to `op_dso_call` (decoded in one place, `decodeDsoCall`, before the destination prelude: the
   instruction's result field is the operand's name, not a destination). The module gets a slot array
   `@"<shader>.shadeops"` and the metadata `openrender.shader.shadeops`; the loader binds each slot on every
   load (`CLLVMJitEngine::bindShadeops`, resolved with `getDSO`) because the operands belong to the renderer
   session while the compiled module outlives it. Until GitHub #405 only such a module recorded the `.slo` format 2.1.0
   (`SLO_FORMAT_MINOR_DSO`) and one with the named metadata `openrender.shader.timeglobals` (spec 060, gotcha 50: written only when the shader names `time`, `dtime` or `dPdtime`) 2.2.0
   (`SLO_FORMAT_MINOR_TIMEGLOBALS`); since #405 every module records 2.3.0 (gotcha 60), and the two features are read by their nodes. A missing operand makes the loader warn and return `nullptr`, so `ShadingSystem` falls back to the
   next format (the `.rslo`). The interpreter's void-DSO row (`DSO_VOID`) steps its argument pointers as `char **`: they are
   byte steps.
34. **`precomp` and the hiders share `rasterFlags.h` (spec 038).** The `RASTER_*` constants live in
   `src/ri/hiders/rasterFlags.h` (no includes); `reyes.h` includes it, `precomp` includes only it
   (`Precomp_NoHiderCore`, `Precomp_OutputUnchanged`).
35. **Hiders own a shading context; several names are frozen by the allowlist (spec 029).** `CRenderer::contexts`
   is a `CHider **` that kept its name (spec 030 deleted `reyes.cpp`'s DB-011 line, so no allowlist key depends on it now; `reyes.cpp`
   reaches its peers through the frame's `CHiderPeers`); reach the context with `contexts[i]->shadingContext()`. The trace bodies are `CHider` members that stay in `trace.cpp` (its DB-011
   lines are keyed on the file). Geometry reaches shading and displacement through its own
   `IRayContext` (`shade`, `displace`, shading-state save/restore) that `CHider` implements over the context it owns; the forwarding entries and `IShadingProducer` are gone since spec 031, and the hider (`shadingProducer.cpp`,
   `shadeSurface()`) builds the point source (`CSurfacePointSource`) and the `ShaderGlobals` batch itself and calls `shade(const ShaderGlobals &, IPointSource &)`. `shade()` branches on the
   batch's ray type and hit mode only, which the hider takes from `classifyShading()`, corrected in spec 029 to
   the code in three places: a shadow hit reads `transmissionhitmode` at every dimension; a ray hit traced from a
   REYES grid (any depth, any frame) is `Secondary`; and the `Photon` rule is narrowed to a 0-D batch at depth 0 not
   in a shadow. Since spec 058 (GitHub #267) the hider **states each batch's origin** (`libshader::BatchOrigin`, an argument of `shadeSurface()` with no default: camera visibility for a REYES or z-buffer grid or point set
   and a raytrace cell, traced ray for every `IRayContext::shade` hit, displacement for every pass and probe, none by default) and the classifier never reads the hider kind or the batch's shape to decide camera-ness: every
   camera hit is `Camera` (`ShadingSituation::rasterHider` is gone; `CameraRayType_SourceScan` finds any new `rayType == None || rayType == Camera` test in `src/`). Photon emission itself never calls `shade()` (`photon.cpp` sets its 0-D state and runs the light with
   `illuminate()`), so only the test doubles reach the `Photon` rule; a ray a light traces during emission is a
   `Secondary` hit with the hook on (`sit_photon_emission_trace` pins it). A ray hit is shaded 2-D (`SHADING_2D`, so the derivatives and `specularhitmode` apply) by every `CSurface` that has a parametrisation, and since GitHub #119 by an implicit surface too, with a local tangent frame (`CImplicit::shade()`: `dPdu` and `dPdv` an orthonormal pair perpendicular to the gradient, scaled by the object's bound extent, `u = v = 0`, `du` the ray's footprint, `CImplicit::sample()` placing the derivative pass's offset points on the frame); a DSO object (#234) and a point (#195) have no frame and stay 0-D, where `specularhitmode` does not apply. `CImplicit::intersect` evaluates the field in object space (the ray goes through `transformRay`, as a DSO object's does) and steps by `|F| * scaleFactor / |oDir|` (GitHub #144; `ImplicitObjectSpace_*`). Never C-cast between a hider and a context:
   a cast from `CHider **`'s elements to `CReyes *` is a `static_cast` (use it explicitly), a C-style cast from the
   context is a `reinterpret_cast`, and a `dynamic_cast` from the non-polymorphic `CShadingContext` does not compile.
   The object hash stays the context's (`objectHash()`), and its empty-entry sentinel is the context's address, not
   the hider's. The core's dispatcher sets `CRenderer::activeContext` for every render thread. The shaded object is
   three fields of the state set together with `setShadedObject()` (opaque surface, `ObjectHandle`, attributes);
   Shading includes no Geometry or Hiders header. `libRSLRuntime`'s include path no longer lists `src/ri/hiders` or
   `src/ri/geometry` (`src/libshader/shading/CMakeLists.txt` filters them, like the compiler's CMake; `ShadingScope_Greps`
   S1a/S1e check it). `CShadingContext` is `final`; the one `friend` is `CProgrammableShaderInstance`.
36. **The side of a volume is `dot(dir, N)` of the global `N` at the call; the step is a 0-D state of its own (spec 056).**
   A ray built by `trace()`, `environment("raytrace")`, `gather()`, `transmission()` or a ray-traced `shadow()` reads the
   spawning surface's `Exterior` shader when `dot(dir, N) > 0` and its `Interior` shader otherwise (a tie is `Interior`), with the
   same rule for all of them (`CTraceLocation::sideN`; the gather split is in `gatherSample`). Because it is the *global* `N`,
   a shader that rewrites `N` before tracing, for instance `N = faceforward(N, I)`, flips the side; this was accepted and is
   documented, not a bug. A light that writes its own normal into `N` (an area light does) would break a light's `shadow()`,
   which is why `iterateLights` snapshots `N` into `lightSideN` first. A traced `shadow()` called by a surface or a volume shader inside `illuminance` (spec 060) takes its side the same way from the state's `N` (not `lightSideN`: it is the
   receiver's own call), and its ray ends at the light's position, so its last segment ends there (`Ps + L`; a distant light's `Ps + L * D_w`, a bound area light's sampled emitter point). `shadeVolumeSegments()` runs the shader in a state
   taken from the free list, with `shadingDim` 0-D, `volumeSegment` set, the spawning surface as the shaded object and every
   global zero except `P` (the segment's end point), `I` (the segment's vector, never normalised, always finite), `Ci`, `Oi` and
   `time`; it may run an `illuminance` over the spawning surface's lights (spec 059, an extension beyond RISpec 3.2: gotcha 48), whose `L`, `Cl` and `Ol` are then the light's, and it changes colour and opacity only (a hit's position, normal, identity, tags and the non-colour gather outputs are
   never touched), and a `gather()` miss stays a miss (only `surface:Ci`/`surface:Oi` record the step). Rays traced from
   inside the step carry no volume (`volumeSegment`). A miss with no finite `maxdist`, destination or segment limit ends where
   the ray leaves the frame's world bound, which is in camera space; `trace()` still ignores `maxdist` (GitHub #98). Its points
   carry their rays' sample keys (`pointKeysFromRays`), so the step draws from its own sub-streams and is identical at any
   thread count. A ray the tracer refuses at the maximum depth runs no step, and the bundles detect it with `levelTraced`
   (FALSE at submission, TRUE once `postTraceAction()` ran) rather than by counting rays. `visibility()` and the float-valued
   `trace()` are probes and run no step. The state's own `CShadingState::postShader` is written by `enterRayLevel()` and read
   by nothing; the bundle's `postShader` is the one that counts. With no `Interior`/`Exterior` bound every bundle skips the
   step and `traceTransmission` keeps its one bundle, so every image is byte-identical to the tree before the spec. A camera ray
   has no spawning surface and gets no volume step, inside a solid or not; the CSG arrival-side rule is gone. `incident()` and
   `opposite()` read the side the incoming ray comes from, once per call from vertex 0's `dot(I, N)` (`incidentParameter` and
   `oppositeParameter`, one edit for both backends); the accessor constants passed to them are never read.
37. **The GI stores are passive; one Shading function does the cache step; accept values are hashed, the cache is a fixed part, a batch and a commit (specs 032, 040).**
   `libshader::irradianceLookup` (`libshader/shading/irradianceCalls.cpp`) is the only place an `occlusion()`/`indirectdiffuse()` cache lookup, miss and insert are decided,
   for the interpreter (`IDEXPR`) and the JIT (`jitOcclusionBatch`). It copies the bound sub-stream (`boundCall`) at its top. `CIrradianceStore::lookupCached(C, P, N, maxError,
   accept, acceptState, batch, Pc, Nc)` calls `accept(acceptState, recordIdentity)` **once per record that passes the front test** (zero-weight records included) and Shading
   answers `giAcceptValue(boundCall.seedHash, boundCall.indexBase, identity)` (`common/giHash.h`), a pure function in `[0, 1)`: a record's accept decision depends on the call and the
   record alone, never on the traversal order or on the other records, and **the cursor is not touched** (the old "the draw order is a rule" sentence is gone). The identity is the
   record's key, or a hash of the bit patterns of `P` and `N` for a key-0 record (`irradianceRecordIdentity`). A miss runs the sampler, which draws **by index from a copy of the
   bound sub-stream** (`rayDraw2D(copy, pair, k)`): with the cache off both `occlusion()` and `indirectdiffuse()` take `samples` keyed directions, with the cache on the `nt x np`
   grid stays (the gradients need it) and cell `k = i * np + j` takes its offsets from pair 0 sample `k`, its origin jitter from pair 1 sample `k`. A point-based lookup draws
   and hashes nothing; a name `getCache` answered `nullptr` for gives the "no joy" value. **During a frame the committed tree `F` is read-only and a lookup takes no lock**:
   `lookupCached` walks `F`, then the **batch view** (`CShadingState::irradianceBatch`, `irradianceBatch.h`: the records the earlier lookups of the same `shade()` call made, with
   radii clamped against `F` and each other; a REYES or zbuffer grid is one batch, a raytrace shading group is the rays of one bundle that hit one object, in ray order, chunked
   at `maxGridSize`). A miss with `CACHE_SAMPLE` makes its record from the point's identity alone (key = `irradianceRecordKey(boundDraws())`, copied at the top), calls
   `addPending(record, maxError)` (the raw radius) and adds it to the batch. Nothing else sees a record until `commitPending()` (`CIrradianceCache`, single-threaded, run by the
   destructor before the write and lazily by `forEachNode`/`forEachRecord`): dedupe by a non-zero key (**key 0 is never deduped**), sort by `(key, bytes, maxError)`, clamp every radius
   from raw or stored radii only, place by `dP / K` at the tail of the node (after the fixed records), and **drop the key** (a committed record is what a file holds, so a cache
   read back answers bit for bit as the one that wrote it). `readNode` appends, so a file keeps its order. The cache has no hider-specific code: reyes and zbuffer make the same
   records, the raytracer's differ only by its batch size (M5). A `-P:N` server sends **the records it made, never the file's**: one group of raw 240-byte `CCacheSample`
   (`forEachPending`, raw `dP`, the `next` slot carrying the call's maxError and four zero bytes), the client calls `receivePending` and commits once with each record's own
   `K` (GitHub #161: `insertReceived` is gone); the channel request's type word carries `CHANNELFLAG_READ` when the server read the file, so the client reads it too (a server
   finds a file by its own search path and otherwise downloads it from the client, so the client is the origin of every file; not handled: a server-local cache file the client
   lacks). The photon store: the test, reset and first store of a frame are one claim under its lock (`storePhotonForFrame`, GitHub #164; `CMap::reset()` uses `delete[]`, #165),
   `balance()` sorts the photons into the canonical order (key, then 38 bytes of `P`, `N`, `C`, `theta`, `phi`; `flags` and the padding are not part of it), every byte of a
   `.gpm` is defined (#163), and a lookup is a pure function of the map and the query (the `PHOTON_LOOKUP_CACHE` memo is gone, which is also #160; the cost is GitHub #178's
   follow-up). `maxPower` is the largest `|C|`, in memory and in the file. The cache and the photon store never include Shading, Hiders, Core or the viewer (`GiSplit_Boundary`,
   `-L architecture`); a world bound or world matrices they need are passed to their constructors. `CPhotonMap` is header-only in Core (`render/photonMap.h`): `libRIBVector`
   constructs it, and a `render/photonMap.cpp` would grow the residual list, which may only shrink. Keys are in memory only (the wire record carries one, no file does):
   `CIrradianceRecord::key` (`CCacheSample` is 240 bytes on the wire, the key at offset 224) and a photon's key (`CPhotonStore::photonKey(i)`, a side array that `CMap::permuted()`
   reorders when `balance()` runs). `GiRemote_*`, `GiFiles_Unchanged`, `GiKeys_*`, `GiCache_KindMismatch`, `GiDet_*` and `TextureOnly_GiStores` guard it (`ctest -L gi_split`,
   `-L '^gi_determinism$'`; `-L gi_split_threads` and `-L '^gi_determinism_long$'` are opt-in). Under the interpreter `indirectdiffuse()` traced no ray until GitHub #173 was fixed by #268 (the
   sampler received a denormal `samples`: the `.rslo` loader wrote a stochastic instruction's call-site operand over the first constants of a shader whose last
   operand-taking instruction it was); both formats trace `samples` rays now (`GiDet_IndirectRayCount_{rslo,slo}`, `ShadingSystem_RsloCallSiteLast`). Cost: a cache reused at a fine shading rate costs about twice as much per later frame (the cache is 8 times as dense:
   GitHub #179). Untouched: #158 (`jitOcclusionBatch`), #159, #166, #122.
38. **Hiders and integrators are registered tables; the core reads declared capabilities, never a name (spec 030).** The four built-in
   hiders are reached by the *call graph* (`beginRenderer()` -> `hiderRegistry()` -> `registerBuiltinHiders()` -> each hider's getter),
   not by a static registrar, so a plain static link finds them with no `-u` anchor (`Link_StaticConsumerRegistries`); only a hider or
   integrator outside the core uses `OR_REGISTER_HIDER`/`OR_REGISTER_INTEGRATOR`, whose pending list is defined once, out of line,
   in the registry's `.cpp` (a header-reached static would give a shared-library consumer its own copy: gotcha 22). `RiHiderV`
   resolves a hider name at statement time (an alias is stored as its target's name, a deprecated alias warns once per statement, an
   unknown name is stored as written); `beginFrameTransport()` resolves again at frame begin. There are two hiders in the slot:
   `named` (the registration of the name as written, `nullptr` if unknown) and `hider` (the resolved one, `reyes` for an unknown
   name): the traits come from `hider`, except `deepShadowOutput`, which comes from `named`, so a TSM display with an unknown hider
   name still fails (it asks for reyes, not for the fallback). The `hiderFlags` description bits are gone (`HIDER_BREAK` and
   `HIDER_DONE` stay); `hasIlluminationHook()` reads `frameTransport().traits.illuminationHook`, a plain `bool`, and tests that need
   the hook outside a frame use `setFrameIlluminationHookForTest()`. An (hider, integrator) pair whose requirements are not met
   **refuses** the frame in `beginFrame()` before the displays start: one `CODE_LIMIT` error, no hider built (`contexts` stays
   `NULL`), no output file, `renderFrame()` returns at once, and every reader of `contexts` is null-safe (`imager.cpp`,
   `notifyGlobalVariable`, `addObject` through `traits.rasterization`); a failure after the displays began (a hider `create` that
   returns `NULL`, an integrator `prepare` that fails) **aborts** instead (`abortFrameTransport()`: hiders destroyed, traits cleared,
   the integrator destroyed without `finish`). `CReyes` keeps a pointer to the slot's `CHiderPeers` (its sibling loop), so the peers
   live in the slot until `endFrameTransport()`, never in a local. A capability is met when the same name is provided at a version
   `>=` the required one; absent optional capabilities never refuse a pair. Integrator parameters live in inline declarations
   (`"int maxdepth" [5]`): the RIB rule `integratorParameterCheck()` (not `parameterListCheck()`) converts integers and rewrites a
   declaration to the count of values it was given, and a parameter the integrator does not define is an *error* at frame begin
   (`orender` exits -1). A named `spherelight`/`quadlight` with no compiled shader on the path now reports `Failed to find shader`:
   the C++ substitutes (`hcshader`) are gone. The irradiance sampler is installed by the `CHider` constructor (spec 032), not by a table: the
   instance a table's `create` returns is a `CHider`-derived hider, so it gets the sampler for free (the process default covers only a
   context with none installed). `CReyes::drawObject` is one declaration that overrides both `CHider::drawObject` (spec 030: the core submits objects through it) and `IDicer::drawObject` (spec 031: what Geometry's `dice()` calls); do not
   declare a second one.
39. **Geometry's interfaces, the frame value and the one lens (spec 031).** Geometry's dice and intersect take Geometry-owned interfaces that the hiders implement: `IDicer` (`geometry/dicer.h`:
   `drawObject`, `drawGrid`, `drawPoints`, `probe`, `inFrustum`, `rayContext()`) for dicing, `IRayContext` (`geometry/rayContext.h`: `threadIndex()`, the scratch arena, the varyings,
   `shade`/`displace`, `saveShadingState`/`restoreShadingState`) for intersection and tessellation, and `IObjectSink` (`geometry/objectSink.h`) for the objects `instantiate()` creates; a new Geometry file includes
   nothing from Hiders or Shading. The frame limits Geometry reads are a `CGeometryFrame` (`geometry/geometryFrame.h`: thread count, `maxGridSize`, `maxEyeSplits`, `flags`, `raytracingFlags`, projection, image plane,
   pixel size and origin, `clipMin`, and `lens`) that the core builds in `beginFrame()` **after the hiders' constructors have run** (its `raytracingFlags` copies a static those constructors set) and
   installs until `endFrame()`; with nothing installed it is all zero and `geometryFrame()` never returns null. The tessellation lock is Geometry's (`surface.cpp`, translation-unit local); delayed objects and
   instances expand once through `CGeometryHost`. **One lens:** `openrender::LensModel::circleOfConfusion(z)` (`state/camera.h`) is the signed screen-space circle of confusion
   `imagePlane * aperture * (1/f - 1/z)` (0 for a pinhole; since GitHub #155 an orthographic projection has depth of field too, `aperture * (z/f - 1)` with no `imagePlane` factor, linear in z, so `reyes_lens::maxAbsCoc` clamps an infinite far depth to `kMaxDepth`; the zbuffer hider has none for any projection; the raytracer's ray differentials ignore the lens). Reyes writes it into `vertices[9]` and scatters a vertex per axis by
   `lens * dSampled * c` (`pixel->jdx = lens * dSampledx`); **only the scatter reads `vertices[9]` signed, every bound, comparison and maximum takes its magnitude**, and the bounds come from
   `hiders/reyesLensBounds.h` (`Hiders_ReyesBucketBoundCoversCoC`; a `zMin` at or behind the eye plane is clamped to `kMinDepth`). The raytracer's `CFrameCamera::generateRay` keeps its own expressions
   and `Camera_LensRayMatchesCoC` pins them to the function. Geometry's dicing heuristic `minCocPixels` reads `|c|` times the pixel size. It relaxes the shading rate only when a scene asks for it (GitHub #205): `GeometricApproximation "focusfactor" f` (an attribute like `motionfactor`: `CAttributes::focusFactor`, scoped by AttributeBegin/End, answered to shaders as `GeometricApproximation:focusfactor`) multiplies the rate by `max(1, f * minCocPixels)` in `CPatch::probe`, for reyes and zbuffer alike. The default 0 is no relaxation (RISpec 3.2 section 4.2.7: shade at least at ShadingRate), and 0.5 is the rule before #205. The five reyes depth-of-field test scenes (`camera-dof-reyes`, `camera-motion-small+dof-reyes`, `parity/dof-reyes`, `parity/dof-motion-reyes`, the convergence `dof-reyes.rib.in`) and the five `examples/rib/presentation/*dof*.rib` scenes set 0.5, which keeps their references and their speed (at the default `Visual_camera-dof-reyes` takes 171 s instead of 1 s and `Convergence_dof-reyes` fails); `DofShadingRate_*` (`-L dof_shading_rate`) pins the default and the scoping by the count of shaded vertices. Before spec 031 Reyes blurred `sqrt(2) f/(f + A)` times the raytracer's radius
   (1.35 times for `DepthOfField 2 1 5`); only the five Reyes depth-of-field images changed (`Parity_dof` 40.45 to 9.92). The raytracer's remaining depth-of-field noise was the default Catmull-Rom pixel filter's (`specs/031-geometry-hider-agnostic/lens-investigation.md`); the default `PixelFilter` is
   now `gaussian 2 2`, as RISpec 3.2 has it (GitHub #166), which is not the lens sampler's noise and moved every image's edges (the photon, texture-tile and cell-shading references were re-captured once for it).
40. **`ShadingSystem` is the one place a shader name becomes a description, and its cache answers by name and format (spec 033, GitHub #167).** `CRenderer::shadingSystem` (created in `initFiles()`,
   deleted in `shutdownFiles()`) owns a cache keyed by **a copy of the requested name and the format that loaded it** (never the request's pointer: the RIB parser's arena is rewound per statement). `find()` walks the
   format order (the preferred format, then the others by priority) and answers the first format that is cached or loads; before GitHub #167 was fixed it looked the name up *before* it
   resolved a format, so the first format loaded for a name served every later request whatever the preference said then. Now one name asked for in two formats is two descriptions
   (`ShadingSystem_CacheFormat`, the "cache" cases of `ShaderFormat_Precedence`); a fallback (no file in the preferred format) is remembered per (name, preference) and not located again, and an
   adopted description (spec 052) answers its name whatever the preference says. `bind()` is the whole binding in one order: find or load, type check (`error(CODE_NOSHADER, ...)`, no key taken), instance, `takeInstanceKey()`, a light's
   `createCategories()` then `registerLight()` (no extra reference), then the backend's `initialise()` inside `arenaBegin/arenaEnd(globalArena)`; the caller sets the RIB's parameters
   afterwards and, for a light, calls `createCategories()` again so the RIB's `__category` is the one `iterateLights` reads (GitHub #199; `createCategories()` frees the list it replaces). The `"null"` shader returns before the facade (`CRendererContext::getShader`). A backend registers itself with `registerShaderBackend()` (a third one needs no edit of `src/ri`,
   `src/display`, `src/shadeop`, `src/procedures` or `src/common`: `Shading_CoreNoBackendNames`, `ShadingSystem_ThirdBackend`). `CShader` is a backend-neutral description (`name`, `type`,
   `parameters`, `usedParameters`, `flags`, `data`, `backend`, an owned `payload`); `jitEntry`/`jitInitEntry` are written only in `sloLoader.cpp`.
   Spec 034: the builder has bodies. `connect(fromLayer, fromParameter, toLayer, toParameter, declaredType)` stages a reference (a `toLayer` other than null or empty is `CODE_BUG`); `shader()` and `node()`
   (`node()` is `Pattern`: `request.type = kAnyShaderType`, the node rules on the `find()` description) check every staged reference against the pattern table and the description **before** `bind()`, so a
   refused statement takes no key; a second `shader()`/`node()` in one group is `CODE_BUG`; `end()` assembles the `CShaderGroup` (`terminalOf()` is the terminal of a group, or the instance itself).
41. **A group of one layer is its layer's instance (spec 033, P-Q5).** Every binding goes through `ShaderGroupBuilder` (`begin`, `shader`, `connect`, `end`); `connect()` and a second layer are
   refused (`CODE_INCAPABLE`, nothing loaded or keyed) until spec 034; since spec 034 a binding **with no reference is still the plain instance** (`Network_NoReferenceIsPlainInstance`) and one with references is a `CShaderGroup`, a `final` `CShaderInstance` that forwards every virtual to its terminal except `execute()` (the network, then the terminal) and `requiredParameters()` (the union over the layers); `connect()` and a second layer are accepted through `connect()` only. `libshader::groupPrepare`/`groupExecute` forward to the instance's `prepare()`/`execute()` for `shade()`, the volume step
   and the imager; light execution (`iterateLights`, the ambient loops, photon emission) still calls the instance's `prepare()`/`illuminate()`. `shaderInstanceOf()` and the handle slots are unchanged.
42. **`libRSLInfo` and `libRSLRuntime` are never linked into one program (spec 033).** The inspection parser (`libRSLInfo`) and the engine's loader parser (`libRSLRuntime`) share the flex/bison prefix `rslo` and define the same 37
   globals; on ELF the first image loaded interposes the others', macOS two-level namespaces hide it. The compiler's parser (`libRSLCompile`) has the prefix
   `rslc` since spec 043, so it co-links with either (`Link_CompilerCoLink`, `Link_CompilerStaticCoLink`); only `libRSLInfo` and `libRSLRuntime` must never meet
   (`Link_InfoRuntimeNotCoLinked` reads every link line and the resolved dependency closure of every image and fails on two owners; the owner list is one
   variable). The one `rslo` name the compiler keeps is the `thread_local` `CScriptContext *rslo` pointer. `rslo.h` and `common/rendererc.h` spell the same enumerators (`TYPE_*`, `CONTAINER_*`): `rsloMetadataReader.cpp` renames them around the `rslo.h` include.
   `sloinfo` reads shaders through `ShaderMetadata.h` (`describeShaderFile()`; `Unsupported` for a `.slo` in a JIT-less build or in `libRSLInfo_static`).
   `libRSLShade` (spec 052) links `libRSLRuntime`, so it is a carrier of the `rslo` parser globals like `libRSLRuntime` itself: `Link_InfoRuntimeNotCoLinked` counts it as an owner of the runtime side and fails
   on any program or image closure that holds it beside `libRSLInfo` (`Link_ShadeInfoMutation` runs the check against a deliberately broken link line). It is a checked image of the rule, not a third owner.
43. **A scope test that reads nothing passes (spec 033).** `ShadingScope_Greps` S1a/S1e read `libRSLRuntime.dir/flags.make`; an `if(a MATCHES x OR b MATCHES y)` evaluates both operands and the failed
   one clears `CMAKE_MATCH_1`, so the old parse read an empty include list and S1a/S1e passed on any list (and `src/ri/hiders` and `src/ri/geometry` were on the path). The parse now reads the
   matched branch and an empty list is `FATAL_ERROR`. Write such a check so that an unreadable input fails, and give it a mutation run. In an incremental tree a stale `flags.make` of a renamed
   target keeps the old check green: remove it with the old library files after a rename.
44. **`.gitignore` is anchored at the root: `/openrender/` (spec 033).** The unanchored `openrender/` also hid `src/libshader/include/openrender/ShaderMetadata.h` (untracked, so a sync
   or a clean clone lacked it). The disposable deploy tree is only the repository-root `openrender/`.
45. **A utility library has its own rule, and the OIIO tree has its own vcpkg install directory (spec 048).** `libRIBImageIO` (class ImageIO, constitution 1.5.0)
   may include only the standard library, `common/`, its own header and OpenImageIO's headers (`ImageIO_NoDomainInclude`, archcheck), and the only edges into it are
   Texturing's and Display Outputs'; a renderer-core or Scene Interface include in `src/imageio/` is a failing test. Never match an OIIO symbol by "OpenImageIO_v3":
   a mangled name is `N11OpenImageIO4v3_1...` (`ImageIO_SingleCopy` matches `OpenImageIO`), and read an UNSTRIPPED install (`DESTDIR=...`, because
   `cmake --install --prefix` ignores `OPENRENDER_HOMEDIR`, GitHub #23): a stripped one drops the local symbols that hold the statically linked OIIO.
   `OPENRENDER_ENABLE_OIIO=ON` under vcpkg installs into `<VCPKG_INSTALLED_DIR>-oiio` (or `vcpkg_installed-oiio`) and the configure refuses the shared tree and
   the manifest-relative default (manifest mode would uninstall what the OIIO-off builds need, and write this manifest into a tree other worktrees use): pass no
   `VCPKG_INSTALLED_DIR` in the environment equal to the OIIO directory. The OIIO baked texture is written by OIIO only where its PHOTOMETRIC and EXTRASAMPLES
   equal the legacy writer's (the exclusion table `kOiioBakeExclusions` in `texmake.cpp`: 16-bit with 3 or more channels, and 5 or more channels, stay legacy,
   with a `CODE_SYSTEM` info message, because `RiError` never forwards `CODE_LOG` to the handler); an OIIO bake carries a `SOFTWARE` tag that begins
   `OpenImageIO` and a legacy one does not (the probe the tests use). OIIO stores a 4-sample TIFF's alpha as the display driver declares it (associated) and PNG
   alpha as straight; the legacy `file` driver writes 16-bit PNG byte-swapped (GitHub #181), so the parity tests decode the legacy side with its bytes swapped back
   (`D-PNG-WRITE16`); the legacy `file` driver also writes a TIFF under the `.png` name when its PNG writer cannot take the display, 5 samples or a quantize maximum above 65535
   (GitHub #185, `D-PNG-5CH`), where `oiio` refuses. A `"z"` display is quantized and dithered by the depth quantizer like any other (RISpec 3.2 RiQuantize): `CFileOutputBase` always reads
   `quantize` and `dither` and keeps `isDepth` only for `gamma` (the one change of the legacy drivers in spec 048, FR-020's stated exception; scenes with the default zero depth quantizer
   are unchanged); not changed: combined colour and depth displays use one quantizer (#186), quantization truncates where RISpec says round (#187), `CDisplayChannel::quantizer`
   is never initialized (#188), exposure is applied to alpha (#189). A truncated TIFF reads as success from OIIO unless `has_error()` is checked (`Reader::read` does), and OIIO names its 32-bit integer types
   `uint`/`int`.

46. **A bound area light: the binding is an identity, the estimator is the shader's, and the renderer weights by `V / (n p_A)` (spec 057).**
   `AreaLightSource` sets `CAttributes::areaLight`, a `const CShaderGroupRefTarget *` that is only an identity (Geometry never sees a light, a shader or a
   core type: gotcha 24); `AttributeBegin` inherits it, `AttributeEnd` and `AreaLightSource "null"` clear it, and a light statement that fails clears
   `pendingInstanceKey` (`LightKey_NoLeakAcrossFailedLight`: a later light's draws must not depend on it). The core makes the one `CEmitterRegistry::record(o)` call
   in `addObject`; the registry (`src/ri/geometry/emitterRegistry.{h,cpp}`, Geometry's, installed per frame by `installEmitterRegistry`) keeps the roots per
   light, resolves them once (`std::call_once`: `collectEmitters` over the roots, a leaf cdf by area) and answers `CEmitterSet::sample(u1, u2)`, a pure function
   of two numbers (`pdfA = 1 / totalArea`). Every primitive kind reports its leaf through `CObject::collectEmitters` (`areaSampling.{h,cpp}`): the exact triangle,
   planar quad and quadric tables (sphere, disk, cylinder, cone under a rotation, translation and one uniform scale; `similarityScale`), else the tessellated
   table of the true surface (`kAreaTessellationK` 8; `kQuadricTessellationK` 20 for the other quadrics, bilinear fallbacks and NURBS patches; a bicubic patch,
   which is also every regular subdivision face, keeps 8 because it is one table per face); a **trimmed** surface's table weighs each face by its accepted
   fraction (probes on an 8 x 8 lattice of the cell, faces below 1/8 dropped) and **every** candidate is tested with the surface's own `trimAccepts` (up to 64 hash
   candidates per face, then the face's anchor: a draw never emits outside a trim and stays a pure function of its two numbers); a fully trimmed surface adds no
   leaf (`numFullyTrimmed`); points, curves, implicit surfaces and DSO objects are `unsupported` (counted, reported once per light, ordinary geometry; a blobby emits, through the polygon mesh `RiBlobby` derives: `AreaLightProbe_BlobbyIrradiance_*`).
   `CShadingContext::iterateBoundAreaLight` runs the light shader n times, 0-D, with the receiver's varying table **swapped** for a composite in which only `P`,
   `N`, `Ng`, `dPdu`, `dPdv`, `u`, `v`, `s`, `t` are the sampled point's (`Du`/`Dv` of them are 0) and scales each pushed `Cl` by exactly `V / (n p_A)`: **the
   renderer adds no emitter cosine and no `1/r^2`, the shader owns both** (`arealight.sl`: `N . normalize(L) / (L . L)` inside `illuminate(P, N, PI/2)`, so the
   light emits into the side of its normal only and its `intensity` is per unit area: divide by the area to match a light of a given area). `V` is
   `ITracer::occluded` (ray flags `ATTRIBUTES_FLAGS_TRANSMISSION_VISIBLE`): only objects with `Attribute "visibility" "int transmission" [1]` shadow a bound light
   (FR-023; `visibility()` tests the same flag and has occluded flagged objects since GitHub #169, but a bound light does not use it: the shipped area-light form goes through `ITracer::occluded`), the light's own emitter set is excluded **by identity** (`IRayContext::excludedEmitter()`, the three
   gates in `surface.cpp`, reached by the polygon, quadric, patch and subdivision intersectors: an unsupported kind does not pass through them; the raytrace hider intersects points and curves since GitHub #195, so a flagged one blocks a light's probe; a points primitive (`CPoints::intersect`) runs the same emitter-identity test as `CSurface::intersect` and a curve goes through `CSurface::intersect`'s gates, so one inside the block does not block its own light; only implicit surfaces and DSO objects could be seen blocking their own light: not rendered), and the emitters stay ordinary geometry (their
   pixels are their own `Surface`'s). The draws are keyed (`kAreaLightSampleSite` 0xFF20, `kAreaLightShadowSite` 0xFF21, `kAreaLightPhotonSite` 0xFF22; the range
   0xFF20-0xFF2F is reserved in `sampling.h`), so a render is identical at any thread count. The controls (`Option`/`Attribute "arealight"` `"int samples"` and
   `"string mode"`: object over light over scene, `off` at any level wins, `fast` = max(1, ceil(n / 4)), default 16 and `full`) resolve in `areaLightControls.h`.
   The photon hider (`photon.cpp`) draws one emitter point per photon through `CHider::sampleEmitters`, writes them into the light's globals, ignores the hook
   operands for a bound light (the hook hands only the first element, GitHub #68) and multiplies the power by the total area; a classic light keeps the hook path.
   The `al_surface_*` receivers of `tests/arealight/shaders` run as `.rslo`: they were written when GitHub #126 (a `.slo` surface that uses `illuminance(P)` alone gathers no light) was believed open; #126 is closed on GitHub and does not reproduce on master (spec 059, research M1), and the receivers were left as they were.
   A light's `__nondiffuse`/`__nonspecular` are honoured for a bound light exactly as for a classic one. Under the JIT they are honoured as well (GitHub #197): the `.slo` loader marks a writable parameter as a mutable one, `jitIlluminateEnd` and `jitSolarEnd` save each such output variable into the light's `savedState[2 + i]` (read from the executing light's locals, `CShadingState::currentLocals`), and `callDiffuse` reads `__nondiffuse` as `callSpecular` reads `__nonspecular`; contract cases (11) and (11b, a solar light) assert the scaling in both formats.
   `quadlight.sl` and `spherelight.sl` are deprecated by their header comments (compiled bytes unchanged: `Shaders_BytesUnchanged`). Gotchas 10 and 11 are not
   needed for a bound light.
   **Motion:** an emitter in `MotionBegin` is sampled at the shading point's shutter time. The raytrace hider gives every pixel sample its own time (blurred). A frame with a moving emitter is not static for shading (gotcha 50), so with
   `cells` reyes and the raytrace cells shade every surface of the frame at 17 time strata and a static receiver sees the emitter over the whole shutter (GitHub #196; `AreaLight_EmitterMotion_ShutterIntegrated`, `AreaLightProbe_EmitterMotion-reyes-cells_*`, which
   agree with the raytrace probes). With `hits` reyes shades a static receiver's grid once, at time 0, so the emitter acts at its shutter-open pose (`AreaLight_EmitterMotion_GridTime`, pinned to `hits`); **zbuffer always shades at time 0 (RQ5)**.

47. **`ShadingInterpolation "constant"` flattens a quad to its v0 corner (GitHub #204).** The call is the attribute flag `ATTRIBUTES_FLAGS_CONSTANT_SHADING` (scoped like any attribute;
   an unknown type is a `CODE_RANGE` error), copied to the grid as `RASTER_CONSTANT_SHADING` (`rasterFlags.h`, above `RASTER_GLOBAL_MASK`, so it adds no dispatch case). Reyes and zbuffer then give every pixel of a
   micropolygon the colour, opacity and extra samples (AOVs) of its v0 corner, grid vertex (i, j), the corner of quad (i, j) with the lowest u and v; the depth and the coverage keep the true u and v, and a moving quad keeps its
   time interpolation. It is a runtime test, read once per grid with a plain load, in `stochasticQuad.h` (`flatUV()`) and `zbufferQuad.h`, so the generated `stochasticPrimitives.h` is unchanged; "smooth" (the default)
   is bit for bit the old interpolation. Points have one colour already. The raytrace hider flattens the camera hits it cell-shades (`camerahits` `cells`, gotcha 50) to the same corner; a hit that falls back to per-hit shading and every hit under `hits` are not flattened (`ShadingInterpolation_*`, `CellMap_ConstantInterpolation`).
   `ShadingInterpolation_*` (`-L shading_interpolation`) pins it per rasterizer variant.

48. **`L`, `Cl` and `Ol` are defined only inside illuminance or illuminate, and a traced `shadow()` needs a light (GitHub #236).** RISpec 3.2 tables 12.1 and 12.2 define `L` (and a surface's
   `Cl`, `Ol`) only inside `illuminance` (surfaces) and `illuminate`/`solar` (lights). A traced `shadow("raytrace"|"shadow", P)` forms its ray from its argument point `P` to the light's position, for every shader type (spec 060, GitHub #276, #286), through one
   helper both backends call, `libshader::shadowSide`/`shadowEndpoints` (`shadowRay.{h,cpp}`; `shadowLightState()` is gone): the side is `Light` while the executing shader is a light (its `shaderDescription()->type`, not `lightSideN`,
   because the photon hider runs lights outside `iterateLights`; far end `Ps - L`), `Receiver` while `currentLight` is set (a surface or a volume shader inside `illuminance`; far end `Ps + L`, the light's saved
   `-L`, `CShadedLight::distant` marking a solar light, whose far end is `Ps + L * D_w` past the world bound, a bound area light's `L` being its sampled emitter point), and `None` otherwise: the call answers 0 (not
   shadowed), builds no ray, reads no `L` and warns once (its #236 answer and once-warning live in `shadowSide`), in the interpreter (`SHADOWEXPR_PRE`/`SHADOWEXPR`) and in `jitEnvironment`. Reads of the globals themselves outside their scope are defined too: `shade()` zeroes `L`, `Cl` and `Ol` of the
   state before the shader runs, and `iterateLights`, `iterateBoundAreaLight` and the three ambient runners (the interpreter's `runAmbientLights`, the JIT's `callAmbient` and `prepareAmbient`) start each light with `L` = 0,
   `Cl` = 0 and `Ol` = (1, 1, 1) (a light's `Cl` defaults to black, its `Ol` to opaque, RISpec 3.2 section 12.2). Not done: the photon hider's own light runs (photon.cpp) are not cleared (their begin hooks write `L`).
   **Spec 059 (L, Cl and Ol in light blocks), what it adds:**
   - *`Ol` is per light.* The `Ol` a light holds at the end of its `illuminate`/`solar` block is kept with its other saved values (`CShadedLight::savedOl`, `shading.h`; `savedState[0]` is -`L`, `[1]` is `Cl`, `[2 + i]` the parameters, so the layout
     `lightsource()`, `__nondiffuse` and `__nonspecular` read is untouched and an old `.slo` runs unchanged) and is copied into the surface's or volume's `Ol` on **that light's** `illuminance` pass, with its `L` and `Cl`
     (`enterLight`, `ILLUMINATION_COPYIN`, shared by both opcode families and the JIT's `jitIlluminanceBegin`): one light's `Ol` never reaches the next pass. A bound area light's `Ol` starts at 1 and is not scaled by the `V / (n p_A)` weight. Every save site also writes `CShadedLight::cone` (spec 041: true for a `solar` with a cone; written on fresh and recycled entries alike), which no reader of this item uses.
   - *The state after a loop is what it is (no restore).* `L`, `Cl` and `Ol` read 0 until the first light runs in the shading call, then hold the last light's values (`Ol` defaulting to 1); nothing restores them at the loop exit.
   - *The atmosphere starts clean.* `shade()`'s zeroing is not enough there (the atmosphere runs in the shaded surface's own state, which may hold a light's values): `zeroLightGlobals` zeroes `L`, `Cl` and `Ol` before an `Atmosphere` shader runs.
   - *Volume `illuminance` is an extension beyond RISpec 3.2 (section 12.3 and 13.3 define it for surfaces).* An `Interior` or `Exterior` step (gotcha 36) runs the lights of the **spawning** surface (its attributes' light sources, never the hit object's: with
     lights Cl 1 at world level, 2 in the spawning surface's block and 4 in the hit object's, a `Ci += Cl * length(L)` body adds 3), an `Atmosphere` those of the shaded surface; with none the body does not run. The cone forms read the state's
     `N`: in an Interior or Exterior step `N` is 0, so `illuminance(P, N, PI/4)` selects no light and `illuminance(P, N, PI/2)` selects every light (the single-precision `PI/2` is a hair above pi/2: a rounding artefact, pinned as measured); an Atmosphere has the
     surface's `N` and works as the surface does. **`illuminance(P)` is the recommended form in an Interior or Exterior shader.** Alongside it the lighting builtins `ambient`, `diffuse`, `specular`, `phong`, `clearlighting` and `lightsource` are valid in
     volume shaders (an extension beyond section 15.6, which ties them to a surface's `illuminance`), and `Du`, `Dv` and `Deriv` are valid in light shaders (section 15.1 states no restriction). Pinned by `-L volume` (`LightGlobals_volume-*`, 32 probes, `.rslo`
     and `.slo`, three hiders). Under `closuremode` `closures` (spec 035) the lighting gate brackets only the surface step's own execution (`LightingGate`, `closureStep.cpp`), and a volume step's state starts with the gate open: measured with a
     `constant` surface and with a governing `Bxdf` (substitute surface, IR-026) the Atmosphere and Exterior pixels are the same under `color` and `closures`; a closure-capable surface is not measured (none is shipped). A camera hit shaded as a cell
     (gotcha 50) runs the same steps, once per grid.
   - *The compiler checks the constructs, at code generation* (when the construct's code is generated into the shader, so a function that is never called from the shader does not trip the check and the shader's bytes do not change): `illuminance` is refused outside
     surface and volume shaders, `illuminate` and `solar` outside light shaders, one error that names the construct and the shader type; the shader-type scope of a global read is evaluated when a function that reads it is inlined (a displacement calling a header
     function that reads `L` is refused); and a builtin whose shader-type mask excludes the shader's type is refused, one error per call site at its file and line (a mask of 0 is no restriction: `bake3d`, `texture3d`, the DSO operands, the message-passing builtins). Not checked: the
     nesting of the constructs and a use of `L`, `Cl` or `Ol` outside a block, which stays legal and silent (the `loc_illum_*.slh` functions read them through `extern` from inside `illuminance`); GitHub #271 holds a diagnostic for them.
     The emitter fails loudly (a hard error naming the construct) for an `illuminance` whose operands it cannot resolve or whose operand count the construct does not allow, as it did for `illuminate` and `solar`: a malformed form no longer runs its body once, unmasked.
     The interpreter's `illuminance(category, P, axis, angle)` honours its category, as the `.slo` form does (gotcha 12).
   - *The optimizer treats a light loop as a loop.* `illuminance`, `illuminate`, `solar` (and `gather`, `gatherElse`, `gatherEnd`) are control-flow boundaries of ConstFold; its `else` flushes what the construct assigned and adds nothing to the depth, so a variable written
     nowhere inside an `if`/`else` or a light construct folds after it (the cause of a few folds that now happen) and one written inside never does. The variables a builtin writes through an operand (the destination of `lightsource()`, `textureinfo()`, `gather` outputs and the rest) come from one list,
     `irOperandOutputs()` (`passes/irOutputs.h`), shared by ConstFold, CSE, LICM and UniformLifting, so a read after the call is never replaced by the value from before it and a reader is never hoisted out of the loop or merged across it. A builtin with no return value (an `o=` prototype: `fresnel`, `debug`, `printf`) keeps its first argument in `IRInstr::result`, which is a read, not a write (`irResultIsRead()`, used by DCE; GitHub #403); `fresnel`'s `Kr`, `Kt`, `R` and `T` (the upper-case characters of its prototype) and `texture3d`'s channel values are in `irOperandOutputs()` too. A new builtin that writes an operand, or reads its first argument from the result slot, must be listed there. LICM hoists a loop-invariant pure
     instruction out of a light construct or a `for`/`while` body (FR-026). Effects: `brushedmetal` and `cel` now honour a light's `__nonspecular` and `__nondiffuse` (visible only with lights that declare them); 49 shaders' bytes moved (27 shipped, their references re-captured one by one, and 22 test shaders, among them two of master's written after the analysis, `cell_time_light` and `visibility169_light`:
     `validation.md` section 6 of the spec), every image byte-identical. No services, format or `op_*` step (`kRendererServicesVersion`, `.rslo` 2.0 and `.slo` 2.1 unchanged).
   **Spec 060 (one traced shadow() for every shader type), what it adds:**
   - *The origin is the argument, the end is the light.* Both ends are computed from the argument and the light state, never from a clamp: an argument offset along `N` moves the origin and not the end (FR-006). The footprint
     and the volume side come from the corrected end point (`lightSideN` for a light, the state's `N` for a receiver). A call made at `Option "trace" "maxdepth"` traces nothing and answers 0. Every ray goes through
     `traceTransmission`'s bundles (never `traceRayImpl`: R17).
   - *`L` inside `solar` has a defined length.* `solar(axis, 0)`: `L` along `axis`, at least `D_w` long (`D_w` is the world-bound diagonal, 1 for an empty bound); `solar(axis, angle > 0)` and `solar()` (the cone of PI around
     the placeholder axis `(0, 0, 1)`): `L` is `D_w` long, along the direction in the cone nearest the receiver's `illuminance` axis (`solarCone.h`; contracts/solar.md of the spec, openRender's own definition where RISpec 3.2 leaves it open).
     A shader must not rely on the exact length, only on `Ps - L` lying past the world bound.
   - *Parameters.* Both forms accept every RISpec Table 15.2 parameter and the traced parameters of `transmission()` (`sblur`, `tblur`, `samplebase`, `minsamples`, `subset`, `hitmode`, `hitsides` included); a parameter a form does not use is ignored,
     never an "Unknown parameter" error. On a traced call `"bias"` is ignored and `Attribute "trace" "bias"` applies; on a map call `"bias"` is the depth bias. `"sampleBase"` and the map name `"shadow"` are deprecated (a warning once per
     shader; `CShader::deprecationWarned`). The four-point form `shadow(name, P1, P2, P3, P4)` exists for maps (the region filter) and for a traced call (a ray from the centroid, the points' extent as the footprint).
   - *The compiler warns, and changes no byte.* `oshader` warns once per call site, with file and line, for a literal `"raytrace"` or `"shadow"` in a shader that is not a light, outside every `illuminance` after inlining (`CScriptContext::illuminanceDepth`);
     `shadow_nolight_surface` and `shadow_afterloop_surface` are the two named test shaders that print it (two each). The `L`, `Cl` and `Ol` half of #271 is not done and #271 stays open.
   - *Pinned shader.* `jit_pl_envshadow_probe` calls the traced form inside `illuminance(P)` (its `.rslo` and `.slo` bytes and references moved); `cl_gate_probe`'s `r_shadow` does too. The mutation run that forces `shadowSide` to `None` fails both probes.
   `Shadow236_*` (`-L shadow236`) pins the #236 part; `LightGlobals_*` (`-L light_globals`, 68 probes) and `LibShader_LightGlobalsScope`, `LibShader_LightLoopPasses`, `LibShader_IlluminationOperands` pin 059; `Shadow060_*` and `Shadow276_*` (`-L shadow060`, `-L shadow276`), `ShadowEndpoints`, `Solar_*` and `Compiler_Shadow*` pin 060.

49. **The Bxdf slot holds a `CBxdfInstance`, never a shader; the Bxdf step is declarative; the substitute is the world's default surface (spec 035).**
   Read the slot with `bxdfInstanceOf()` (`bxdfInstance.h`), a checked cast that answers `nullptr` for any other object (a State double, an RSL
   instance an old test binds): never `shaderInstanceOf(attributes.bxdf())`, which is a `static_cast` and would turn the Bxdf into a shader.
   `RiBxdfV` never calls `takeInstanceKey()` and a refused statement leaves `pendingInstanceKey` and the binding alone
   (`Bxdf_NoKey`, `Bxdf_Refusals`). `RiWorldBegin` keeps `worldDefaultSurface` only when `setDefaultSurface()` bound the `defaultsurface`; a Bxdf
   bound before `WorldBegin` takes it **before** `setDefaultSurface()` (its `checkParameters()` stores `usedParameters` from the substitute), and
   a pre-world `Surface` means the no-shader substitute: never a user Surface (`Closure_Interim_IR026_*`). While a Bxdf governs, `shade()` runs
   the substitute but the message-passing builtins read the **slot** Surface: `SurfaceStepPlan::messageSurface` makes `shade()` prepare the
   slot Surface's locals in `ACCESSOR_SURFACE` (not run) and the substitute's in `substituteLocals` (`Closure_Bxdf_MessagePassing`). The normal
   a Bxdf receives is `faceforward(normalize(N), I)` with `+ 0.0f` so a flipped zero is `+0` (trees are hashed byte for byte). `alpha =
   roughness`, not squared, in all four built-ins; `plastic`'s `ior` 0 means no Fresnel term. Closure tree weights carry no `Os`; the
   consumer applies it. A camera hit's batch is `Camera` in every hider (spec 058). A lookup that matches `"sl:"`/`"osl:"` is reserved, never unknown. The z-buffer hider writes no opacity, so a test that
   reads alpha skips it. Bxdf interface 1.1.0 (spec 034) appends `connectable` and `buildPoint` after `build`, read only when `structSize` covers them: the registry accepts a table that ends after `build` (a 1.0.0 table
   takes literals only), and `RiBxdfV` splits references from literals (gotcha 52).

50. **The raytrace hider shades a camera hit on a REYES grid (a cell), and a frame is "static for shading" or shaded at 17 time strata (spec 054, GitHub #94, #196).**
   `Option "shadingrate" "string camerahits" ["cells"|"hits"]` (`RI_SHADINGRATE_OPTION`, `COptions::cameraHits` and `FrameParams::cameraHits`, a `CameraHitShading` of `state/stateVocabulary.h`, read at `RiWorldBegin`; the
   declared set grew by `camerahits`, `declared_set.txt` `variables 125`) chooses how the raytrace hider shades a **camera** hit: `cells` (the default) shades it on the REYES grid of its surface and interpolates at the hit's
   parameters, `hits` is the legacy value kept for one release (one shading per hit, footprint one pixel, `ShadingRate` ignored); the reyes and zbuffer hiders never read it. Secondary hits (reflection, shadow, gather) are
   never cell-shaded and keep their ray footprints. **`ShadingRate` is the same control on every hider now** (the side length is stored as `attributes->shadingRate`, the square root of the RIB rate).
   - *The layout and its capture dicer.* `CCellShader` (`hiders/cellShading.{h,cpp}`) is one per frame, shared by every raytrace thread (`CRaytracer::attachCellShader`; `CHider::cellBundle`/`cellShader`), with a sharded map from a surface to its
     `SurfaceCells`. A surface's layout (`CCellLayout`, `geometry/cellMap.{h,cpp}`: the leaves REYES would dice, each with its surface, parametric range and divisions, built by `finish()`) is built once, under `std::call_once`, by the
     surface's own `dice()` against a capture dicer (`CCellDicer`, an `IDicer`) in an isolated shading state; a hit finds its cell with `CSurface::hitParameters()` (every kind answers the (u, v) of a ray's hit) and
     `CCellLayout::locate()`, and interpolates bilinearly (the first corner under `ShadingInterpolation "constant"`, gotcha 47). The layout equals what REYES dices (`CellMap_LayoutEqualsReyes`).
   - *One shading per (leaf, time).* Each (leaf, time stratum) is shaded once, under a lock of its own with an acquire load first and a release store after (`CCellShader::ensure`, the pattern of #127), through **`CHider::shadeGridStratum`**
     (`hiders/gridShading.cpp`), which REYES's own strata call as well, over `CHider::shadeGridVertices` (the one function that writes a grid's vertex parameters, shades or displaces, and calls the grid-shade observer). Stratum 0 takes
     the start-of-shutter sample and the cell rule's point keys (`fillPointKeys`); a stratum `k >= 1` takes the keys `cellKey(id, u, v, k, frame, seed)` and the batch key `mix(cellKey(id, u0, v0, k, ...).full, 0xBA7C4, k)` set by the hider through
     `pointKeysFromRays`; stratum 16 takes the end-of-shutter sample only when the surface moves (an END_SAMPLE on a static polygon crashes: its second key frame is null). A hit at time `t` blends strata `k = min(floor(16 t), 15)` and `k + 1`.
   - *The footprint rule.* A camera-hit cell and a camera hit that falls back to per-hit shading both have the filter width `sqrt(ShadingRate)` pixels (`da`/`db` scaled by `attributes->shadingRate` around the shade call and restored exactly); a secondary hit keeps
     its ray differentials. A hit no cell serves is shaded per hit and counted (`stats.numCellFallbackHits`; also `numCellGridsShaded`, `numCellLayouts`, printed as `Cell grids:` in the end-of-frame statistics): an implicit surface and a DSO object
     have no global two-dimensional parameter space (an implicit-surface hit is shaded per hit, 2-D, on a local tangent frame since #119, so its derivatives use this footprint; since #234 a DSO ray hit is shaded 0-D with u, v, du, dv, dPdu and dPdv zero and the ray's time), and a hit outside the grids the frustum keeps (a lens ray at the border) has no leaf.
   - *Static for shading.* `openrender::frameShadingTime()` (`state/frameShadingTime.h`: `{staticForShading, numTimes}`, default `{true, 1}`, `kFrameTimeStrata = 16`) is decided **once**, by the renderer core in `CRenderer::renderFrame()` on the main thread after the world
     block is read and before any render thread starts, and uninstalled when they are joined; nothing decides it during rendering. It is static when the shutter is closed or motion sampling is off (`OPTIONS_FLAGS_SAMPLEMOTION`), or when the frame has no camera
     motion, no moving object or transform, no bound shader (displacement, surface, atmosphere, interior, exterior, any bound light) that reads `time`, `dtime` or `dPdtime` as a global: the decision reads `CAttributes::timeGlobals` (spec 060, FR-023: the time bits a shader
     got from a global operand, `CShader::timeGlobals`, filled by the `.rslo` loader from the operands it resolves and by the `.slo` loader from the node `openrender.shader.timeglobals`, gotcha 33, through the third member of `SShaderParameterHooks`; a module with no node and none of
     `op_shadow*`, `op_environment*`, `op_transmission*`, `op_visibility*` declared takes its stored mask's time bits as reads, one that declares one is taken as not reading), not `usedParameters`: a shader that only calls `shadow()`, `environment()`, `visibility()` or `transmission()` no longer makes a still frame
     non-static, though those builtins still set the time bits of `usedParameters` (which the pinned bytes keep) and no unexpanded procedural. The facts are `rendererFrame.cpp`'s: `noteShadingTimeObject()` from `CRendererContext::addObject` for every world-block object and solid leaf (an instance is
     looked at through its recorded definition), cleared at each frame's begin. A classic light has no motion in this tree (it reads only `xform->from`); a bound area light moves with its emitter. On a `-P:N` server the value stays the default: its facts are gathered on the client.
   - *REYES strata.* In a frame that is not static, with `cells`, on a rasterizer that shades over the shutter (`CReyes::shadesOverShutter()`: reyes and stochastic yes, `CZbuffer` no), `CReyes::prepareToRender()` (a `CHider` virtual the core calls after
     installing the value) widens every vertex record by 15 compact slots of `6 + E` floats (Ci, Oi, extra samples; `CRasterGrid::hasStrata`), every 2-D grid takes `RASTER_MOVING` (a grid that does not move copies its positions to the second stage instead of shading
     at time 1), and `shadeStrata()` shades strata 1 to 15 into the slots and stratum 16 into the second stage; the rasterizer's moving macros (`stochasticQuad.h`, `strataSetup()`) blend strata `k` and `k + 1`, and a grid without strata keeps the old expression bit for bit.
     The strata apply to every surface of a non-static frame, a static one included (a moving emitter lights it). **zbuffer shades at time 0 in every frame (RQ5)**, because RISpec 3.2 section 6 uses the start-of-shutter values where motion blur is not supported; it still
     shades a moving grid's second stage at time 1 and ignores it (a possible later performance fix).
   - *What stays.* With `hits`, or in a frame static for shading, every image is byte-identical to the tree before the spec (the inertness oracle: `tools/oracle.py`, 925 scenes; `CellShade_ReyesByteIdentical`, `CellOption_ReyesStaticFrames`, `ReyesStrata_StaticFramesByteIdentical`).
     The default became `cells` (T129). Every reference test but one kept its reference and passes at its threshold; `Visual_teapot-motion-reyes` was re-rendered (`rerendered-references.md`: the lighting over the shutter is #196's fix), and `Parity_hifreq-cells` was lowered to 2. The probe scenes, the `sit_row3_raytrace_*` situations, the trace replay and `CellShade_ReyesByteIdentical` pin `hits`.
   - *Coordinate systems at the shading time (GitHub #278).* A point shaded at time t reads the "object", "shader", "light", "world" and named spaces at t, on every hider, the cells' strata and a moving grid's time-1 stage included, so `hits` on reyes changes for a moving space it reads (`ShutterSpace_*`; `Visual_teapot-motion-reyes` and `-raytrace` and the `teapot-motion-reyes` hashes of `CellShade_ReyesByteIdentical` were re-rendered once for it). A parameter default written in "shader", "current", "world" or a named space follows the space as well (GitHub #285): the init is run again after `complete()` for each distinct shutter fraction (a `varying` parameter at its point's time, a `uniform` one at the first point's); strings, RIB-given values and the "object" space (always converted with the identity at bind: #292, #293) keep what bind gave. The ambient light runs (`runAmbientLights`, `callAmbient`, `prepareAmbient`) and a bound area light (`iterateBoundAreaLight`, in its sample loop) refresh a moving default after `prepare()` at the receiver point's fraction as `iterateLights` does (#294; `ShutterSpaceLight294_ambient_*`).
   - *Test seams (null in production).* `setGridShadeObserver()`/`CGridShadeReport` (every full grid shading, from reyes and from the cells), `setCellFallbackScaleObserver()`, Shading's `CShadingContext::pointKeyObserver`. `ctest -L cellshading` (84 tests), the sweep's `cell-` entries.
   - *Points and curves (GitHub #195).* The raytrace hider intersects them. `CPoints::intersect` on the primitive builds, once under the base's mutex
     (`buildHitLeaves()`, which also finishes the now thread-safe `prepLocked()`), `kPointsPerLeaf` = 8 point leaves (`hitLeaf`), grouped in Morton order of the shutter-open positions (a leaf of eight scattered points would make every leaf's box the whole cloud: 442 s against 0.9 s on a million random points), as its children, so
     `CObject::cluster` makes the hierarchy; a leaf tests each point as a disc of its radius (half the width, 0.5 by default, at the ray's time) that faces
     the ray: a hit when the ray passes within the radius of the centre, at `t` = the centre's projection on the ray, with the ray-flag, emitter-identity and
     LOD gates of `CSurface::intersect`. `CPoints::shade` shades the hits as a 0-D point set (as a DSO hit is, #234): `u` carries the point's index to
     `sampleHits()`, which resets `u`, `v`, `dPdu`, `dPdv` to 0 and takes `N`, `Ng` (0,0,-1) and `P` (the centre) as the rasterizers do; `classifyShading`
     gives the hit the Camera or Secondary row. A point has no cell (`CCellDicer::drawPoints` stays empty), so a camera hit takes `shadeHits`'s per-hit
     fallback under `cells` and `hits` alike. `CCurveMesh::intersect` calls `create()` like `CPolygonMesh`; its `CCurve` pieces use `CSurface::intersect`'s
     lazy tessellation (a ribbon turned to face the eye by `dPdv x P`: a strip's plane depends on where it is) and real cell layouts. Tests: `ctest -L points_curves`.
   A cell's grid includes vertices no camera ray sees (the far side at a silhouette, back-facing ones; REYES shades the same vertices): since GitHub #279 a cell traces rays only from the corners of the quads that hold a camera hit (every vertex is still shaded; a later hit outside the mask re-shades with the union, at most `kMaxReshades` 4 times, then whole; a grid whose shader takes `Du`/`Dv`/`Deriv` after a suppressed ray, or a frame under `Integrator "direct"`, is shaded whole; `occlusion()`/`indirectdiffuse()` still trace from every vertex). Still open: #210 (a static micropolygon's extra samples read the wrong corner: the floor of `Parity_aov-cells`, 6.98). With spec 035 merged, `closuremode` and `Bxdf` shade a cell like any grid: the consumer receives the trees of the grid's vertices (ray type `Camera`, no ray identity, once per (cell, time stratum)), not one tree per camera hit; see gotcha 49.

51. **The compiler is a library: failure is a value, one lock serialises it, and its parser symbols are private (spec 043).**
   `libRSLCompile` exports only the `orRslc*` functions of `RSLCompile.h` (`exports.txt` on macOS, `OR_RSLC_API` visibility elsewhere: `Compiler_SymbolTable`); the Bison and Flex
   prefix is `rslc` (`rslcparse`, `rslclex`, ...), distinct from `rslo` (the runtime's and the inspection reader's), `rib` and `if`. White-box tests link `libRSLCompile_internal`, the shared library's exact
   objects as a static archive (not installed): never link a test against the shared library for a symbol the export list hides. A compile **never ends the process, writes to
   stdout or stderr, reads an environment variable or the working directory except for a path the caller gave**: the 13 `CScriptContext::fatal()` sites throw `CCompileAbort`, the preprocessor's
   fatal paths return, the status is `OR_STATUS_ERROR` with `orRslcResultAborted` naming the phase, and `Compiler_NoExitCorpus` and `Compiler_NoExitGrep` (a text-matched allowlist
   for the generated skeleton, `tests/rslcompile/noexit_allowlist.txt`) pin it: a `fprintf(stderr, ...)` or `exit(` in a library file is a failure; convert it to a record. The one limit is an
   LLVM-internal fatal error (`report_fatal_error`), which ends the process. The parser and the preprocessor are not re-entrant (non-pure `rslc` prefix, process-wide state): one internal
   lock (`api/compileLock.*`, `CFrontEndLock`) covers preprocessing through IR construction and `.rslo` emission, so independent sessions are safe from several threads and a session is not shared
   without the caller's lock (`Compiler_Concurrency`). Spec 044 reworked the front end area by area for RSL 2.0 layer 1 and kept the lock: it did not make the parser or the preprocessor re-entrant, and removing it is a spec of its own. **Every preprocessor `Error:` fails the compile** (RISpec 3.2 Appendix B.4, GitHub #206):
   `OR_STATUS_ERROR`, no object, `orRslcResultPreprocessErrors` counts them, and the parser still runs so every diagnostic is reported; `oshader` exits 2. RSL 2.0 layer 1 (structs and resizable arrays) **compiles** since spec 044 (gotcha 60); detection (`api/detect.cpp`, on the preprocessed text) names every RSL 2.0 construct and a class shader, a method, a struct member function, inheritance, `this`, `::` and a `private` struct member are refused with `OR_STATUS_UNSUPPORTED`, one record of category `language`, text `not supported by this library version yet: <construct> (planned for spec 045)`; no language stamp is written into an RSL 1 object (`Compiler_Bytes137` pins the 138 shaders' bytes in both formats). Compile-time metadata is the readers' view of the object just produced (`Compiler_MetadataEqualsReader`, 138 shaders x 2 formats and two synthetic ones, bit for bit). The
   **static archive `libRSLCompile_static` is `.rslo` only** (no LLVM; `orRslcCapabilities` reports no `slo`) and links the shared `libRIBCommon` and `libRIBShadeop`; a name in an anonymous namespace that two
   translation units share (`SToken` in two files) made the macOS static co-link check count a symbol twice: give such helper types distinct names. The environment is `oshader`'s, not the library's
   (`SHADERS_INCLUDE`, `PPINC` and `OPENRENDER_DUMP_IR` are read in `src/oshader/oshader.cpp`). `oshader` exit codes: 0; 1 usage error or a preprocessor fatal error; 2 a preprocessor error; 3 a compile error
   or an RSL 2.0 refusal; 255 a compiler fatal error. The messages other libraries raise during a compile (the shadeop scan) reach the records through a thread-local sink of `libRIBCommon`, and the scan
   reports an unresolved module once per process. The installed package is tested from outside the tree by `Compiler_PackageConsumer` (a `DESTDIR` install, never `--prefix`: GitHub #23, the consumer in
   `tests/rslcompile/consumer/` four ways, the loader's own list asserted to name only DESTDIR images) and, opt-in, `Compiler_PackageConsumerFHS` (a scratch tree with the opposite layout). See
   `DEVNOTES_DETAILS/COMPILER_LIBRARY.md`.

52. **Pattern nodes and `reference` parameters: networks are groups, nodes run lazily behind a gate on a private copy of the globals, and a Bxdf takes per-point values (spec 034).**
   - *Grammar.* `CONTAINER_REFERENCE` is reached only through `parseReference()` (`reference` is a keyword only in that mode: `parseVariable()` and a declared variable named `reference` are unchanged). `Pattern "shader" "handle"
     <pl>` is one `rib.y` rule with a mandatory handle (a missing one is a syntax error; an empty one, white space or a type keyword is refused in `RiPatternV`); a value `"handle:output"` splits at the last colon.
     `Pattern` and `Bxdf` are refused inside `ObjectBegin` (`VALID_BXDF_BLOCKS`), and so is every `Surface` (`checkAttribute`: "Bad scope"), with or without references.
   - *Scope and refusals.* A reference resolves **at its own statement** against `attributes->patterns` (the block's, copy on write, `AttributeEnd` drops it); a consumer holds its nodes, so it survives the node's block.
     Rows 6 to 13 of `contracts/reference-parameters.md` (handle, output, parameter, array or global, declared type, output type, varying into uniform) run on the `find()` description before `bind()`: a refused statement
     binds nothing, defines nothing, takes no key. `color` and a point-like type connect either way with one `CODE_CONSISTENCY` warning. A parameter given twice in one statement refuses it (O-5). Lights, `AreaLightSource`,
     `Atmosphere`, `Interior`, `Exterior` and `Imager` refuse a reference (`CODE_INCAPABLE`). A pre-world `Pattern`, `Surface` or `Displacement` is kept through `WorldBegin`.
   - *The run.* `CShadingContext::runShaderNetwork(network, terminalLocals)` (called from `CShaderGroup::execute`, and from `runBxdfStep` with no terminal) prepares the node locals from `shaderStateMemory`, refreshes their
     moving defaults (GitHub #285: the node locals exist only here, after `shade()`'s own refresh, and `ss->shutterFraction` is read from the state, never the composite), then runs each node in dependency order:
     `ss->varying` is swapped for a composite whose standard globals (`standardGlobals()`, P to DPDTIME, refilled before each node, sized for `numVertices` whatever the declared container: GitHub #296, the JIT reads `ncomps`
     as varying) are scratch copies, so nothing a node writes is seen by the batch, another node or the terminal; `LightingGate` (`shading.h`, saves and restores the previous state: nesting-safe) is closed, so
     a node's `illuminance`, `ambient`, `gather` and `occlusion` see no light; then the connections out of the node are copied by the container rule (a connection copy runs after the primitive-variable dispatch, so
     **a connection beats a primitive variable of the same name**, and primitive variables bind to the terminal only: O-1). The backends set `currentShaderInstance` and `currentLocals` and restore neither:
     `runShaderNetwork` saves and restores both on every exit. Only nodes a consumer reads are in the network (lazy: `Network_Lazy_*`); `setNetworkRunObserver` is the null-in-production test seam.
   - *A Bxdf.* Interface 1.1.0 (`bxdfAbi.h`: `connectable` 0, 1 or 2 and `buildPoint`; gotcha 49): `buildBxdfNetwork` checks against the table (`CODE_INCAPABLE` for a table without the members, `connectable` 0, or an int or string
     parameter), `RiBxdfV` keeps owned copies of the statement's values in the `CBxdfInstance` (`numbers`, `strings`, `stringPointers`, `values`), and `runBxdfStep` clamps each connected channel to the range per point
     (`ior` too: a connected `ior` never refuses the frame), turns a value at or below an exclusive minimum into `nextafterf(min, +inf)` (O-2: `dielectric`'s `ior`, `nextafterf(0, 1)`), warns once per (Bxdf, parameter) per frame
     (`ClosureFrame::firstInFrame(warnKey)`) and calls `buildPoint`. `ColorSamples` converts RIB literals only (O-3); a connected colour is used as computed. With no consumer the nodes never run (`usedShaderParameters()`
     adds the network's bits only with a consumer) and IR-026 renders as it did.
   - *Tests and identity.* The test shaders live in `tests/networks/shaders/`, never in `shaders/` or `tests/shaders/probes/` (O-4: the 138-shader checks do not move); a mixed-format scene uses distinct node names (written when the first format loaded for a name served every later request, GitHub #167,
     since fixed; the scenes keep them on purpose, their references are unchanged), and the sweep and parity scenes are generated by `specs/034-pattern-bxdf-networks/tools/gen_scenes.py` (the parity scenes are 8-bit: `test_hider_parity` cannot
     read a float display). With no `Pattern` and no `reference` every image, file, key and shader byte equals the starting tree (the byte oracle, 1038 scenes on macOS and Linux). **Inherited, pinned, not changed**
     (`Network_Keys_PreWorldSharesOrdinal`): with no `FrameBegin` `RiWorldBegin` resets `shaderOrdinal` to 0, so a pre-world shader instance (a `Pattern` node, a `Displacement`) and the world's default surface share an instance key
     (the first user shader of the world takes ordinal 2); the draft issue is `specs/034-pattern-bxdf-networks/tools/proposed/issue-preworld-instance-key.md`.

53. **Code that instantiates LLVM's polymorphic classes takes LLVM's RTTI setting (GitHub #299).** vcpkg's LLVM is built with `LLVM_ENABLE_RTTI` OFF and so exports no typeinfo
   (`typeinfo for llvm::ErrorInfoBase`); a source that handles `llvm::Error` (`llvmJit.cpp`, `llvmJitMetadata.cpp`) keeps an `ErrorInfo<ErrorList>` instantiation at `-O0` that needs it,
   so a Debug build with the JIT failed to link `libRSLRuntime` and `libRSLInfo` while Release (which drops the instantiation) linked. Those two sources get `-fno-rtti`
   when `DEFINED LLVM_ENABLE_RTTI AND NOT LLVM_ENABLE_RTTI` (`OPENRENDER_LLVM_NO_RTTI_FLAG`, root `CMakeLists.txt`; a per-source property in `src/libshader/shading/CMakeLists.txt`,
   every configuration), never the whole tree: `shading.cpp` uses `typeid` and `bxdfInstance.cpp` a `dynamic_cast`. A new source that handles `llvm::Error` or derives from an LLVM class
   goes on that list; `Link_JitRttiMatchesLLVM` reads the compile lines of the two files. A `-fno-rtti` object also emits its own weak copy of the typeinfo of what it throws, which archcheck
   ignores (`isStdTypeinfo`: unversioned `_ZTISt`/`_ZTSSt` only). Debug JIT shading is only partly validated: since #295 was fixed, only the `shading_parity` and `shading_contract` labels have been run in Debug with the JIT on, and they still have failures (#17, #309, #310, #311).

54. **The light service is one object per hider thread, inert without a consumer, and a bound light's contribution already holds its geometry term (spec 041).**
   `CLightService` (`src/libshader/lights/lightService.{h,cpp}`) is a member of `CHider`, installed on the context the hider owns by its constructor, so every hider has it with no hider-specific code;
   `CShadingContext::setLightService()`/`setLightFrame()` are its slots, `kRendererServicesVersion` stays 2.9.0 (no `CRendererServices` or `ITracer` member), and **nothing calls it until a consumer does**
   (spec 042's direct integrator): every image, file and hash equals the tree before the spec (the byte oracle, 1144 scenes). The interface is `OrLightKindTable`, light ABI 1.0.0 (`lightAbi.h`, strict C17,
   `lightRegistry.{h,cpp}`, `OR_REGISTER_LIGHT`; the header's history table is the source of the numbers): ten built-ins (`point`, `spot`, `distant`, `rect`, `sphere`, `environment`, `mesh`, `classic`,
   `boundarea`, `rsl2`), batched queries (`OrLightRefBatch` in, structure-of-arrays out), every density with a measure (`SOLID_ANGLE`, `AREA`, `DELTA`, `NONE`) and `pdfSelect` never folded into `pdf`; the
   table is quoted in `DEVNOTES_DETAILS/LIGHT_SERVICE.md` and `LightService_DocPaths` compares it with `specs/041-light-service/contracts/light-service.md`.
   - *C-1.* A **bound** light (`boundarea`) returns the shader's `Cl`, which for `arealight.sl` **includes the emitter cosine and 1/r^2** (`GEOMETRY_IN_CONTRIBUTION`): its `pdf` is the position density
     `1 / totalArea` (`measure AREA`) and a consumer applies no second `cos theta_l / r^2`. The C++ kinds give plain radiance or irradiance instead.
   - *The classic adapter shares `iterateLights`' code and restores the state.* `iterateLights` is `beginLightRun` + `runClassicLight`/`iterateBoundAreaLight` + `endLightRun` (a statement-for-statement
     move; the oracle, `shading_parity`, `light_globals` and the sweep guard it), and the service runs the same helpers with `forService`, which nulls `lights` AND `freeLights` for the run and restores every
     field byte for byte (`LightRunScope`, `restoreLightRun`, `LightAdapter_StateRestored`). One sample per `illuminate`/`solar` construct that kept a point, in execution order. The adapter is defined inside a
     shading call only (no state: `UNAVAILABLE`); a classic run uses the batch's `time`, not the state's fractions; an `EligibleLights` list is valid only for the batch it was made for (a fingerprint, answered
     `UNAVAILABLE` otherwise).
   - *`cone` and `lightVisibilityEvidence`.* `CShadedLight::cone` is written at every save site (`solarCone` from the `solar` begin sites; fresh and recycled entries alike, `ralloc` does not zero) and no
     existing reader reads it; `CShader::lightVisibilityEvidence` (both loaders) marks the eleven shipped lights that trace their own shadow (`TRACES_OWN_VISIBILITY`), whose visibility is `APPROXIMATE`, `valid` false.
   - *Visibility never answers an unsampled shadow as exact:* no tracer, the maximum ray depth (`CHider::occluded()` itself says "unblocked" there, GitHub #288) or a limit the services cannot answer is
     `APPROXIMATE`; the probe's key is `childKey(pointKey, depth + 1, kLightVisibilitySite, lightKey32, ordinal)`.
   - *A bound light's direct sample is the SUM of `Cl` over the entries that keep the point, its `Ol` the first executed construct's* (`illuminance` walks the light list newest first). Its emission runs in a 0-D
     state of its own (`EmissionStateScope`, restored on every exit), draws the position from the photon-site stream of the sample's key, and its batch key is the light's alone.
   - *Sites and keys.* `0xFF30` to `0xFF3F` in `src/common/sampling.h` are the service's (`kLightSelectSite`, `kLightDirectSite`, `kLightVisibilitySite`, `kLightSubpathSite`); every key is a function of identity
     only, so the same calls give the same bits at -t:1 and -t:4 (`LightService_ThreadIdentity*`, in the default determinism set).
   - *The seam is a test hook.* `setSeamLightProvider` (`lightSeam.h`) is how a test, and spec 042's tests, put a C++ kind into a frame: nothing reachable from RIB, `orender` or the bindings calls it
     (`LightService_NoRibRoute`); the core prepares the seam instances once on the main thread.
   - *#294 is fixed:* `iterateBoundAreaLight` calls `refreshMovingDefaults` as the service's entries do, so the reference and the service agree on a bound light's moving default (`LightBound_MovingDefault294`: 10 - 2 t at every point).
   - Found, not fixed (filed): #325 (`uberlight` is black under `.slo`: the JIT's `smoothstep` with equal edges), #326 (a recycled `CShadedLight` kept the `instance` it was first made for; fixed: every save site writes `instance`, `LightSource_recycle-*`),
     #327 (`sampleEmitters`' time units when a receiver reads `time`), #328 (`windowlight`'s first session differs by one ulp), #329 (`RiEnd` inside an open world block leaks the frame). See `DEVNOTES_DETAILS/LIGHT_SERVICE.md`.

55. **`libRSLShade` runs the engine for a host with no renderer: 14 engine changes, per-call services, every load a buffer load, and one rule about `RiBegin` (spec 052, GitHub #92).**
   - *What it is.* `src/libshader/shade/`, the target `libRSLShade` (gotcha 42, "Library names"): a C API (`RSLShade.h`, strict C17, `orRsls*`) and a C++ wrapper over a session, a loaded shader, an instance, a scene and a
     batch. It runs the engine's own `shade()` and `illuminance` over host-supplied lights, named outputs and host services (`attribute()`, `option()`, `rendererinfo()`, named spaces, texture files and images),
     interpreter and JIT, with the engine's semantics unchanged. It offers no area lights, no rays (`trace()` and friends are a miss with one record), no GI and no closures; the reserved names are in the guide.
   - *The engine changes (E1 to E13 and T1, `contracts/engine-changes.md`).* Each is unreachable from the renderer or only adds a lock; with the library built and unused every image, file, hash and shader byte equals the starting
     tree (the byte oracle: 1144 scenes, macOS and Linux). E1: `CShadingContext::installThreadServices()` is a thread-local override that `defaultServices()`, `getServices()` and `newState()` read, so a library call runs
     with its session's services and the renderer's process default (gotcha 23) is never involved. E3: `globalArenaMutex()` (one definer, `libRIBCommon`) and a reference-counted `CArena::init`/`tini`; it is taken by the
     parse (E2), by `ShadingSystem::bind` step 7 and by the texture synthesis, and **a new user of `globalArena` in the engine must take it** (the lock order is in `engine-changes.md`). E12: `printf()`, `debug()`, the JIT's
     messages and the `.rslo` scanner's echo go through `CDiagnosticSink::engineText()`, which the library's sink takes as records and the renderer's declines, so the renderer still writes where it wrote (only the
     calling thread's sink is asked). E13: `~CSloPayload` frees `varyingSizes` (a leak per `.slo` load, in the renderer as much as in the library).
   - *Every load is a buffer load, into a `ShadingSystem` of its own.* The library reads shader bytes (`parseShaderBuffer`, `parseSloShaderBuffer`: E6, E7), never a path, loads a `.slo` into its own JITDylib
     (`compileShaderFromBuffer`, released by `removeJITDylib`: E4) and hands the description to a `ShadingSystem` that holds that one shader (`adopt`: E8), so a reload of the same name never meets gotcha 40's name-first
     cache and a destroyed shader returns its memory (SC-007: the measured figure and its bound are in the validation record). A `.slo` bound to a DSO operand binds its slots per load, under the session's services.
   - *The rule: every library session is destroyed before `RiBegin`, in every build (O-11).* The library and the renderer share `globalArena` and `stats`: `RiBegin` resets the counters and `RiEnd` checks them (a Debug
     build asserts), and the two sides use the arena without a common lock. The library cannot detect a breach; `Link_ShadeRendererCoLink` runs the legal order. A host that keeps a session, a handle or an
     instance across `RiBegin` is outside the contract.
   - *Private copies, per-image statics.* The State and Texturing sources are compiled into the library (`libRSLShade_state_obj`, `libRSLShade_texture_obj`) and hidden, so the renderer and the library each hold their
     own copy of every static of those files. The one that matters is the installed-hooks pointer of `shaderParameterHooks.cpp`: a session installs `libshader::shaderParameterHooks()` into the library's copy
     (`CAttributes::CAttributes()` calls `checkParameters()` through it). The engine's warn-once flags are process-wide atomics shared with the renderer's copy of `libRSLRuntime`, so a "once" warning reaches the first
     session only; tests compare results across sessions, never warning counts. `Common_StateOwnership` has `libRSLShade_internal` in its image list: the private copies define none of `libRIBCommon`'s symbols.
   - *Handles and failure.* A handle is 64 bits (kind, slot, generation); a stale, forged or null handle is refused with a record and never dereferenced; the generation of a slot wraps after 2^32 reuses (stated in
     the guide). A failure is a value (a status and records); `record()` never throws inside the engine. An allocation failure inside LLVM ends the process (`report_fatal_error`); `Shade_OutOfMemory` injects
     `operator new` failures, not LLVM's.
   - *What the tests prove.* `Shade_EngineParity` compares the library with the engine's own result on the same tree, so it is **relative**; only its hand-computed anchor case and the `VARIABLE_*` order checked by
     `Shade_GlobalsMirror` are independent. `Shade_Sessions`, `Shade_Concurrency` and `Shade_Determinism` show behaviour on the platforms and the thread counts they ran on (two threads, three rounds, macOS and Linux),
     never an absence of races; do not write "race-free". `Shade_Sessions` must keep 40 fingerprints and 6 differing ones **in the `.rslo` half alone** (a build with `-DOPENRENDER_ENABLE_JIT=OFF` has no `.slo`):
     grow the corpus with host-dependent probes, never lower a minimum. A no-JIT tree reports no `slo` capability and refuses a `.slo` with `OR_STATUS_UNSUPPORTED`.
   - *Packaging.* The installed package is tested from outside the tree by `Shade_PackageConsumer` (a `DESTDIR` install, never `--prefix`: gotcha 45's note on GitHub #23; the loaded-image list is asserted to name only
     DESTDIR images) and, opt-in, `Shade_PackageConsumerFHS` (the opposite layout, 333 MB of scratch and 3 GB free required). The guide is `DEVNOTES_DETAILS/SHADING_LIBRARY.md`; `Shade_DocPaths` reads it, and its
     facts come from the header and the contracts, so a changed limit fails the document until it is updated.

56. **`Integrator "direct"` lights a Bxdf at every visibility sample: material per cell, lighting per sample, one estimator for three hiders (spec 042).**
   - *Selection and shape.* `OrIntegratorTable` 2.1.0 (`transport/integratorAbi.h`) gained the optional `render` slot after `finish` (read when `structSize` covers it) and `CHider::integratorRenders()`
     asks the table's shape, never its name (`classic` has no slot and executes nothing; a 2.0.0 table registers and is never rendered). The capabilities are `light-sampling`, `ray-occlusion` and
     `surface-closures` at 1.0.0 (`photon` provides none, so `photon` with `direct` is refused by the pair check). `direct::estimate` (`transport/directIntegrator.cpp`) reads only an `OrRenderWork` and the
     `OrTransportServices` table of the host; it names no hider, light or tracer type. Notices are **warnings** through IR-026's path (an ambient light, a solar cone, a light kind with no `evalDirect`,
     an `rsl2` light, a delta lobe, a partial holdout, a volume shader on a Bxdf object, a display channel with no shader): a `direct` scene with an ambient light still exits 0; only the `error` fallback
     and a camera grid reaching the frame consumer unarmed (`CODE_BUG`) are errors. The texts are in `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md`; the contract's wording differs for delta and `rsl2`.
   - *D20 on reyes and zbuffer: three pieces.* **Deferral:** a Bxdf grid is shaded under a capture consumer (`hiders/treeCapture.h`), which stores the batch's trees and gives the batch `Ci = 0`,
     `Oi = Os * presence` (every culling decision sees the final opacity); a sample keeps a `CDeferredRef`, and `CHider::resolveVisibilitySamples` lights the bucket's surviving samples in `rasterEnd`.
     **The pin:** the grid is pinned (reference counted) until the bucket's resolve, so a sample's reference never dangles. **The tree field:** `CTreeField` (`hiders/treeField.h`) keeps one key per time
     stratum (1, 2 or 17), and the **corner rule** rebuilds a sample's tree: corner trees of the same shape blend by the per-component descriptors of `closures/closureBlend.h` (`Lerp`, `Normal`, `Pick`),
     others take the corner chosen by one keyed draw (`kDirectCornerSite`); a pure function. A full holdout takes the hider's matte path. The raytrace hider lights each hit in ray order from the same
     field (a cell, spec 054); `camerahits` `hits` and a cell-fallback hit go through `CHider::shadeCameraHits`, which marks a full-holdout hit on its ray (`CRay::matteCell`) for `CPrimaryBundle::postShade`
     (`hitMatteProbe.h`; `Direct_Holdout_Full_raytrace_hits`).
   - *The consumer amendment and the frame slot.* `ClosureBatch` carries `Os`, and `Ci` and `Oi` for a consumer whose `wantsOutput()` is true (the step copies them back after `consume`); `defersAtmosphere()`
     says the hider will run the atmosphere on the lit result (the order under `direct`: the consumer, then the atmosphere; under `classic` the old order); a consumer may be installed per frame
     (`setFrameClosureConsumer`, read after a context's own and before the process default). `ClosureFrame` holds the frame's transport and `surfacefallback`; `planSurfaceStep`'s rows are
     `contracts/estimator-and-cells.md` section 2 (`classic` rows are IR-017, IR-018 and IR-026 and stay; `direct` + `Surface` is the fallback token's, `direct` + `Bxdf` is lit). `Option`/`Attribute "shade"
     "string surfacefallback"` (`emission` default, `hybrid`, `error`; the attribute wins) goes through the four layers; `error` renders the default surface with one `CODE_INCAPABLE` report per shader.
     The integrator lights points that belong to no grid, so Shading offers `CShadingContext::SamplePointScope` (a 0-D state with the samples' globals, restored on every exit; the light service and
     the atmosphere run inside it).
   - *Conventions.* Every light term is multiplied by **pi** for every light kind (RSL's `diffuse()` has no 1/pi, so `Bxdf "diffuse" "Kd" [k]` equals `Surface "matte" "Kd" [k]`); emission (`closureTreeEmission`) is added
     unscaled; `Oi = Os * presence` where presence is the `transparent` weight when the tree has one and 1 when it has none (`closureTreeHasTransparent`); `radiance = Oi * (1 - holdout) * Lo`. An occluder
     casts a shadow only with `Attribute "visibility" "int transmission" [1]` (spec 057 FR-023); visibility is `APPROXIMATE`. A bound area light's contribution holds its geometry term (gotcha 46, 54): the
     integrator applies none of its own for that kind.
   - *MIS.* `libshader/lights/misContract.h` (`solidAngleFromArea`, `powerHeuristic`, `weights`) is the one definition: both strategies in the solid-angle measure, the light strategy's companion BSDF sample probes
     the emitter through `IAreaLightSampler::intersectEmitters` (services 2.10.0, a MINOR additive step with a default body) and a light kind's `evalDirect` (light ABI 1.1.0; `point`, `spot`, `distant`, `classic` leave it
     null) gives the light's value along a given direction; a kind with none is sampled without MIS, with a notice. A delta light takes one sample; a non-delta light `lightsamples` samples. A delta lobe shows
     emitters only (one notice per frame, no Bxdf name). Sites `0xFF50` `kDirectBsdfSite`, `0xFF51` `kDirectCornerSite`, `0xFF52` `kDirectMisProbeSite` and `0xFF53` `kDirectLayerSite` (the last two have no
     source user yet) in `common/sampling.h`; every key is a function of identity, so a render is identical at any thread count and under `-P:2` (`Direct_ThreadIdentity_*`, `Direct_NetIdentity_*` and the 36 sweep entries).
   - *The `emissive` Bxdf* (the fifth built-in: `color emittance`, default 1 1 1, connectable, one `uniform_edf` component, no lobe) is the vehicle for emission: a pixel equals `emittance * Os` and no light changes it;
     under `classic` it follows IR-026.
   - *Hand-off.* `OrTransportServices` and `OrTransportFilm` are the tables spec 064 extended (integrator interface 2.2.0: `layout`, `filter` and `deepOutput` after `writeSamples`; the commit is the Hiders' host's, `IHiderHost::commitBucket`, and not a member of the film table; gotcha 61); spec 062 (the environment light) takes the measure table and
     `misContract.h`. The film given to `render` today is a staging buffer; the hider writes the fragments or the hit.
   - *Known and recorded.* The cost: direct peak RSS is 2.0 (reyes), 2.4 (zbuffer) and 3.0 (raytrace) times its classic run on the gate scenes (5.7, 7.3 and 5.8 before the converge fix: every tree-field key and resolve chunk took a 1 MB zone page, now `memoryNewPageExact` and a per-hider scratch; `validation.md` Phase 10; the rest is the cells' frame-wide tree fields). The secondary-hit rows
     compare with the plane's closed form again (GitHub #362 was fixed on master; the `environment()` row takes 64 x 64 samples). The zbuffer matte branch keeps its depth and writes colour (0, 0, 0) since GitHub #364 (and alpha 0 since GitHub #367: its coverage is 0 where a matte sample owns the pixel). No bounce,
     no ambient, no solar cone (notices). `Direct_DocPaths` reads `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md` against the headers and the contracts (24 mutants); the `_moved` list of the existing tests it names is hard-coded.

57. **RIB strings have RISpec 3.2's escapes, in `common/ribString.{h,cpp}`, and `ribOut` writes every string through `ribQuoted` (GitHub #370).** `ribDecodeString` (the reader: `rib.l`'s string rule and the `ReadArchive` file name) decodes `\n \r \t \b \f \\ \"`, `\ddd` (one to three octal digits, masked to a byte; `\0` is dropped, a C string has no NUL), a backslash and a newline (nothing) and a backslash before any other character (that character); `ribEncodeString`/`ribQuoted` (the writer) escape `" \ \n \t \r \b \f`, write any other byte below 0x20 and 0x7f as `\ooo` and leave bytes from 0x80 on as they are. They are **not** `osProcessEscapes` (`common/os.h`), which the RSL lexers (`rslo.l`, `sloLoader.cpp`) and `ifexpr.l` use and which decodes four escapes only: it must not change, because compiled shader bytes depend on it (`Shaders_BytesUnchanged`, `Compiler_Bytes137`). A new `out("...\"%s\"...")` in `ribOut.cpp` takes `ribQuoted(x).c_str()` with `%s`, never a quoted `%s`. The visible change: a backslash before any other character is dropped, so a Windows path must be written `"C:\\dir"`. `RibStringEscapes_*` (`-L rib_parse`).

58. **The hiders' frame value: a per-frame, immutable copy of the options, installed by the renderer core (spec 063, GitHub #344).** `CHiderFrameValue` (`src/ri/hiders/hiderFrameValue.h`, a trivially copyable aggregate in the global namespace) holds 35 early members (the options and raster window, the bucket grid, the scene pointers) and 3 late ones (`worldBmin`, `worldBmax`, `allLights`); `hiderFrameValue()` is an inline accessor that never returns null (all zero outside a frame). It is installed by `beginHiderFrame()` in `CRenderer::beginFrame()` directly after `beginFrameParams()` (so after `beginDisplays()`, which writes the last of the early members, and before the first hider is built; a refused and an aborted frame install it too), completed by `completeHiderFrame()` in `renderFrame()` after the emitter resolve, and cleared by `endHiderFrame()` in `endFrame()` on every path; the three functions are the only writers of `detail::hiderFrameSlot` (`HiderFrame_MovedNames` fails on any other file naming it). The value is installed while the hiders are destroyed, so a destructor may read it (`HiderFrame_Lifetime`). **The `CRenderer` statics stay** (the renderer core and the other domains read them; the value is a copy): a change to one of the 45 must also change its copy, and `HiderFrame_EqualsCore` compares them at the constructor, `prepareToRender()`, the loop and the destructor. Seven more moved members (`pixelXsamples`/`pixelYsamples` as `fp.sampling.nx`/`ny`, `imagePlane`, `invImagePlane`, `dSampledx`, `dSampledy`, `projection`) are read from `FrameParams` through a `const openrender::FrameParams &fp` bound once per function or grid, never inside a per-vertex or per-sample loop (gotcha 26: keep each expression, operand order, cast and number of reads). Where `-Wbitwise-instead-of-logical` fires on an opacity chain of `|` (an inline call is not a static load to the compiler), cast the first operand, `(int)(...) | (...)`. What the value does **not** hold, which spec 064 took (the host and the film, gotcha 61): the film's channel layout (`sampleDefaults`, `compChannelOrder`, `nonCompChannelOrder`, `sampleOrder`, `numExtra*Channels`), the pixel filter, work dispatch and commit (`CJob`, `dispatchJob`, `commit`), the `-P:N` send, the deep-shadow output and `raytracingFlags`; DB-011 is Resolved by spec 064 (no allowlist line). `libRIBVector` holds its own slot, never installed and never read. The generated `stochasticPrimitives.h` writes `hiderFrameValue().depthFilter` (its source is `src/precomp/precomp.cpp:398`; the raw reference and the hash in `tests/direct/fixtures` moved with it, approved). No image, file or hash changed (the byte oracle). Tests: `-L '^hider_frame$'` and the two `HiderFrame_MovedNames*` of `-L architecture`.

59. **The machine interface: a stream written under one lock, a process cancel flag, an exit-status table and three schema files (spec 067, GitHub #349).** `orender --events <dest>`, `orender --capabilities [--json]` and `sloinfo --json` write JSON that a program reads; the guide is `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`, the schema files are `DEVNOTES_DETAILS/machine-interface/{events,capabilities,sloinfo}.schema.json`, schema version 1.0.0 for `orender` (the events and the capabilities report) and 1.1.0 for `sloinfo` since GitHub #405 (one number per program, written in `schema` of every object and in the title of each file).
   - *The stream.* `CEventStream` (`src/orender/eventStream.{h,cpp}`) is allocated once and never destroyed: one mutex and one whole-line `write()` per event, SIGPIPE, SIGHUP and SIGINFO blocked in a thread that holds the lock (a closed reader ends in EPIPE and one line on stderr, never in the death of the process; macOS needs `F_SETNOSIGPIPE`), `flockfile(stderr)` held when the destination is `-`, and `RIE_STATS` and `RIE_PROGRESS` reports dropped before the lock is asked for (the statistics signal reports through the same path). A forked child writes nothing, so `-P:N` children have no events. Messages reach it through the Scene Interface's diagnostic observer (`ri/parse/diagnosticObserver.h`: the code, severity, text and RIB file and line the handler gets; the handler, `RiLastError` and the text on stderr are untouched), frames through the frame observer (`ri/render/frameObserver.h`, null by default, called only by `CRenderer`: `frame_begin` after the displays start, `progress` from any render thread, `stats` then `frame_end` on the main thread). A new event or field is a schema change: `MachineInterface_SchemaMutation` renames each required field in turn and `mi_schema` must refuse every copy.
   - *Counting.* `index` counts world blocks from 1 in the process and a block the `-f` range skips still takes its index (gaps are normal); `frame` is the `FrameBegin` number or null. The `stats` quantities come from `CStats::forEachQuantity` (`common/stats.cpp`; 64 required names, 11 optional ratios that are absent when their divisor is 0, `frame` or `session` scope each); `printStats()` is unchanged, `-t` prints nothing without `-x 3` and the event does not need it.
   - *Cancellation.* The cancel flag is `common/cancel.h` (`libRIBCommon`; `requestCancel` is async-signal-safe), not `HIDER_BREAK`, which `beginFrame()` clears. `installCancelHandlers()` runs for a render only (`clientport == 0 && !killservers`, after the `-r` branch and the standard-input check, before `runLocalServers`), a signal that was ignored stays ignored, the first `SIGINT` or `SIGTERM` stops the run at the next bucket, statement or frame boundary and the second ends the process with `_exit`. A cancelled frame has `frame_end` `cancelled`, its data files are not written and an unfinished deep shadow map is deleted. A `-c` child ignores both signals; its parent ends it. A shell script that starts `orender` with `&` makes it ignore `SIGINT` (POSIX), so a test sends signals from a program (`mi_driver`).
   - *Exit status.* The rows are `src/orender/exitStatus.h` (`OR_EXIT_STATUS_TABLE`: 0 success, 1 usage, 255 error, 130 interrupted, 143 terminated); `orender -h`, `man/orender.1` and the guide are compared with it by `MachineInterface_DocPaths` (its `_Mutation` run changes one status in a copy and must fail), and a test produced each row. A frame whose displays all failed reports one error and so ends with 255.
   - *Four changes with no option*, with the options absent every other image, file and hash equals the starting tree (the byte oracle): an unreadable RIB (damaged gzip) is a severe error and ends with 255, `SIGINT` and `SIGTERM` stop a render cleanly (130, 143), a PNG closed early is a valid file, and a deep shadow index has no undefined bytes.
   - *Rules for the tests.* `MachineInterface_DocPaths` reads only `man/`, the guide, the schema files and the help, never `specs/`, the site, `NEWS.md`, `ChangeLog.md` or `DEVNOTES.md`. macOS differences that a test absorbs: zlib reads a gzip damaged right after its header as an empty scene (the fixture `mi_damaged_gzip.h` is a real gzip with 8 bytes of 0xff in the middle) and `osAvailableCPUs()` returns -1 (a separate bug, so `threads` of `session` uses the same fallback as `COptions`).

60. **RSL 2.0 layer 1: structs are lowered to leaf variables, a resizable array is a header over per-execution memory, and the layer is recorded by a marker (spec 044, GitHub #83).**
   - *Levels.* `oshader -std=auto` compiles at the RSL 2.0 level when the preprocessed source holds a struct definition or a resizable local; `-std=rsl2` forces it and `-std=rsl1` forces the RSL 1 front end (a layer-1 construct is a parse error there). `struct` is a keyword and `->` a token at the RSL 2.0 level only, `.` is always the dot product, and `s->m` binds tighter than every infix operator. An RSL 1 source gives the same code at either level; it says language 2.0 only when it uses a statement beyond RISpec 3.2 (`b = a`, `a == b`, `a != b` on arrays, `float b[2] = a;`, a call of one of the six builtins `arraylength`, `capacity`, `resize`, `reserve`, `push`, `pop`; a user function of that name wins). A whole-array assignment, initialiser or comparison copies or compares every element at the RSL 1 level too (GitHub #405; a whole array against a non-array is an error in `==`, `!=` and assignment at both levels, `a = 2` and `x = a` included: spec 044 let `a = 2` through at RSL 2.0; RISpec 3.2 section 11.6, the RISpec 3.3 section 11 draft and the PRMan 14 notes), a uniform array given to a varying array formal is copied into a hidden varying array at both levels (GitHub #408, within RISpec 3.2, so no marker change); RSL 1 array indexes stay unchecked (GitHub #406).
   - *Structs.* A struct type is an object beside the `SLC_*` mask, scoped like a variable (a definition may stand wherever a function may, with the usual hiding, an identical repeat ignored). A struct value is lowered to one variable per leaf member, so the IR, the interpreter and the JIT see only basic variables and arrays: `==` needs no instruction (one comparison per leaf, joined with `and`), an array of structs is one array per leaf with the element index combined into the leaf's index (`chkindex`), and a struct formal is bound leaf by leaf with a copy-back for an `output`. A member is uniform unless declared `varying`; a struct has no storage of its own (`uniform S s;` is an error); every member has a constant default and every struct variable starts at its defaults each time its declaration runs. A constructor is `S("m", v, ...)` and must be spelled `S x = S("m", v);` for a local. Not accepted: a struct as a shader parameter or output, in a DSO prototype or as a DSO argument (GitHub #415), as a message value, a resizable struct member, `?:` on structs; layouts are not checked between separately compiled shaders (spec 046).
   - *Resizable arrays.* The slot of a `T a[]` local is a header of at most 32 bytes (`SArrayHeader`: data pointer, length, capacity, allocated, items per element, lanes) that `prepare()` zeroes; the data is a block from the thread's `threadMemory` (`env.memory` of `src/libshader/shading/arrayOps.h`), released when the shader execution ends, so nothing outlives an execution (`Rsl2_Memory_Render`: the peak zone memory after six frames equals that after one). Every instruction (`ra*`, `acopy`, `acmp`, `racmp`, `chk*`; `contracts/runtime-ops.md`) is one function of `arrayOps.cpp` called from the interpreter and from `.slo` code alike. The length is uniform whatever the element storage; a length change in a varying region on an array declared outside it is a compile error (declare the loop counter `uniform`); the lane count is the state's `numVertices`, derivative points included. The limit is `kMaxResizableLength` = 4096 (`src/common/rslArrayLimits.h`; the worst measured peak is a matrix array at the limit under a derivative shade, 215 MB over the 14 MB baseline). Checked accesses report once per shader and kind (`<shader>: array index <i> is outside [0, <n>)`, `pop of an empty array`, `array length <n> is not valid`, `is over the limit of 4096`, `cannot copy an array of length <n> to one of length <m>`) and the render goes on. A guard such as `i < arraylength(a) && a[i] != 0` evaluates both sides (RSL has no short-circuit): write a nested `if`.
   - *Formats and the marker.* Since GitHub #405 every object the compiler writes is `.rslo` format 2.1.0 (`#!version 2.1.0`, then `#!format 1.0` or `#!format 2.0`; the storage word `resizable`) or `.slo` format 2.3.0 (the node `openrender.shader.format`, the informational `openrender.shader.version` "2.3.0"). The marker is "2.0" when the object uses anything beyond RISpec 3.2 and "1.0" otherwise, whatever `-std` says; a loader reads "1.0" as an object with no marker (written before: RSL 1), with no warning. The minor only says that an oshader of that format or later compiled the object, and a newer minor of the same major loads with one warning (`formatVersionVerdict`, `src/common/formatVersion.h`); the marker is what refuses an object a renderer cannot run (five refusal texts, `contracts/diagnostics.md` section 5, now naming "RSL format 1.0 and 2.0", the same in the `.rslo` loader, the inspection parser, the `.slo` loader and `libRSLShade`). A pre-044 renderer cannot load these objects cleanly. `ShaderMetadata::languageVersion` carries it ("1.0" when absent); `sloinfo` prints it in every record and `sloinfo --json` always has it (the `sloinfo --json` schema 1.1.0). Compiler API 1.2.0 (GitHub #405: `languageVersion` is "1.0" or "2.0", never ""); 1.1.0: `OrRslcCapabilities::rsl2Layers` (bit 0 = layer 1) and the RSL2 bit of `compilableLanguages` are set because both formats run every construct.
   - *Repaired on the way.* A formal `name[]` followed by a comma (GitHub #421), a varying array initialiser with a binary expression that crashed `oshader` (#422) and a varying array of more than 255 floats per point in the interpreter (#423: `TArgument.numItems` and `varyingStep` are `int` now).
   - *Tests and rules.* `-L '^rsl2$'` (1659 tests). The probes are `tests/rsl2/shaders/*.sl2`, never `.sl` (`Compiler_NoNewShadowWarnings` compiles every `.sl` under `tests/`; the 138-shader counts do not move); `Rsl2_DocPaths` reads `DEVNOTES_DETAILS/RSL2_LAYER1.md` against the code, the contract and `docs/constraints/044-rsl2-structs-arrays.txt`, never a release file. The determinism sweep gains 24 entries (`DeterminismSweep_rsl2-*`: 4 scenes, 3 camera hiders, 2 formats). `-DOPENRENDER_044_RED_TESTS` is a leftover red-first switch of the build that changes no registration in the final tree. Found, filed and not fixed: #405 to #411 and #415. No `src/ri/hiders` file changed, no allowlist, domain-map or metrics line moved, `kRendererServicesVersion` is unchanged. See `DEVNOTES_DETAILS/RSL2_LAYER1.md`.


61. **The hider host and the film description: two slots with two writers, a non-virtual film accessor, a deep tile that begins and ends, and the statics stay (spec 064, GitHub #345).** The hiders ask the core through `IHiderHost` (`src/ri/hiders/hiderHost.h`: `nextWork`, `commitBucket`, `requirePrimaryVisibleRays`; `SHiderWorkUnit`, `SHiderBucketCommit`), implemented by `CCoreHiderHost` (`src/ri/render/rendererHost.cpp`), which forwards to `CRenderer::dispatchJob`, `CRenderer::commit` and, only with a `-P:N` client, `sendBucketDataChannels`, so the work, the bytes and the locks are the starting tree's. `hiderHost()` and `hiderFilm()` never return null (`NullHiderHost` and a static all-zero film outside a frame). The two slots (`detail::hiderHostSlot`, `detail::hiderFilmSlot`) are written only by `installHiderHost`/`uninstallHiderHost` (called by `beginHiderHost()` in `beginFrame()` after `beginHiderFrame()` and before the first hider, and `endHiderHost()` in `endFrame()` on every path) and by the test seam `installHiderHostForTest`/`uninstallHiderHostForTest`, all defined in `hiders/hiderHost.cpp` or `render/rendererHost.cpp` (`HiderHost_SlotWriters` fails on any other file naming a slot). **`hiderFilm()` is not a virtual member of the host** but an inline read of a never-null pointer, because its readers run per sample and per pixel: bind `const OrFilmLayout &`/`const OrFilmFilter &` once at the top of a function, and never call the host inside a per-sample, per-fragment, per-pixel or per-vertex loop. The film is `OrTransportFilm` at integrator interface 2.2.0 (`film.h`: `layout`, `filter`, `deepOutput` after `writeSamples`, read when `structSize` covers them; the layout and the filter in every film, `deepOutput` only in the hiders' film of a frame with a deep shadow file and NULL in the film passed to an integrator's `render`, which spec 050 may fill); `rendererFilm.cpp` builds it once per frame (`buildFrameFilm()`, views of the statics' arrays) and `attachFrameTransport()` fills the `OrIntegratorFrame` from the same description. The deep shadow tile is `beginTile` (takes the file's lock, answers the position, negative with no deep file) and `endTile` (writes, records the index entries, releases the lock; a failed write is one `CODE_SYSTEM` error, no index entry, the lock released). **The `CRenderer` statics stay** (the core and the other domains read them; the film and the host are built from them), and a change to one of the 23 moved names (clusters D layout, E filter, F work and commit, G send, H deep shadow, W ray flags; `HiderHost_MovedNames`) must also change what the host or the film hands out. The hiders include no `renderer.h` (`HiderHost_NoCoreSymbols`: `nm -u` over the hider objects); the allowlist holds no line, the Hiders metric is 0 and DB-011 is Resolved. `hiderHost.cpp` is compiled into `libRIBVector` and names no core symbol; `rendererHost.cpp` and `rendererFilm.cpp` are not. Phase 7 removed `render/rendererStatics.cpp` from the residual list (the compositor reads the film; `CPhotonMap(name, in, fromWorld, toWorld)` keeps the matrices and `write(NULL)` writes them; `dataLoad.cpp` gives the cache a bound of its own), so `ribvector-core-residual.txt` is empty and a reference to a core symbol from `libRIBVector` is a link failure. Not done: a core-free link of the hiders (spec 065, DB-023) and `deepOutput` in `render`'s film (spec 050). No image, file, socket byte or hash changed (the byte oracle, the recorded work and commit sequences, the `-P:N` transcript). Tests: `-L '^hider_host$'`, `-L '^hider_film$'` and `HiderHost_MovedNames*`, `HiderHost_SlotWriters*` of `-L architecture`. See `DEVNOTES_DETAILS/HIDER_HOST.md`.

## Active Technologies
- C++20, CMake ≥3.19; `libtiff`/`libpng` (mandatory), OpenEXR (optional,
  `HAVE_OPENEXR`-gated), in-tree RGBE codec — no new dependencies
  (018-multi-format-texture-decode)
- Storage: N/A — reads local image files, writes the existing baked-TIFF
  texture container unchanged (018-multi-format-texture-decode)
- C++20, CMake ≥3.19; `libtiff` only (existing, mandatory — no new
  dependency) (019-tilesource-extraction)
- Storage: N/A — reads existing baked-texture files; no new persistent
  state, no change to the baked-texture container format
  (019-tilesource-extraction)
- C++20, CMake ≥3.19; `libtiff` (existing, mandatory) + spec 018's
  `CImageInput`/`createImageInput()` — no new dependency
  (020-runtime-tile-paging)
- Storage: N/A for the in-memory path; the opt-in disk cache persists
  prepared textures as ordinary baked TIFF files (existing container
  format, unchanged) at a configurable cache root
  (020-runtime-tile-paging)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies — the float BSP
  kernel (`csgBoolean`) is retired in favor of geometry-owned spatial
  trimming (021-deferred-csg-evaluation)
- Storage: N/A — memory only: a shared, immutable CSG definition per solid
  plus per-instance state built on first use (021-deferred-csg-evaluation)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies — Shading reaches the
  renderer through `CRendererServices`, one new service (`getDSO`)
  (024-shading-services-routing)
- Storage: N/A — no new persistent state; services are process-wide,
  registered for the length of a `RiBegin`/`RiEnd` session
  (024-shading-services-routing)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies — Graphics State holds
  opaque `ShaderGroupRef`/`MapRef` handles, the parameter logic moves to
  Shading behind a hook, the channel registry moves to State
  (025-graphics-state-handles)
- Storage: N/A — memory only; no new persistent state
  (025-graphics-state-handles)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies — Texturing owns its cache
  in a per-frame `CTextureSystem`, Shading reaches it through `CRendererServices`,
  the RGBE codec moves to `libRIBCommon` (027-texture-system)
- Storage: N/A — memory only; no new persistent state (027-texture-system)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies — Graphics State owns the
  per-frame `FrameParams` and the `ICamera` the raytracer takes its rays from,
  Geometry owns the header-only motion evaluator `geometry/motion.h`
  (028-camera-and-motion-layer)
- Storage: N/A — memory only; no new persistent state
  (028-camera-and-motion-layer)
- C++20 and C17 (the public plug-in headers and the example driver are strict C17), CMake ≥3.19,
  `-Werror`; no new dependencies — a shared plug-in convention (`orplugin.h`), versioned display,
  shadeop, dlo and implicit interfaces, `libRIBShadeop`, the Procedures module
  (037-plugin-abi-semver)
- Storage: N/A — no new persistent state; the `plugin_abi` test references are captured files
  (037-plugin-abi-semver)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies — Shading's boundary is the versioned
  `CRendererServices` 2.0.0 (`getAttribute`, `getMessage`, `getMatrix`, `tracer()`) plus `ITracer`
  and `ShaderGlobals`, with a contract test double and a standalone link stub
  (026-shading-contract-v2)
- Storage: N/A — memory only; the trace-request replay under `tests/shading_contract/replay/` is a
  recorded file (026-shading-contract-v2)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies — the Scene Interface owns its services and is built without the
  renderer core (`CDeclarations` in Graphics State, `CRiStandardSession`, explicit context installation, named
  back-ends), the shader compiler owns its builtin tables, and the JIT calls DSO shadeop operands
  (038-scene-interface-untangle)
- Storage: N/A — memory only; the characterization references under `tests/**/reference` and
  `src/libshader/tests/reference` are recorded files (038-scene-interface-untangle)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies: hiders own a `final` `CShadingContext` (`CHider`), implement
  `ITracer` and a Shading-owned `IShadingProducer`; Shading reaches the photon map through `IPhotonLookup` and the
  photon pass through `IIlluminationHook`; `shade()` consumes `ShaderGlobals` and an `IPointSource`;
  `libshader_shading` is self-contained (029-hider-shading-separation)
- Storage: N/A; memory only (029-hider-shading-separation)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies: `Interior`/`Exterior` volume shaders run per ray segment for every
  surface through `shadeVolumeSegments()` and the `CSegmentBundle` base of the three Shading bundles; no interface change
  (056-volume-shader-segments)
- Storage: N/A; memory only (056-volume-shader-segments)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies: the irradiance cache and the photon map are passive Texturing stores
  (`CIrradianceCache`, `CPhotonStore`), Shading does the cache step (`libshader::irradianceLookup`, `IIrradianceSampler`,
  `photonMapAccess.h`) with `kRendererServicesVersion` 2.2.0, the data viewer owns the adapters, and every record and photon carries
  a key for spec 040 (032-gi-cache-split)
- Storage: N/A; memory only; the `tests/gi_split/reference` recordings are files (032-gi-cache-split)
- C++20 and C17 (the registration headers `hiderAbi.h`, `integratorAbi.h` and `capability.h` are strict C17), CMake ≥3.19,
  `-Werror`; no new dependencies: the hider and integrator registries over `common/kindRegistry.h`, the Transport domain
  (`src/ri/transport/`), the `Integrator` statement, the renderer core's `frameTransport()` slot (030-hider-and-integrator-registry)
- Storage: N/A; memory only (030-hider-and-integrator-registry)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies: Geometry-owned `IDicer`, `IRayContext` and `IObjectSink`, a per-frame `CGeometryFrame`, Reyes on `FrameParams`, one
  `LensModel::circleOfConfusion` (031-geometry-hider-agnostic)
- Storage: N/A; memory only (031-geometry-hider-agnostic)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies: `ShadingSystem`, `IShaderBackend` and `ShaderGroupBuilder` in `libshader/shading`, services 2.4.0, the metadata
  API in `libRSLInfo` (033-shading-system-backends)
- Storage: N/A; memory only (033-shading-system-backends)
- C++20, CMake ≥3.19, `-Werror`; no new dependencies: the photon store and the irradiance cache are deterministic (a claim under the store's lock, a canonical photon order, no lookup memo; a
  read-only fixed part, a Shading batch scope, a canonical commit, a pending-only `-P:N` wire), the accept value is a hash (`common/giHash.h`) and the sampler draws by index from a copy of the
  bound sub-stream; `kRendererServicesVersion` 2.5.0 (040-gi-determinism)
- Storage: N/A; memory only; the `tests/gi_split/reference` and `tests/gi_determinism` recordings are files (040-gi-determinism)
- C++20, CMake ≥3.19, `-Werror`; optional OpenImageIO ≥ 3.0 (`OPENRENDER_ENABLE_OIIO`, off by default): the Image I/O utility library `libRIBImageIO`
  (`orimageio::Reader`, `TiledTiffWriter`, `ScanlineWriter`), the `COiioImageInput` decode adapter, the `COiioBakeSink` bake writer and the `oiio` display driver
  (048-oiio-image-io)
- Storage: N/A; the legacy bake hashes and the `tests/unit/imageio/fixtures` references are recorded files (048-oiio-image-io)

- C++20, CMake ≥3.19, `-Werror`; no new dependencies: `AreaLightSource` binds its block's geometry as the emitter through an identity on the attributes and a Geometry-owned
  per-frame emitter registry (`CEmitterRegistry`, `CEmitterSet::sample`), the light shader runs once per sample over a composite varying table (`iterateBoundAreaLight`) and
  the renderer scales by `V / (n p_A)`; `kRendererServicesVersion` 2.6.0 (`ITracer::occluded`, `IAreaLightSampler`) (057-area-light-geometry)
- Storage: N/A; memory only; the probe and scene references are generated files (`specs/057-area-light-geometry/tools/gen_scenes.py`) (057-area-light-geometry)

- C++20 and C17 (`closureAbi.h` and `bxdfAbi.h` are strict C17), CMake ≥3.19, `-Werror`; no new dependencies: the closure tree and registry, the BSDF table and its
  math, `closuremode` (the plan, the step, the lighting gate, `IClosureConsumer`) and the `Bxdf` statement with four built-ins, all in `libshader/closures`
  (`libRSLRuntime`); closure ABI 1.0.0, Bxdf interface 1.0.0 (035-closure-tree-bsdf)
- Storage: N/A; memory only; the sweep scenes are generated files (`specs/035-closure-tree-bsdf/tools/gen_scenes.py`) (035-closure-tree-bsdf)

- C++20, CMake >=3.19, `-Werror`; no new dependencies: the raytrace hider shades its camera hits on REYES grids (`CCellShader`, `CCellLayout`, `CCellDicer`; one shading per (cell, time stratum) through `CHider::shadeGridStratum`),
  `Option "shadingrate" "camerahits"`, one per-frame "static for shading" value (`frameShadingTime()`) and 17 time strata on reyes and on the cells (054-shading-rate-all-hiders)
- Storage: N/A; memory only; the oracle records and the line-up are spec-local files (054-shading-rate-all-hiders)

- C++20 and C17 (`RSLCompile.h` is strict C17), CMake >=3.19, `-Werror`; no new dependencies: `libRSLCompile` (the public C API and C++20 wrapper over the compiler, one internal compile lock, the `rslc`
  parser prefix and an export list, failure as a value, compile-time metadata), `oshader` as a front end over it, the installed package and the out-of-tree consumer (043-compiler-library)
- Storage: N/A; memory only (the `oshader` transcript and help references and the 137-shader byte references are recorded files) (043-compiler-library)

- C++20, CMake ≥3.19, `-Werror`; no new dependencies: the shader compiler checks `illuminance`, `illuminate`, `solar` and the shader-type builtin masks at code generation, ConstFold, CSE, LICM and UniformLifting share
  `irOperandOutputs()`, Shading keeps each light's `Ol` (`CShadedLight::savedOl`) and starts every light with `L` = 0, `Cl` = 0, `Ol` = 1, `illuminance` runs in volume shaders; no services, format or `op_*` step (059-light-globals-in-blocks)
- Storage: N/A; memory only; the probe scenes are generated files (`specs/059-light-globals-in-blocks/tools/gen_scenes.py`) (059-light-globals-in-blocks)
- C++20 and C17 (`bxdfAbi.h` stays strict C17), CMake >=3.19, `-Werror`; no new dependencies: `Pattern` nodes and `"reference <type> <name>" ["handle:output"]` parameters, a `CShaderGroup` (a terminal behind a
  `CShaderNetwork`) built by `ShaderGroupBuilder`, `CShadingContext::runShaderNetwork` (a private copy of the globals, the nesting-safe `LightingGate`, lazy nodes), Bxdf interface 1.1.0 (`connectable`, `buildPoint`)
  with per-point values; `kRendererServicesVersion` stays 2.8.0 (034-pattern-bxdf-networks)
- Storage: N/A; memory only; the probe, parity and sweep scenes are generated files (`specs/034-pattern-bxdf-networks/tools/gen_scenes.py`) (034-pattern-bxdf-networks)

- C++20, CMake ≥3.19, `-Werror`; no new dependencies: the producer states each batch's origin (`libshader::BatchOrigin`: camera visibility, traced ray, displacement) to `classifyShading()`, which has no hider-kind
  input, so every camera-visible batch is `Camera` on every hider; `kRendererServicesVersion` 2.9.0 (058-camera-ray-type)
- Storage: N/A; memory only; the oracle and sweep records of the spec are recorded files (`specs/058-camera-ray-type/oracle/`) (058-camera-ray-type)
- C++20, CMake >=3.19, `-Werror`; no new dependencies: one traced `shadow()` from every shader type (`libshader::shadowEndpoints`, `CShadedLight::distant`), a defined `L` inside `solar`, `shadow()`'s whole parameter set and four-point form, the deprecation warnings, the `timeGlobals` static-frame decision (`.slo` format 2.2.0),
  one texture-system family per kind and `MakeShadow` reading tiled TIFFs by content; `kRendererServicesVersion` stays 2.8.0 (060-shadow-consistency)
- Storage: N/A; memory only; the probe scenes are generated files (`specs/060-shadow-consistency/tools/gen_scenes.py`) (060-shadow-consistency)
- C++20 and C17 (`lightAbi.h` is strict C17), CMake >=3.19, `-Werror`; no new dependencies: the light service (`CLightService`, one per hider thread, `src/libshader/lights/`) over a registered table of ten light kinds
  (light ABI 1.0.0), a classic adapter over `iterateLights`' shared helpers, the bound light and its emission, visibility queries, sites `0xFF30` to `0xFF3F`; inert without a consumer (041-light-service)
- Storage: N/A; memory only; the scenes of `tests/lights/scenes` are generated files (`specs/041-light-service/tools/gen_scenes.py`) (041-light-service)
- C++20 and C17 (`integratorAbi.h`, `lightAbi.h` stay strict C17), CMake >=3.19, `-Werror`; no new dependencies: `Integrator "direct"` (integrator interface 2.1.0: the `render` slot, `OrRenderWork`, `OrTransportFilm`, the transport services),
  deferred lighting on reyes and zbuffer (the capture consumer, the pin, `CTreeField`, the corner rule, the bucket resolve) and per-hit lighting on raytrace, MIS (`misContract.h`, light ABI 1.1.0 `evalDirect`, `IAreaLightSampler::intersectEmitters`
  in `kRendererServicesVersion` 2.10.0), the `emissive` Bxdf and the `surfacefallback` token; inert under `classic` (042-direct-integrator)
- Storage: N/A; memory only; the scenes of `tests/direct` are generated files (`specs/042-direct-integrator/tools/gen_scenes.py`) (042-direct-integrator)

- C++20 and C17 (`RSLShade.h` is strict C17), CMake >=3.19, `-Werror`; no new dependencies: `libRSLShade`, the shading runtime library (a C API and a C++20 wrapper over sessions, loaded shaders, instances,
  scenes and batches, built on `libRSLRuntime` with private copies of State and Texturing, host services, interpreter and JIT), and 14 engine changes (a thread-local services override, a reference-counted arena with a
  lock, buffer loads into a JITDylib each, engine text as records) (052-shading-runtime-library)
- Storage: N/A; memory only; the byte oracle records (`specs/052-shading-runtime-library/oracle/`) are recorded files (052-shading-runtime-library)

- C++20, CMake >=3.19, `-Werror`; no new dependencies: RSL 2.0 layer 1 in `libRSLCompile` and the engine (struct types lowered to leaf variables, `->` and the constructor, resizable arrays as a header over per-execution memory with six builtins and a limit of 4096, checked array accesses, `.rslo` format 2.1.0, `.slo` format 2.3.0, the language marker, compiler API 1.1.0) (044-rsl2-structs-arrays)
- Storage: N/A; memory only; the probe, sweep and parity scenes are generated files (`specs/044-rsl2-structs-arrays/tools/gen_scenes.py`) (044-rsl2-structs-arrays)

## Recent Changes
- 064-hider-host-interface: the hider host and the film description (GitHub #345): the hiders ask the renderer core for their next bucket or photon bundle, their bucket commits (and the `-P:N` send) and their primary-visible-ray flag through `IHiderHost` (`src/ri/hiders/hiderHost.h`, implemented in `render/rendererHost.cpp`), and read the channel layout, the pixel filter and the deep shadow tile writer from an extended `OrTransportFilm` (integrator interface 2.2.0: `OrFilmLayout`, `OrFilmFilter` and `OrFilmDeepOutput` after `writeSamples`, read when `structSize` covers them; `deepOutput` NULL in the film `render` is given). 23 `CRenderer` names are no longer read by a hider, no hider includes `renderer.h`, the allowlist holds no line (49 deleted), the Hiders metric is 0 and DB-011 is Resolved; `render/rendererStatics.cpp` left `libRIBVector` and the residual list, which is empty. The `CRenderer` statics stay for the other readers. Every image, file, socket byte and hash equals the starting tree (the byte oracle, the recorded work and commit sequences and the `-P:N` transcript); no threshold widened, no reference re-captured, and the existing tests that moved are listed, each approved, in `specs/064-hider-host-interface/validation.md`. Not done: a core-free link of the hiders (spec 065) and `deepOutput` in the film `render` receives (spec 050). `-L '^hider_host$'` has 15 tests and `-L '^hider_film$'` 8. See `specs/064-hider-host-interface/`, `DEVNOTES_DETAILS/HIDER_HOST.md` and gotcha 61.
- 044-rsl2-structs-arrays: RSL 2.0 layer 1 compiles (GitHub #83, with #421, #422 and #423): struct definitions (members uniform unless `varying`, constant defaults, the constructor `S("m", v)`, `->` at any depth, assignment, `==` and `!=`, formals, returns, arrays of structs) and resizable arrays (`T a[]`, `T a[n]`, `T a[] = {...}`, `arraylength`, `capacity`, `resize`, `reserve`, `push`, `pop`, up to 4096 elements; basic types and structs), under `.rslo` and `.slo`, in every shader type and through `libRSLShade`, with checked array accesses (one message per shader and kind) and whole-array `=`, `==`, `!=` (an extension of RISpec 3.2 section 11.6). Class shaders, methods, struct member functions, inheritance, `this`, `::` and `private` are refused by name (spec 045). `.rslo` format 2.1.0, `.slo` format 2.3.0 and the language marker only in an object that uses the layer, a newer minor loads with a warning, compiler API 1.1.0. Three defects repaired on the way (#421, #422, #423). With no layer-1 construct every image, file, hash and shader byte equals the starting tree (the byte oracle, the 138 shaders and the 1067 base sweep entries); the sweep gains 24 entries; no threshold widened, no reference re-captured, no `src/ri/hiders` file touched, no services step, and no allowlist line. Filed and open: #405 to #411, #415. See `specs/044-rsl2-structs-arrays/` and gotcha 60.
- 067-machine-interface: a machine interface for `orender` and `sloinfo` (GitHub #349): `orender --events <dest>` (`-`, `fd:N` or a file) writes JSON Lines (`session`, `frame_begin`, `progress`, `stats` with every quantity of the end-of-frame statistics, `diagnostic` for every message the error handler gets, `frame_end` with its status and outputs, `session_end` with the exit status), `orender --capabilities [--json]` reports the build (JIT, LLVM, OIIO and OpenEXR versions, shader formats, hiders, integrators, Bxdfs with parameters, display drivers, search paths, interface versions) and `sloinfo --json` describes compiled shaders; three schema files with schema version 1.0.0 and a guide, `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`. The exit statuses are a table (0, 1, 255, 130, 143), `SIGINT` and `SIGTERM` stop a render cleanly. Four changes with no option (an unreadable RIB exits 255, a cancelled render exits 130 or 143, a PNG closed early is valid, a deep shadow index has no undefined bytes) and one more of the same kind (a frame whose displays all failed reports an error and exits 255); every image, file and hash of a render without the options equals the starting tree (the byte oracle). No services, format or `op_*` step; no allowlist, residual or metrics line changed. `-L '^machine_interface$'` has 66 tests. See `specs/067-machine-interface/` and gotcha 59.
- 042-direct-integrator: `Integrator "direct"` (the milestone): direct lighting of `Bxdf` objects on reyes, zbuffer and raytrace, at every visibility sample (D20: geometry per hit, material per cell, lighting per sample; reyes and zbuffer defer
  the lighting to the end of the bucket through a pin, a tree field and a corner rule), with next-event estimation and MIS (power heuristic, `evalDirect`, the emitter query), `lightsamples`, the `emissive` Bxdf, presence and holdout (a full holdout
  is a matte hit on every hider, `camerahits` `hits` too), the `surfacefallback` token (`emission`, `hybrid`, `error`) and notices for what it does not light. Integrator interface 2.1.0, light ABI 1.1.0, `kRendererServicesVersion` 2.10.0, closure consumer
  amendments (`Os`, `Ci`, `Oi`, `wantsOutput`), `SamplePointScope`, `closureTreeBlend`, `closureTreeHasTransparent`. With `classic` every image, file, hash and shader byte equals the starting tree (the byte oracle, 1144 scenes, macOS and Linux). The determinism
  sweep is 1064 entries (36 new). No threshold widened, no reference re-captured; the existing tests that moved are listed in `DIRECT_INTEGRATOR.md` section 16. #362 (the sampler draws ignored `indexBase`) was fixed on master and merged in; the secondary-hit rows are closed forms again. Cost: peak RSS 2.0 (reyes), 2.4 (zbuffer) and 3.0 (raytrace) times classic's after the page-size fix (`validation.md`, Phase 10). See `specs/042-direct-integrator/` and `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md`.
- 052-shading-runtime-library: `libRSLShade`, the shading runtime library (GitHub #92): a host with no renderer creates a session, loads `.rslo` and `.slo` shaders from buffers, sets parameters, builds a scene of
  classic lights, evaluates a batch and reads named outputs, with its own answers to `attribute()`, `option()`, `rendererinfo()`, named spaces and textures, interpreter and JIT, several sessions at once. C API
  `RSLShade.h` 1.0.0 (strict C17) and `RSLShade.hpp`; shared only; `openRender::RSLShade`; links `libRSLRuntime`, never `libRSLInfo`; private, hidden copies of the State and Texturing sources. Fourteen engine
  changes (E1 to E13 and T1: a thread-local services override, a reference-counted arena with a lock, buffer loads into a JITDylib per `.slo`, a `ShadingSystem` that adopts a description, per-call engine text as
  records, the fix for a leak of `varyingSizes` per `.slo` load, a provided-image hook for textures), each unreachable from the renderer or a lock only: with the library built and unused every image, file, hash and shader byte
  equals the starting tree (the byte oracle, 1144 scenes, and the 3484-test everyday run and 1028-entry sweep, on macOS and Linux; the Linux everyday run keeps its one known failure). Every library session must be
  destroyed before `RiBegin` (O-11). `kRendererServicesVersion` stays 2.9.0; no allowlist line, `domain-map.txt` or `metrics-baseline.txt` change. Not offered in 1.0: area lights, rays, GI, closures. Filed and open: #330 (a `.slo` with a `texture3d()` default crashes at bind), #331 (`pow()` of a negative base
  differs between formats), #332 (the JIT's `transform()` with a string variable as the space), #333 (a uniform `transform()` in a moving space), #334 (the log's first-use race), #335 (`texture.cpp`'s counters). See
  `specs/052-shading-runtime-library/` and `DEVNOTES_DETAILS/SHADING_LIBRARY.md`.
- 041-light-service: the light service (GitHub #80): `CLightService`, one per hider thread, answers batched direct-light and emission queries for every kind of light through a registered table (light ABI 1.0.0;
  point, spot, distant, rect, sphere, environment, mesh, the `classic` adapter that runs an RSL light with the state restored, the `boundarea` kind for `AreaLightSource`, `rsl2` refused), each density with a measure,
  a visibility query that never answers an unsampled shadow as exact, keyed sites `0xFF30` to `0xFF3F`, and a seam for tests. `iterateLights` became shared helpers with the same output. Inert without a consumer
  (spec 042): the byte oracle (1144 scenes), the default determinism set (172) and the sweep (1028) equal their baselines; no threshold widened, no reference re-captured, no services, format or `op_*` step.
  Filed and open: #325, #326, #327, #328, #329; #294 is fixed (`LightBound_MovingDefault294`). See `specs/041-light-service/`, gotcha 54.
- 034-pattern-bxdf-networks: `Pattern "shader" "handle"` and `"reference <type> <name>" ["handle:output"]` parameters (issue #40): a node is a surface shader whose `output` parameters are its results; a `Surface`, `Displacement`, `Bxdf` or
  `Pattern` that reads one becomes a `CShaderGroup` (the terminal behind a `CShaderNetwork`), built by `ShaderGroupBuilder` after checks that run before any key. A reference resolves at its own statement; a refusal binds, defines and
  keys nothing. The nodes a shader reads run once per batch in dependency order, each behind the lighting gate over a private copy of the standard globals, lazily, `.rslo`, `.slo` and mixed, under every camera hider; a node's parameter
  default in a moving named space follows the shutter (#285). Bxdf interface 1.1.0 (`connectable`, `buildPoint`): the four built-ins take per-point values, clamped per point with one warning per parameter per frame; the nodes run only with a
  consumer installed. With no `Pattern` and no `reference` every image, file, key and shader byte is identical to the starting tree (the byte oracle: 1038 scenes on macOS and on Linux, 948 sweep entries). `kRendererServicesVersion`
  2.8.0, the closure ABI, `.rslo` and `.slo` unchanged. DB-018 narrowed (`getmessage`/`setmessage` across layers needs a later spec); filed and open: #296 (a `.slo` shader reads `ncomps` past its four-byte buffer). See `specs/034-pattern-bxdf-networks/`.
- 060-shadow-consistency: one traced `shadow()` for every shader type (GitHub #286, folding #276, #274, #148, #104, #256 and #265; #271 for its shadow half only). A traced `shadow("raytrace", P)` runs from its argument point to the light's position in a light, in a surface or a volume shader inside
  `illuminance` (the end is `Ps + L`; past the world bound for a distant light, the sampled emitter for a bound area light), and answers 0 with a warning once outside every light state; both backends call `libshader::shadowEndpoints` (`shadowLightState()` is gone). `solar` has a defined `L` length and cone. The traced form
  accepts every Table 15.2 and `transmission()` parameter, ignores the call's `"bias"` (`Attribute "trace" "bias"` applies), and has a four-point form; `"shadow"` and `"sampleBase"` are deprecated (a warning once per shader) and `oshader` warns for a traced call outside `illuminance` in a non-light shader.
  A frame whose only time-carrying shaders call `shadow()`, `environment()`, `transmission()` or `visibility()` is static for shading (`CAttributes::timeGlobals`; `.slo` format 2.2.0 with the node `openrender.shader.timeglobals`); the `.rslo` and `.slo` of such shaders keep their bytes. The texture system keeps one family per kind (#104), `MakeShadow` reads the
  tiled TIFF a depth display bakes and a TIFF depth file under any name (#256, #265), a failed read writes nothing. `jit_pl_envshadow_probe` (re-captured) and `cl_gate_probe` call the traced form where it traces; #148 was verified fixed by `ba7a51ca`. `kRendererServicesVersion` stays 2.8.0. Moved references, one by one with approval: the trace
  replay, `jit_pl_envshadow_probe`, `ShaderFormat_Precedence`'s format text and the test expectations named in the spec's validation. The determinism sweep is 995 entries (80 new). Filed and open: #271 (the `L`/`Cl`/`Ol` half), #279, #174, #172, #295; #297 (the one-channel texture over-read behind the JitPL envshadow flake) was fixed on master and merged in. See `specs/060-shadow-consistency/`.
- 058-camera-ray-type: the camera ray type is stated at the source (GitHub #267): the producer (`CHider::shadeSurface`) states why each batch exists, `libshader::BatchOrigin` (camera visibility, traced ray, displacement, none), and
  `classifyShading()` reads it, with no input that names the hider or the shape (`ShadingSituation::rasterHider` is gone). Every batch shaded because the camera sees it is `Camera`: a REYES or z-buffer grid or point set, a raytrace cell
  and a raytrace per-hit camera hit alike (it was `None` for the rasterised ones); `None` means no ray (a displacement pass, the imager, a bare execution). The two `shade()` tests `rayType == None || rayType == Camera` are `rayType == Camera`.
  `kRendererServicesVersion` 2.9.0 (breaking within 2.x; no member, field or enumerator changed, `RayType::None` stays 0). No image, data file or hash changed: the byte oracle (1038 scenes, macOS and Linux) and the 915-entry determinism sweep
  equal their baselines, no threshold widened, no reference re-captured. The tests: `ShadingContract_OriginClassification`, the `ShadingContract_CameraRayType_*` matrix (reyes, zbuffer, raytrace cells and hits, cells under the JIT, reyes at -t:4;
  11 scenes x 3 shading rates), `ClosureMode_RayType_raytrace-cells` and `CameraRayType_SourceScan` (label `camera_ray_type`, 10 tests); five approved expectation edits (`None` to `Camera`) in the shading-contract and closure tests. Spec 035's
  interim rule for a camera hit's ray type is retired. See `specs/058-camera-ray-type/`.
- 059-light-globals-in-blocks: `L`, `Cl` and `Ol` in light blocks (a follow-up of #236): `Ol` is 1 before each light at the five run sites and is kept per light and seen on that light's `illuminance` pass
  (`CShadedLight::savedOl`; the parameter layout and every old `.slo` are untouched); an atmosphere starts with `L`, `Cl`, `Ol` at 0; `illuminance` runs in `Interior`, `Exterior` and `Atmosphere` shaders (an extension beyond RISpec 3.2, with
  `ambient`, `diffuse`, `specular`, `phong`, `clearlighting` and `lightsource` valid there, and `Du`, `Dv`, `Deriv` valid in lights); the interpreter's category-and-cone `illuminance` honours its category. The compiler refuses a misplaced
  `illuminance`, `illuminate`, `solar` or builtin, and a function reading a global its shader type lacks, at code generation (the dead check is replaced); the emitter fails loudly for a malformed `illuminance`. ConstFold, CSE and LICM were unsound around light
  loops and operand-written outputs: they now share `irOperandOutputs()`, treat the light constructs and `gather` as boundaries, balance `else`, and LICM hoists loop-invariant pure instructions. 49 shaders' bytes moved (27 shipped; `brushedmetal` and `cel`
  now honour `__nonspecular` and `__nondiffuse`), their macOS references re-captured one by one, every image and data file byte-identical to the starting tree. No services, `.rslo`/`.slo` format or `op_*` step. The determinism sweep is 915 entries (68 new).
  GitHub #126 does not reproduce (closed on GitHub). Filed and untouched: #271 (no diagnostic for a use outside a block), #273 (the light cache's `costheta` pointer comparison), #274 (`solar(axis, angle)` ignores its angle), #275 (the dead `rsl_illuminance_*`
  functions); #237 (a builtin whose operand does not resolve was skipped silently, in general) was fixed on master while 059 was open; 059 adds `illuminance`'s own checks. See `specs/059-light-globals-in-blocks/`.
- 043-compiler-library: the shader compiler is a library: `libRSLCompile` (formerly `libshader_compiler`, the old names for one release) with a public C API (`RSLCompile.h`,
  compiler API 1.0.0) and a C++20 wrapper; compile from a path or memory to a path or memory, failure as a value (no `exit`, no stdout or stderr, no environment), diagnostics as records whose text is
  `oshader`'s line, language detection (RSL 2.0 is detected and refused), compile-time metadata equal to the readers', one internal compile lock, the `rslc` parser prefix and an export list so the
  library co-links with `libRSLRuntime` and `libRSLInfo`, a `.rslo`-only `libRSLCompile_static`, the installed package and `tests/rslcompile/consumer/`. `oshader` is a front end over the API
  (`-std=`, `--diagnostics=json`, exit status 2 for a preprocessor error, RISpec 3.2 Appendix B.4: a missing `#include` and `#error` now fail the compile, GitHub #206). The reference changes are the
  two named in FR-030 (`oshader_help.txt` and the two preprocessor-error cases of the `Oshader_Transcript` reference, on both platforms); no threshold was widened, no test disabled, and every `.rslo` and
  `.slo` of the 137 shaders is byte for byte what it was. See `specs/043-compiler-library/`.
- 054-shading-rate-all-hiders: `ShadingRate` is one control on every hider (GitHub #94). `Option "shadingrate" "string camerahits" ["cells"|"hits"]`: the raytrace hider shades a camera hit on the REYES grid of its surface (a cell, built once per surface by the surface's own
  `dice()` against a capture dicer, shaded once per (cell, time stratum) through `CHider::shadeGridStratum`, found by `hitParameters()` and interpolated), with the filter footprint `sqrt(ShadingRate)` pixels; `hits` is the legacy value for one release. A frame is "static for
  shading" or not (`frameShadingTime()`, decided once in the core: moving object, camera motion, a bound shader reading `time`, an unexpanded procedural) and a frame that is not is shaded at 17 time strata on reyes and on the cells, which fixes #196 (the reyes and raytrace
  emitter-motion probes agree to every printed digit); zbuffer keeps time 0 (RQ5). Parity (8 x 8 block metric): flatshade 2.73 to 2.16, aov 6.98 to 6.98 (bounded by #210), a pattern finer than a pixel 21.92 to 0.02. A mesh whose vertices carry motion keys is a `CObject`, not a `CSurface`: the decision asks `CObject::moving()` (Phase 7: a deforming patch mesh used to be decided static). A cell's grid includes vertices no camera ray sees, so a shader that traces from every point also traces inward from back-facing vertices to the ray-depth limit (the replay's 12 `gather()` requests became 5 million; REYES does the same). REYES motion costs 1.0 to 1.6 times as much (`perf-phase5.md`),
  the static raytrace test scene 1.13 s with the cell lookup's coherence cache (1.30 s before it, 3.64 s with `hits`) against REYES's 0.52 s. Services version unchanged. The default changed to `cells`: one reference was re-rendered (`Visual_teapot-motion-reyes`, `rerendered-references.md`), the probe scenes pin `hits`; the reyes images of the scenes that are not static for shading change
  (the strata) and zbuffer's none. Inert with `hits`: the oracle over 925 scenes. Filed and open: #210, #119, #278 (coordinate systems are taken at shutter open when a point is shaded at a later time), #279 (hidden and back-facing cell vertices trace to the ray-depth limit). The determinism sweep is 847 entries (785 on master, 62 new: the `cell-` entries). See `specs/054-shading-rate-all-hiders/`.
- 035-closure-tree-bsdf: the closure model and `closuremode`, the `Bxdf` statement (issue #41): an OSL-layout closure tree with a registry of eight
  built-ins, the BSDF table and its math (reciprocity and chi-square tested against the density, tolerances from the standard deviation, none widened),
  `Option`/`Attribute "shade" "closuremode"` (`color`, `both`, `closures`) through the four layers with the surface step, the lighting gate and
  `IClosureConsumer`, and `Bxdf "name" ["handle"]` with `diffuse`, `plastic`, `conductor` and `dielectric` (a registered table, typed parameters,
  `bxdfInstanceOf`, no instance key). Interim rules IR-017, IR-018 and IR-026 until specs 036, 041 and 042. Closure ABI 1.0.0 and Bxdf interface
  1.0.0; `kRendererServicesVersion` unchanged. With neither statement every image, file and hash is byte-identical to the starting tree; no threshold
  widened and no reference re-captured. The determinism sweep is 785 entries (24 new: 4 scenes x 3 hiders x 2 formats). Found on the way and
  already on master: #235 (SolidBegin/ObjectBegin did not save attributes), #236 (`shadow("raytrace")` read uninitialised light state), #269
  (ColorSamples read nRGB transposed); filed then: #267 (the ray type of a camera hit), which spec 058 addresses. See `specs/035-closure-tree-bsdf/`.
- 057-area-light-geometry: `AreaLightSource` binds the geometry created in its attribute block as the light's emitter (issue #152): a per-frame emitter registry in Geometry, an
  identity-only slot on the attributes, area sampling per primitive kind (polygons, meshes, subdivision surfaces, blobbies through their derived mesh; the quadrics; bilinear and bicubic patches, patch meshes and NURBS
  with trims, every drawn point tested against the trim; photon emission from bound lights), and a bound-light branch of `iterateLights` that runs the light shader once per sample
  with the sampled point's light-surface globals and scales `Cl` by `V / (n p_A)` on all three camera hiders, interpreter and JIT, identical at any thread count. `Option`/`Attribute
  "arealight"` (`samples`, `mode`); only objects with `Attribute "visibility" "int transmission" [1]` shadow a bound light. `quadlight.sl` and `spherelight.sl` are deprecated by
  header comments (bytes unchanged); the old and the new quad form differ by 4.45 on the 8 x 8 block metric (threshold 8). A failed light statement no longer leaves its instance key
  pending (`LightKey_NoLeakAcrossFailedLight`). `kRendererServicesVersion` 2.6.0. With no `AreaLightSource` every image is byte-identical to the starting tree; no threshold was widened and
  no reference re-captured. The determinism sweep is 761 entries (143 new). GitHub #126 (a JIT surface using `illuminance(P)` gathers no light) was listed as open here; it is closed on GitHub and does not reproduce (spec 059, research M1). See `specs/057-area-light-geometry/`.
- 048-oiio-image-io: an optional OpenImageIO backend for image input and output (`OPENRENDER_ENABLE_OIIO`, off by default; constitution 1.5.0 adds the Image I/O
  utility library `libRIBImageIO`). `Option "imageio" "backend"`, the per-call `"imageio"` parameter and `otexmake -imageio` select OpenImageIO to decode source images and to
  bake textures (tags and samples equal to the legacy bake, except 16-bit 3+ channel and 5+ channel textures, which the legacy writer keeps with a message); the `oiio` display
  driver writes TIFF, PNG, OpenEXR and RGBE with the legacy drivers' samples (display interface unchanged at 2.0.0); exactly one image of the install tree carries OIIO
  (`ImageIO_SingleCopy`); no colour conversion on read or write. The decode difference list (`D-*`, `IMAGE_IO.md`) is tested; with OIIO off no image, file or hash changed on either
  platform. vcpkg gets an `oiio` feature in its own install directory. One change of a legacy driver (FR-020's stated exception): a `"z"` display is quantized and dithered by the depth quantizer, per RISpec 3.2 (the shared `file_base`). Filed, not fixed: #171, #172, #174, #181, #183 to #189 (legacy RGBE cannot read RLE; the RGBE `rgba` output is garbled;
  otexmake exits 0 for undecodable sources; the legacy `file` driver writes 16-bit PNG byte-swapped; three legacy TIFF decode defects; the PNG-to-TIFF fallback; combined colour and depth quantizer; truncation versus rounding; an uninitialized channel quantizer; exposure on alpha). Closing validation of the merged tree (specs 033 and 040 merged into the branch, 2026-11-18): macOS OIIO off 1416 and OIIO on 1432 tests (master's everyday command `-LE 'determinism-sweep|gi_determinism_long'`), the 618-entry determinism sweep 618 of 618 on both builds, `-L architecture` 45 of 45 on both builds (allowlist and metrics baseline unchanged against master), `ImageIO_SingleCopy` passing (31 binaries, one copy of OpenImageIO), the byte-identity oracle (three renders and four `otexmake` outputs) identical to the starting tree on both builds, the legacy bake hashes 38 of 38 unchanged; Linux (Ubuntu 24.04, GCC 13 `-Werror`, shared OpenImageIO 3.1.14) OIIO off 1417 and OIIO on 1433 tests with the starting tree's failing set (#45 `TextureTile_RenderByteIdentical`; #163 `Registry_IntegratorImageIdentity` did not recur), the sweep 618 of 618 off and 617 of 618 on (the intermittent texture3d `bake3d` crash, #122, passed alone five times), the legacy bake hashes 38 of 38. The macOS `ShadingContract_RealAnswersInterp_Messages` and `ShadingContract_MessageRequests` tests crash intermittently (a `strcmp` on a dangling string in `CShadingContext::interpret`; spec 048 changes nothing under `src/libshader` or `tests/shading_contract`), see `validation.md` section 24.
- 040-gi-determinism: the photon map and the irradiance cache are deterministic: the same files and images across runs, at any thread count and under `-P:N`. Photon store: the claim and reset inside the
  store's lock (the intermittent `CPhotonHider` crash, #164), `delete[]` for `new[]` (#165), a canonical photon order and every byte of a `.gpm` defined (#163), no lookup memo (#160; the cost is #178's
  follow-up). Irradiance cache: the accept value is a hash of the call and the record, the sampler draws by index (`indirectdiffuse()` with the cache off now takes `samples` keyed directions), the cache
  is a read-only fixed part plus a Shading batch scope plus a canonical commit, and a `-P:N` server sends only the records it made, committed with each record's own K (#161). The thread pins of the GI
  scenes are removed, 36 GI sweep entries join the determinism sweep, the GI references were re-rendered once (the four images, the cache files, the loopback, the data scene, the trace replays, spec 039's
  occlusion golden). `kRendererServicesVersion` 2.5.0. Under the interpreter `indirectdiffuse()` traces no ray (#173); the M2 cache is 8 times as dense, so a cache reused at a fine shading rate costs
  about 2x per later frame (#179). No threshold widened; thresholds only lowered (see spec 040).
- 033-shading-system-backends: shader loading, caching and format precedence moved out of the renderer core into Shading behind `ShadingSystem` and `IShaderBackend`
  (`rslo` and `slo` backends; `CShader` is a backend-neutral description with an owned payload); the bind-time init moved into Shading (`getMatrix` phase Bind, #134); every binding is a group of one
  layer (`ShaderGroupBuilder`); `kRendererServicesVersion` 2.4.0 (`destBytes`, `getShaderName`: `op_lightsource_f` and `shadername(type)` reach the renderer only through the services); the shader-metadata
  API and `libRSLInfo` (`sloinfo` reads shaders through it only: `CONSUMER` 71 to 69); `libshader_shading` is `libRSLRuntime` and `libshader_runtime` is `libRSLInfo`, the old names resolving for one
  release. DB-007 Resolved, DB-018 and DB-024 narrowed; no image, reference or threshold changed on either platform. #167 was recorded as a known limitation then and has been fixed since.
- 031-geometry-hider-agnostic: Geometry names neither the hiders nor Shading: `IRayContext`, `IDicer` and `IObjectSink` (implemented by the hiders and the core) replace the `CReyes *`/`CShadingContext *`
  parameters of every Geometry virtual, the forwarding entries of `CShadingContext` and `IShadingProducer` are retired, a per-frame `CGeometryFrame` replaces Geometry's `CRenderer::` reads, and `libRIBVector` compiles the real
  Geometry (`geometryDispatch.cpp` and every `vector/*Stub.cpp` are gone). Reyes reads `FrameParams` and rotates the camera through `motion::cameraRotationAt` (DB-009's rotation half). One thin lens, `LensModel::circleOfConfusion`, serves
  Reyes and the raytracer (the bounds in `reyesLensBounds.h`; orthographic depth of field was off until GitHub #155 turned it on): the only images that changed are the five Reyes depth-of-field renders, approved one by one (`Parity_dof` 40.45 to 9.92).
  DB-006, DB-009, DB-017 and DB-025 Resolved (the last two with spec 032); the allowlist 344 to 147 on the merged tree; metrics Geometry 48 to 2 references, Hiders and TOTAL as archcheck reports on the merged tree
  (489 and 491); `kRendererServicesVersion` 2.3.0 (after spec 032's 2.2.0). No tolerance widened, no test disabled. The default Catmull-Rom pixel filter's effect on depth-of-field noise was fixed by making `gaussian 2 2` the default pixel filter (GitHub #166).
- 030-hider-and-integrator-registry: hiders are registered tables (`hiderRegistry()`, name, aliases, declared capabilities, dispatch,
  `create`/`destroy`) and the renderer core selects one per frame without naming a concrete hider (the two `strcmp` chains, the
  `dynamic_cast`, the TSM name test and the `hiderFlags` description bits are gone; three DB-011 allowlist lines and one DB-006
  line deleted: DB-011 158 -> 155 on master as of spec 032, DB-006 30 -> 29); integrators are the new Transport domain (constitution 1.4.0, `src/ri/transport/`) with a
  registry, the capability vocabulary, a pair check, the built-in `classic` and an `Integrator` statement (RIB, `RiIntegrator`,
  `ribOut`, Python and Lua helpers; preview ignores it); an unsupported pair refuses the frame with one error, a parameter the
  integrator does not define is an error; the hard-coded `spherelight`/`quadlight` C++ lights (`hcshader`) are retired (a missing
  shader is now an ordinary `Failed to find shader`); `checkPluginVersion` gained an overload for in-process tables. DB-013 resolved.
  No image changed on either platform; both determinism sweeps match the starting tree's (see spec 030).
- 032-gi-cache-split: the irradiance cache and the photon map are passive storage in Texturing and no longer know the shading context, the
  hiders, the renderer core or the data viewer: `CIrradianceCache` (world bound injected), `CPhotonStore` (world matrices injected), the
  viewers as adapters the data viewer owns, the remote channels reading them through public accessors (no `friend` left but `makeBrickMap`).
  One Shading function, `libshader::irradianceLookup`, does the cache step for the interpreter and the JIT, the sampler stays in Hiders
  behind `IIrradianceSampler`, hiders reach the photon map through `photonMapAccess.h`, and `CPhotonMap` is a header-only Core class;
  `getCache` answers only irradiance caches; `kRendererServicesVersion` 2.2.0. Every record and photon carries a deterministic key
  (in memory; the wire record is 240 bytes) for spec 040. DB-010 and DB-020 resolved, DB-011 164 -> 158, DB-025 12 -> 1, DB-017 loses its
  irradiance pair; the allowlist 344 -> 319 entries, the Hiders `CRenderer::` metric 556 -> 549 references; no image, `.pm` or cache file
  changed on either platform (see spec 032).
- 056-volume-shader-segments: `Interior`/`Exterior` volume shaders take effect for every surface, not only CSG fragments: a ray
  spawned by `trace()`, `environment("raytrace")`, `gather()`, `transmission()` or a ray-traced `shadow()` is attenuated, once per
  segment (hit, transparent continuation or miss), by the spawning surface's shader of the side the ray leaves into (the sign of
  `dot(dir, N)`), on all three camera hiders and under the interpreter and the JIT (`shadeVolumeSegments()`, `CSegmentBundle`,
  `CTraceLocation::sideN`, `lightSideN`). `incident()`/`opposite()` read the side the incoming ray comes from (GitHub #120
  item 3). The CSG special case is retired (`selectVolumeShader`, `ATTRIBUTES_FLAGS_SOLID_FRAGMENT`, the arrival-side rule,
  `CSG_InteriorExteriorSelection`); the two interior CSG scenes were rewritten with a mirror and re-rendered. `Atmosphere`
  is unchanged. With no volume shader bound every image is byte-identical; no threshold changed; no services-version step.
  137 shaders, 582 sweep entries. The glass-sphere scenes ran `.rslo` only until GitHub #157 (the JIT passed `fresnel()`'s arguments
  shifted by one) was fixed; their `-slo` parity and sweep entries are back (see spec 056).
- 029-hider-shading-separation: the hiders own their shading context instead of deriving from it (`CHider`); the
  context is `final` and has no virtuals and no foreign friends; the hiders trace for the context they own
  (`CHiderTracer` and `frameTracer` gone); the bundles moved into Shading and the photon map is reached through
  `IPhotonLookup`, so `libshader_shading` has no flat-namespace import, links with undefined symbols as an error,
  and a static consumer launches with no `-force_load`/`--whole-archive` (GitHub #24, #44); `shade()` consumes
  `ShaderGlobals` (ray type and hit mode explicit) and an `IPointSource`; `kRendererServicesVersion` 2.1.0. DB-001
  and DB-005 resolved, DB-006 31 -> 30, DB-011 168 -> 164, DB-020 narrowed; the allowlist 362 -> 344 entries (spec 038 had
  taken it from 372), the `CRenderer::` metric 606 -> 604 references (Hiders 558 -> 556). No image changed on either platform; the spec 026
  trace replay unchanged (see spec 029).
- 038-scene-interface-untangle: the Scene Interface no longer depends on the renderer core (DB-015 resolved):
  declarations are Graphics State's `CDeclarations`, file search and variable lookup are Scene-owned services
  the core implements and `CRiStandardSession` supplies, `riHooks.h` moved into `src/ri/parse/`, the active
  context is installed explicitly (`riInstallContext`; a constructor assigns nothing) and `RiBeginLite` became
  `RiBeginBackEnd` with named, self-registering back-ends (the preview). `libRIBVector` compiles only the Core
  files pinned in `ribvector-core-residual.txt`. The shader compiler owns its builtin tables
  (`builtinTables.cpp`, generated, drift-tested; DB-019 resolved) and a `.slo` shader can call a DSO operand
  (`op_dso_call`; format 2.1.0 only for such modules; a missing operand falls back to the `.rslo`).
  `precomp` includes `rasterFlags.h` instead of the hider. Fixed on the way: the interpreter's void DSO operands
  stepped varying arguments four times too far. Reports raised while the renderer context is constructed no
  longer set `RiLastError`, so a failed network connect no longer makes `orender` exit with -1. No image
  changed (see spec 038).
- 026-shading-contract-v2: Shading reaches the renderer through one documented, versioned
  interface (`kRendererServicesVersion` 2.0.0): `getAttribute`, `getMessage` and `getMatrix`
  replace 28 option and coordinate-system methods, `setOffendingObject` takes an opaque
  `ObjectHandle`, and the trace calls go through a Shading-owned `ITracer` (`CHiderTracer`, a
  per-frame slot) so `trace`/`traceEx` are no longer imported (flat-namespace imports 6 → 4).
  `ShaderGlobals` and the 14-row situation table (`classifyShading()`) exist, checked against the
  code and consumed by tests only. The `.slo` loader moved into Shading. A stored value that cannot
  be copied safely into its destination is refused, a query with no object answers not found, and the interpreter's
  `lightsource()` outside a light loop and the crossed `incident()`/`opposite()` accessor constants
  are fixed. DB-001 8 → 5 edges, DB-006 33 → 31, DB-018's service part done; no image changed,
  pinned by a recorded replay of the trace requests of the eight trace builtins (see spec 026).
- 037-plugin-abi-semver: every plug-in family declares an interface version checked by one routine
  (`checkPluginVersion`); display 2.0.0 (function table, per-display context, `const` snapshot,
  channel descriptors, a documented threading contract) loaded by `CDisplayHost`, with MAJOR 1
  drivers and `RiCustomDisplay` behind a confined adapter; shadeop 1.1.0 (per-thread data) in the
  new `libRIBShadeop`; dlo, implicit and DynamicLoad at 1.0.0 behind one Procedures module with a
  frame-held generator module; Texturing reads the channel registry through its own interface. DB-003,
  DB-014 and DB-021 resolved (6 allowlist lines deleted, none added). Unversioned plug-ins warn and
  are rejected from openRender 1.2.0; `file_base.h` is no longer installed; the public headers come
  from one list into the layout's include directory (see spec 037).
- 028-camera-and-motion-layer: the raytrace hider takes its camera from an
  `ICamera` (`CFrameCamera`) built from a per-frame `FrameParams` that Graphics
  State owns and the core installs once per frame, and Geometry evaluates every
  intersection-time motion (the quadrics', patches', polygons', tessellation and
  grid lerps, subdivision, the ray transform with its camera-rotation SLERP, the
  implicit surface's plug-in time, the `dPdtime` scale) through the header-only
  `geometry/motion.h`. 20 allowlist lines deleted (DB-004 65 → 52, DB-011
  173 → 166), Geometry's `CRenderer::` metric 78 → 48; DB-009 narrowed and still
  Open (Reyes's side is spec 031); no image changed, pinned by a replay of
  12,943 recorded evaluator calls (see spec 028).
- 027-texture-system: Texturing's state (tile cache, per-thread budgets, file
  families) lives in a per-frame `CTextureSystem` behind opaque handles and a
  caller-built `TextureOpt`; the core supplies a file resolver; Shading reaches it
  through `CRendererServices::textureSystem()` and `textureCalls` (flat-namespace
  imports 7 → 6, DB-010 35 → 8 edges, DB-026 resolved); the RGBE codec moved to
  `libRIBCommon`; under `.slo`, `texture()`/`environment()`/`shadow()` now honour
  their parameter lists and match the interpreter (the only output change; `.rslo`
  renders are byte-identical), and a JIT shader's own parameter or local shadows a
  same-named RSL global (see spec 027).
- 025-graphics-state-handles: Graphics State holds `ShaderGroupRef`/`MapRef`
  handles instead of `CShaderInstance*`/`CPhotonMap*` (DB-008: 7 include
  edges → 0), with a `bxdf` slot, a Surface/Bxdf last-bound record and a
  scoped pattern-node table; the used-parameter union and lookup moved to
  Shading (`shaderParameters.cpp`) behind `shaderParameterHooks.h`;
  `stateVocabulary.h` replaces its `dsply.h`/`blobbyField.h` includes; the
  AOV/channel registry moved into State (`CChannelRegistry`); active lights
  keep RIB order across pushes, clones and `ResourceRestore`, with no image
  change (see spec 025).
- 024-shading-services-routing: the shading library reaches the renderer
  only through `CRendererServices` and the `libshader::lookup*` helpers
  (`serviceLookup.h`), registered at `RiBegin` and deregistered at `RiEnd`
  (flat-namespace imports 12 → 7, DB-001 18 → 8 edges); the JIT honours the
  illumination hook like the interpreter (`rendererIlluminationHook()`,
  `op_solar0_begin`, a hard emitter error for unresolved operands), so the
  photon pass no longer crashes under `.slo` lights (see spec 024).
- 020-runtime-tile-paging: runtime bake-on-load for non-TIFF sources —
  `CRenderer::textureLoad()` gains a fallback (reached only on
  `TIFFOpen()` failure) that decodes PNG/OpenEXR/RGBE directly via
  `CImageInput` and serves it through a new `CSynthesizedTileSource`
  (`CTileSource` backend, `texture.cpp`); opt-in disk-cache sidecar via
  `Option "texturecache"`, written as an ordinary baked TIFF through the
  existing `makeTexture()` (see spec 020).
- 019-tilesource-extraction: runtime tile-fetch abstraction
  (`CTileSource`, `src/ri/texture/tileSource.h`) extracted from
  `textureLoadBlock()` in `texture.cpp`; `CTiffTileSource` is the only
  backend, a byte-for-byte behavior-preserving extraction (see spec 019).
- 018-multi-format-texture-decode: image-decode abstraction
  (`CImageInput`) added in `src/ri/texture/`, wired into otexmake's bake
  pipeline (`texmake.cpp`) so PNG/OpenEXR/RGBE sources can be baked
  alongside TIFF; runtime texture read path untouched (see spec 018).
