# Feature Specification: Shading Runtime Library

**Feature Branch**: `052-shading-runtime-library`
**Created**: 2026-12-09
**Status**: Draft
**Input**: Spec 052 of the PBR/OSL plan, layer L7, deferred track; GitHub #92 (`Spec 052`), plan brief row 052, decision D25 (`DEVNOTES_DETAILS/RENDER_ARCHITECTURE_REFERENCES.md`). "A public C API (strict C17 header) plus a C++20 wrapper over `ShadingSystem` (spec 033) and `CRendererServices` (spec 026), so an editor can compile shaders (through spec 043's `libRSLCompile`) and run them for previews with its own textures, transforms and attributes, that is, the editor implements the services. Spec 026's interfaces stay internal C++; 052 is the public facade over them, versioned semver from day one. Acceptance: an out-of-tree preview consumer compiles and runs a shader against the installed library, installed with `DESTDIR`, never `--prefix` (GitHub #23). It holds the architecture allowlist: no new allowlist line. With the library unused, every image, file, hash and shader byte is identical to the starting tree." Depends on specs 026, 033 and 043, all merged into master (c37040e2). Runs in parallel with spec 041 (light service), which is being specified in another worktree and will change Shading's services: this spec keeps its public surface independent of that change and records the overlap as a risk.

## Clarifications

### Session 2026-12-09 (coordinator, before specify)

- Q: Which numbering and branch? -> A: Spec number **052**, branch `052-shading-runtime-library` (it exists; no other branch is created), spec directory `specs/052-shading-runtime-library/`.
- Q: What is binding from the plan? -> A: D25 (the public runtime library is a C API plus a C++ wrapper over `ShadingSystem` and `RendererServices` for editor previews; spec 026's interfaces stay internal C++ and "get the public facade later": this spec), D30 part 2 (the public compiler and runtime libraries live in Shading, no constitution amendment), D22 (the RSL language, the closure ABI and the renderer-services API version independently), D7 and D18 (versioned C boundaries; a colour crosses a new interface as an array plus a channel count).
- Q: What did the specify stage leave undecided? -> A: the shader formats the runtime runs, whether networks and closures are in the first version, the library's name, place and shared/static form, the threading model, the exact set of services the editor implements, and the start value of the API version. All were decided later, at clarify and at plan (the two sessions below).

### Session 2026-12-09 (clarify, maintainer answers)

- Q: How is D25 read? -> A: The editor implements a **curated, versioned host callback table**; the library implements `CRendererServices` itself in **one internal adapter**. Spec 026's interfaces stay internal C++ and `CRendererServices` is not published (D-spec-2 confirmed).
- Q: Where does Graphics State code (`CAttributes`, `CXform`, ...) come from for an installed library? -> A: It is **compiled privately into the new library**, hidden visibility, with an export list that exposes only the public functions (the spec 043 pattern). The renderer, `libRSLRuntime` and `libRIBRender` are not re-packaged.
- Q: Textures? -> A: **Option C**: the engine's texture system reads the files the editor names (a name-to-file resolver), and the editor may also supply **pixels in memory** that the engine's own filter and wrap rules then read. The editor never filters and never sees `TextureHandle`/`TextureOpt`. (Plan, O-3: the pixels are the whole level-0 image, not tiles.)
- Q: Library name, place and form? -> A: **`libRSLShade`** (the name was confirmed at plan, O-8), headers `RSLShade.h`/`RSLShade.hpp`, C prefix `orRsls`/`OR_RSLS_`, namespace `openrender::rsls`; a **shared** library in `src/libshader/` (Shading) that links `libRSLRuntime` and **never** `libRSLInfo`; **no static archive**.
- Q: Threading? -> A: **B**: a session and its loaded shaders are shared read-only across threads, instances are not shared, independent sessions run concurrently. A **small, image-neutral change in Shading** to scope the process-wide default services, sink and cache per session is allowed, proven image-neutral (FR-031). (Plan, O-2, widened this to Shading plus one Infra change.)
- Q: Formats / networks and closures / loading / version / lights / types / old stub / limits? -> A: `.rslo` and `.slo` (`OR_STATUS_UNSUPPORTED` without the JIT); networks and closures reserved; buffer loading added to both loaders (byte-neutral for the path route); API version **1.0.0**, 1.x through the milestone; light instances with a transform; surface, displacement and light shaders on grids and point sets; `RSLShading.h`/`RSLShadingState.h` unchanged and uninstalled; batch limits fixed at plan (O-9) and the memory bound measured in implement Phase 3 (tasks Phase 7, O-7).
- Q: Principle IV (command line)? -> A: Maintainer's ruling: the library adds **no function that the existing command-line tools cannot already reach** (`oshader` compiles, `orender` renders and runs shaders in scenes), so **no new CLI tool is required** by this spec and none is specified.
- Q: Services version? -> A: Like spec 041 (which reaches the context through a Shading-owned object a hider installs), **052 adds no member to `CRendererServices` or `ITracer` and steps no `kRendererServicesVersion`: it stays `{2, 9, 0}`**; a step that spec 041 or a later spec makes is absorbed by the adapter, not by the public API.

### Session 2026-12-10 (plan, maintainer answers O-1 to O-12)

All twelve answers are as the plan stage recommended; plan.md's "Decisions O-1 to O-12" gives the reasons.

- Q (O-1): How does `Link_InfoRuntimeNotCoLinked` treat the library? -> A: As an **image the check covers**, not as an owner (the owners are the two images that define the `rslo*` globals, and the library has `libRSLRuntime` in its closure). A new case links the library with `libRSLInfo` and must be caught. FR-003 and SC-008 are reworded.
- Q (O-2): May threading B change `libRIBCommon`? -> A: **Yes.** This widens the clarify answer from "a small change in Shading" to **Shading plus one Infra change**: `globalArenaMutex()` in `libRIBCommon` (one definer, gotcha 22) and a reference-counted `CArena::init`/`tini`, both image-neutral (FR-026, FR-031).
- Q (O-3): What does the editor supply for a texture in memory? -> A: The **whole level-0 image**; the engine builds the mip levels. Environment and shadow maps come **from files only** in 1.0. Each texture name is read **once per session** (FR-015).
- Q (O-4): A host ray service? -> A: **Reserved** in 1.0: `trace()` and the related calls miss, with one diagnostic (FR-011).
- Q (O-5): How is a light shader run alone? -> A: Through an **embedded `.rslo` probe surface** over a one-light scene (FR-020).
- Q (O-6): The engine's two environment switches? -> A: `ORENDER_INSTR_LEVEL` (with `ORENDER_INSTR_OUTPUT`) and `OPENRENDER_DUMP_JIT_IR` are **documented as developer switches** of the engine; the library's own code reads none (FR-024).
- Q (O-7): SC-007's bound? -> A: **Measured in implement Phase 3 (tasks Phase 7) and never raised** afterwards (the spec 043 rule).
- Q (O-8): Names? -> A: **Confirmed**: `libRSLShade`, `RSLShade.h`/`RSLShade.hpp`, `orRsls`/`OrRsls`/`OR_RSLS_`, `openrender::rsls`.
- Q (O-9): Limits? -> A: **Confirmed**: a batch holds 256 points by default, range 128 to 100,000, and a larger one is refused, never split; 8 evaluation slots per session by default, range 1 to 256 (FR-037).
- Q (O-10): The engine's warn-once flags? -> A: They stay **per process**; accepted and documented (FR-025).
- Q (O-11, with N-1): A renderer and the library in one process? -> A: **Only serially** in 1.0, and by whole sessions: **every library session must be destroyed before `RiBegin`, in every build** (FR-034).
- Q (O-12): The second package test (the other install layout)? -> A: **Opt-in** (FR-029).

## User Scenarios & Testing *(mandatory)*

The "users" are the authors of editors and previewers (a shader editor, a material browser, a DCC plug-in) that want to show what a shader looks like while it is being written; the pipeline engineers who embed shader evaluation in their own tools; the authors of the specs that build on this one (spec 049's OSL backend is a second backend behind the same facade; spec 041's light service changes how lights run behind it); and the maintainers reviewing Principle VIII.

### Measured starting point (2026-12-09, master `c37040e2`)

Method: static reading of the headers, the build files and the registries in this worktree. No build was run for the specify stage; the plan stage re-measures where a number matters.

- **The engine can run a shader without the renderer, but only as a test.** `libRSLRuntime` (spec 033's rename of `libshader_shading`) is the shading engine and both shader loaders (`.rslo` in `rslo.y`, `.slo` through LLVM). The test `tests/shading_contract/case_standalone_context.cpp` (spec 029) constructs a `CShadingContext` directly, with no hider and no renderer, installs a services double with `CShadingContext::setDefaultServices()`, fills the context's varying buffers, binds a shader (`parseShader` or `parseSloShader`, then `CProgrammableShaderInstance`) and runs it in both formats. That is the proof that a facade needs no hider. It also shows the prerequisites a facade must own: `globalArena.init()` (the process arena), a services object installed process-wide, and a diagnostic sink. Its link line (`tests/shading_contract/CMakeLists.txt`: `libshader_shading`, `openrendercommon`, `state_only_sources`) names a **test-only static library of Graphics State's sources** (`attributes.cpp`, `xform.cpp`, `options.cpp`, `pl.cpp`, ... in `tests/unit/state/CMakeLists.txt`): binding a shader needs `CAttributes` and `CXform`, and no installed library is recorded as providing them to a program other than the renderer. FR-034 settles how an installed library gets them (it does not link the renderer core and adds no allowlist line).
- **Nothing of `libRSLRuntime` is public.** `libRSLRuntime` is shared-only (gotcha 22: it binds to the shared `libRIBCommon`, so there is no static engine), is installed and exported as `openRender::RSLRuntime`, and has no installed header: `OPENRENDER_PUBLIC_HEADERS` lists `rslo.h` (the *inspection* loader API of `libRSLInfo`, not the engine) and `RSLCompile.h`/`RSLCompile.hpp`, and nothing for the engine. `src/libshader/include/openrender/RSLShading.h` and `RSLShadingState.h` are an older, uninstalled "public API" stub (`RSLShading::shade(CProgrammableShaderInstance *, RSLShadingState &)`, `src/libshader/shading/RSLShading.cpp`) whose one user is `tests/shading_parity/test_ambient_accumulation.cpp`; they expose engine classes and cannot be the public facade.
- **`CRendererServices` (2.9.0) cannot be what an editor implements as it stands.** It has 29 pure virtual members and 5 with a default body (`getAttribute`, `getMessage`, `getShaderName`, `getMatrix`, `tracer`), and its signatures name types no consumer may see: `CVariable *` (the declared-variable table that the `.rslo` loader asks for every global a shader names), `CTexture3d *`, `CTextureSystem *` (Texturing's opaque-handle class), `CDSO *`, `RtFilterFunc`/`RtStepFilterFunc`, `IPhotonLookup *`, `ITracer *`, plus the grid and global-buffer sizing (`maxGridSize`, `numGlobalVariables`, `globalVariable(i)` in `VARIABLE_*` order) and the raster, shutter and clipping values. The version moved nine MINOR steps since 2.0.0 (the history table in `rendererServices.h`), several of them breaking within 2.x. A public API must therefore be a **curated table the editor implements** (the questions only an editor can answer: attributes, options, renderer information, shader-to-shader messages, coordinate systems and textures; a ray service is reserved, FR-011) with a **library-owned adapter implementing every other member** (the 29 standard globals, the standard filters, global string ids, shadeop lookup, shutter, raster and clipping values) so that a services step does not reach the editor (D22).
- **Textures are the hardest service.** Shading reaches textures only through `CRendererServices::textureSystem()`, a `CTextureSystem` (`src/ri/texture/textureSystem.h`: opaque `TextureHandle`, caller-built `TextureOpt` carrying a position in the sample stream, per-thread data) that the core builds from a `CTextureFileResolver`; the Texturing sources are compiled into the renderer's object library (`src/ri/CMakeLists.txt`, DB-023), not into a target of their own. "The editor supplies its own textures" is therefore either an editor lookup behind a library-owned texture system or openRender's own texture system behind an editor-supplied file resolver: a choice the clarify stage made (option C, FR-015).
- **Shader loading is path-based and cached by name.** `IShaderBackend::load(shaderName, path)` reads a file; `ShadingSystem::find()` keys its cache by the description's own name and the first format loaded for a name serves every later request (GitHub #167, known limitation). Spec 043 returns an object as bytes in memory with compile-time metadata, so an editor that compiles an unsaved buffer today has no way to hand those bytes to the loaders, and an edit-compile-run loop that reuses a shader name would be served the old description. FR-016 closes both.
- **Binding is the engine's, evaluation is a batch.** `ShadingSystem::bind(request, attributes, xform, host)` does find-or-load, type check, instance, key and the backend's init (spec 033); `shade(ShaderGlobals, IPointSource)` evaluates a batch described by `ShaderGlobals` (spec 026: structure of arrays, a runtime point count, a grid is `gridU x gridV` with u fastest, a 0-D point set has no derivatives). Spec 043's `libRSLCompile` co-links with `libRSLRuntime` in one process (its FR-026 made the parser symbols private), which is what makes "compile then run" possible in one program; `libRSLRuntime` and `libRSLInfo` must never be co-linked (gotcha 42), so the facade cannot reach shader metadata through `libRSLInfo`.
- **Process-wide state exists.** `CShadingContext::setDefaultServices()` is process-wide (a context copies it when it creates its state), as are the diagnostic sink and `globalArena`. Two editors in one process with different services collide unless the facade scopes them.
- **Domain.** Shading may depend on Graphics State, Texturing and Shader DSO Operands (the allowed-dependency table); D30 part 2 places the public runtime library in Shading, so no constitution amendment is needed and no allowlist line may be added. `src/libshader/` already maps to Shading in `domain-map.txt`, so a directory below it needs no new line.
- **Spec 041 runs in parallel** (`041-light-service`, planned). It adds a light service (direct and emission sampling, a classic `LightSource` adapter) in Shading, refactors `iterateLights` without changing what it computes, and reaches a context through a Shading-owned object a hider installs, not a new services member. Neither spec steps `kRendererServicesVersion` (FR-031).

### User Story 1 - An editor compiles a shader and previews it (Priority: P1)

An editor holds a shader's source as a string (an unsaved buffer). It compiles it in process with the compiler library, hands the compiled object to the runtime library, supplies a batch of shading points (a small grid on a sphere or a plane, with positions, normals, surface parameters and derivatives), runs the shader and reads back the colour and opacity the shader computed for every point, without a renderer, a RIB file or a temporary file.

**Why this priority**: This is the capability D25 and the issue name ("so an editor can compile and run shaders for previews"); without it the library has no reason to exist. Everything else serves this flow.

**Independent Test**: A small program linked only against the installed libraries compiles an in-memory shader of each type it supports, runs it on a 16 x 16 grid, and compares the result with the engine's own output for the same batch (the existing standalone-context harness as the oracle).

**Acceptance Scenarios**:

1. **Given** the source of a surface shader and the library defaults, **When** the editor compiles it to memory, loads the bytes, binds an instance with its parameters, and runs a 16 x 16 grid, **Then** it receives `Ci` and `Oi` for 256 points that are bit-identical to what the engine produces for the same batch, shader bytes and answers, and no file was created.
2. **Given** the same shader, **When** the editor changes a parameter value and runs again, **Then** the new result reflects it without recompiling or reloading.
3. **Given** the editor edits the source and compiles again under the same shader name, **When** it loads and runs the new bytes, **Then** the result is that of the new code, not of the first load (the name-keyed cache of the starting point does not serve a stale description).
4. **Given** a displacement shader, **When** it runs on a grid, **Then** the displaced positions and normals are returned.
5. **Given** a shader with a compile error, **When** the editor compiles it, **Then** it gets diagnostics as records (the compiler library's) and there is nothing to run; the runtime library is never asked to load a half-made object.

---

### User Story 2 - The editor answers the questions the shader asks (Priority: P1)

A shader asks the renderer things: `attribute("...")`, `option("...")`, `rendererinfo("...")`, `surface("name", ...)` (another shader's parameter), `transform("object", P)` and every other named coordinate system, `texture("name", s, t)`, and `trace()` for a ray. The editor, not a renderer, knows most of the answers: the material's attributes, the preview camera and object matrices, the textures it has open. (A question about another shader's parameter is answered by the library, which holds the bound instances; a ray is a miss in 1.0.) The editor registers its answers and the shader sees them.

**Why this priority**: This is "with its own textures, transforms and attributes"; the editor implements the services. A preview that cannot place the object in its space or read the user's texture is a demo, not a preview.

**Independent Test**: A set of probe shaders, one per service family, each writing the value it received into `Ci`; a consumer registers answers and checks that the values arrive, and registers none and checks the documented "unavailable" behaviour.

**Acceptance Scenarios**:

1. **Given** an editor that answers `object` and `world` matrices, **When** a shader calls `transform("object", P)`, **Then** the shader sees the editor's matrix (column-major, `from` taking points of that space into the current space, as `getMatrix` documents) and the result equals the engine's for the same matrix.
2. **Given** an editor that answers an attribute, an option and a renderer-information name, **When** a shader reads them, **Then** it sees the editor's values; a name the editor does not know leaves the destination untouched, the builtin returns 0, as the engine documents.
3. **Given** an editor that supplies a texture as a whole level-0 image in memory, or names a file, **When** a shader calls `texture()`, **Then** the engine builds the mip levels and filters, and the result is that of the engine's texture lookup for the same pixels.
4. **Given** an editor that registers no answer for a family, **When** a shader asks, **Then** the call degrades as the engine does with no services (not found, one warning per kind, and per process, recorded as a diagnostic), never a crash and never a write to stderr.
5. **Given** a value the editor stored with a type the shader cannot take (a string for a float), **When** the shader asks, **Then** the library refuses it as the engine does (`TypeMismatch`: the destination is untouched, the builtin returns 0).

---

### User Story 3 - An out-of-tree preview consumer builds against the installed package (Priority: P1)

A developer installs openRender, writes a separate project that calls `find_package(openRender)`, links the compiler library and the runtime library (and, since the engine is behind the runtime library, nothing else of the renderer), includes the C header or the C++ wrapper, compiles a shader and runs it.

**Why this priority**: It is the issue's acceptance criterion and the proof that the library is public rather than an in-tree convenience. It is also the first program that links the compiler and the engine in one process from the installed package.

**Independent Test**: Install to a scratch directory with `DESTDIR` (never `--prefix`: GitHub #23) in the tree's layout, configure and build the consumer from a separate directory with only the installed package, run it, and compare its output with the in-tree reference. The other layout runs in an opt-in label, as spec 043's did.

**Acceptance Scenarios**:

1. **Given** an installed tree, **When** the consumer calls `find_package(openRender CONFIG REQUIRED)` and links the compiler and runtime targets, **Then** it configures, builds as C and as C++, runs, compiles an in-memory shader and runs it, and the output equals the in-tree reference.
2. **Given** the installed headers only, **When** the C header is compiled as strict C17 and the wrapper as C++20 with `-Wall -Wextra -Werror`, **Then** both compile and name no openRender-internal header and no type of the engine (`CShadingContext`, `CRendererServices`, `CVariable`, `CTextureSystem`, ...).
3. **Given** a binary built against the installed API version, **When** it runs against a library of the same MAJOR and a newer MINOR, **Then** it works; against a different MAJOR it is refused with a diagnostic (the plug-in convention, spec 037).
4. **Given** the consumer's link line, **When** it is read, **Then** it links the compiler library and the runtime library and links neither `libRSLInfo` nor the renderer (`libRIBRender`).

---

### User Story 4 - The editor builds a preview scene: lights, parameters and metadata (Priority: P2)

For a surface shader to look like anything it needs lights. The editor binds light shaders (compiled and loaded the same way) with parameters and transforms, lists a loaded shader's parameters (name, type, array size, default) to build a parameter panel, and sets them from its sliders.

**Why this priority**: A surface preview without light is black, but the first demonstrable flow (US1) works on a constant surface or on an ambient light; the full scene builds on it. The light part is also where spec 041 will change the engine, so its public form is kept as small as the first version allows.

**Independent Test**: A scene of one surface and one point light and one distant light, run on a grid, equals the engine's illuminance result for the same lights; the parameter list of a loaded shader equals the compile-time metadata of spec 043 for the same object.

**Acceptance Scenarios**:

1. **Given** a loaded surface shader, **When** the editor asks for its parameters, **Then** it gets name, type, storage, array size, output flag and default for each, equal to the compiler library's metadata of the same object, without linking `libRSLInfo`.
2. **Given** two light-shader instances with parameters and transforms bound to a preview scene, **When** a surface shader using `illuminance` runs, **Then** it sees both lights as the engine would and the result equals the engine's.
3. **Given** a scene with no light, **When** a surface shader uses `illuminance`, **Then** the loop body does not run and the result is the engine's.

---

### User Story 5 - A failure is a value and sessions are independent (Priority: P2)

An editor keeps one long-lived process, many documents, bad input and a user who edits constantly. A bad shader, a bad parameter name, a callback that fails, or a batch of zero points returns a failure with a diagnostic and leaves the library usable. Two documents in one process, with different services, do not see each other's answers.

**Why this priority**: It is what makes the library embeddable (the same property spec 043 gave the compiler); it comes after the main flow because it constrains the design more than it adds capability.

**Independent Test**: A corpus of malformed inputs, each returning a failure with at least one structured diagnostic, the process alive and the next call working; two sessions with different services, run serially and from two threads, each equal to a run alone in its own process.

**Acceptance Scenarios**:

1. **Given** a corpus of at least 25 bad inputs (an unreadable or truncated object, an object of the wrong format or an unsupported format version, a wrong shader type, an unknown or mistyped parameter, a null or zero-length batch, a batch beyond the maximum size, a callback that returns an out-of-range answer, an exception thrown by a C++ wrapper callback, a missing texture or shadeop module), **When** each is tried, **Then** each returns a failure status with a diagnostic record, the process is alive, nothing is written to stdout or stderr and the next call works.
2. **Given** two sessions with different services alive at once, **When** each runs the same shader, **Then** each sees only its own answers, serially and from two threads.
3. **Given** a session destroyed while its loaded shaders and instances are alive, **When** the caller releases them afterwards, **Then** the behaviour is defined by the documented lifetime rule (an error value or a documented ownership rule), never undefined.

---

### User Story 6 - Nothing changes for anyone who does not use it (Priority: P1, maintainers)

A maintainer merges the library. The renderer, the existing libraries, the tools and every test behave exactly as before.

**Why this priority**: The feature adds a layer on top of an engine that every render depends on; the guard is as important as the feature.

**Independent Test**: The architecture check, the byte guards and the everyday ctest run, compared with master.

**Acceptance Scenarios**:

1. **Given** the built tree, **When** `ctest -L architecture` runs, **Then** it passes with no line added to `tests/architecture/allowlist.txt`, and no metric of `metrics-baseline.txt` rises.
2. **Given** any scene and any shipped shader, **When** rendered or compiled with the library built but unused, **Then** every image, data file, hash and shader byte equals master's, and no existing reference, hash or threshold changes.
3. **Given** `kRendererServicesVersion`, `CRendererServices` and `ITracer`, **When** this spec is merged, **Then** no member is added to them and their version does not step because of this spec.

---

### Edge Cases

- **Batch shape and derivatives.** A u-fastest grid gives `Du`, `Dv` and `area`, so filtered texture lookups and `calculatenormal` work; a 0-D point set has no derivatives, so those degrade to zero-footprint results as the engine does. The API must state which shapes it accepts and what the caller gets for each; a grid whose point count is not `gridU * gridV` is refused.
- **Batch size.** The engine sizes its buffers by `maxGridSize`; a batch larger than it is refused, never truncated or split (FR-037); a batch of zero points is refused, never a crash.
- **Wrong shader type.** Running a light shader as a surface, or a displacement result read from a surface, is refused with a diagnostic naming both types.
- **Parameters.** An unknown parameter name, a type that is not the parameter's, an array of the wrong length, and an output parameter set as an input are each refused; a colour crosses the API as a float array with an explicit channel count (3 today; D18), never as three named members.
- **Stale or foreign objects.** An object built by another version of the compiler, a `.slo` whose bitcode no longer matches the runtime's `op_*`/`rsl_*` functions (the stale-bitcode trap of the project notes), and an unsupported object-format version are refused by the loader's version stamp with a diagnostic; the library never runs bytes it cannot identify.
- **Edit loop.** Loading changed bytes under a name already loaded runs the changed code; unloading releases the description; a long editing session does not grow memory without bound (SC-007: the bound is measured in implement Phase 3 (tasks Phase 7) and never raised, as spec 043's SC-008).
- **Callbacks.** An editor callback may be called on any thread the library runs on, must not call back into the runtime library (re-entrancy is refused and documented), must return a pointer that stays valid until the end of the evaluation call that asked (the lifetime rule of spec 026), and must not let a C++ exception cross the C boundary: the wrapper catches it, records a diagnostic and the call fails as a value.
- **DSO operands.** The library reads no environment variable and no search path of its own (as spec 043 FR-012): the caller names the shadeop directories; a shader that uses an operand that is not found fails to load with the engine's diagnostic.
- **Missing resources.** A missing texture gives the engine's substitute and one diagnostic record; a photon map, a point cloud, a brick map and an irradiance cache are not offered in the first version (the corresponding services answer "none", the builtin degrades as the engine does with no file).
- **No tracer.** Version 1.0 offers no ray service (FR-011): the engine warns once per kind and treats every ray as a miss, and the library reports that as one diagnostic.
- **Determinism.** `random()` and every sampled builtin draw from counter-based sub-streams keyed by the point's sample key and the call site; the result of an evaluation is a function of its inputs (batch, shader, parameters, services' answers and a caller-supplied seed) and does not depend on thread, call order or process history.
- **Diagnostics.** Nothing is written to stdout or stderr by the library. The engine's messages (`warning`, `error`, `CODE_*`) reach the caller as records through a per-call or per-session sink; severity and a category are stable, the text is the engine's.
- **JIT-less build.** In a build without LLVM the library builds and works with `.rslo`; asking for `.slo` fails with an "unavailable format" diagnostic naming the format, and the capability query says so before the caller tries.
- **Static linking.** No static archive of the facade is offered (clarified; gotcha 22: the engine is shared only).

## Requirements *(mandatory)*

### Functional Requirements

**The library and its place in the tree**

- **FR-001**: The runtime library MUST be one library with one public surface, a facade over the engine of spec 033 (`ShadingSystem`, the backends, `CShadingContext`) and the services of spec 026, in the Shading domain (D30 part 2; no constitution amendment). It MUST depend only on what Shading may depend on (Graphics State, Texturing, Shader DSO Operands, Infrastructure) and on `libRSLRuntime`, and MUST NOT include or link the renderer core, Hiders, Geometry, the Scene Interface or Display Outputs. It is the shared library `libRSLShade` in `src/libshader/`, linking `libRSLRuntime` and never `libRSLInfo`, with no static archive (clarified).
- **FR-002**: This spec MUST add no line to `tests/architecture/allowlist.txt`, no `CONSUMER` edge into engine internals other than its own tests, and no metric increase; `Architecture_DomainBoundaries` and every other `-L architecture` test MUST pass. The library's directory is below `src/libshader/`, which `domain-map.txt` already maps to Shading, so no line is added; the plan names the domain(s) it touches (Principle VIII, rule 6).
- **FR-003**: The runtime library MUST NOT link `libRSLInfo` (gotcha 42: `libRSLRuntime` and `libRSLInfo` define the same 37 `rslo*` parser globals). The existing `Link_InfoRuntimeNotCoLinked` MUST keep passing and MUST cover the new library as a checked image (not as an owner: its closure holds `libRSLRuntime`), with a new case that links the library with `libRSLInfo` and must be caught (O-1); and a new test MUST link and run a program that links the compiler library, the runtime library and `libRSLRuntime` in one process on macOS and Linux.
- **FR-004**: The public headers MUST be installed through `OPENRENDER_PUBLIC_HEADERS` (`CMake/openRenderPublicHeaders.cmake`) into the layout's include directory, MUST NOT share a file name with any installed or in-tree public header (`rslo.h`, `RSLCompile.h`, `RSLCompile.hpp` and the uninstalled `RSLShading.h`: `PluginAbi_InstallList` compares names ignoring case), and MUST name no header of the engine, of Graphics State, Texturing or Infrastructure outside `orplugin.h`.
- **FR-005**: The in-tree stub `RSLShading.h`/`RSLShadingState.h` and `RSLShading.cpp` (one user: `test_ambient_accumulation.cpp`) MUST keep working unchanged unless the plan names a change; they stay unchanged and uninstalled (clarified); a later spec retires them, and this spec MUST NOT change any byte of what they do.

**A versioned C API and a C++ wrapper**

- **FR-006**: The C API MUST carry an interface version in the spec 037 convention: `OR_ABI_VERSION(major, minor, patch)` (`orplugin.h`), a version-history table in the header's comment as its single source, an exported query function that returns it, and a check at session creation that refuses a MAJOR it does not support with `OR_STATUS_VERSION` and a diagnostic naming both versions (the spec 043 mechanism, `checkPluginVersion`; no second check is written). The version is independent of `kRendererServicesVersion`, of the closure ABI, of the RSL language level and of the library's SOVERSION (D22). Its start value is **1.0.0** and it stays 1.x until the milestone closes (as spec 043); a break within 1.x steps MINOR and says so in its history entry (clarified).
- **FR-007**: The C API MUST be strict C17 with C linkage, no C++ type in a signature, no global state the caller must set up, an opaque handle for a session and for each loaded shader and instance, an explicit create/destroy pair for each, a `structSize` as the first field of every struct the caller fills or the library fills (a struct only grows within a MAJOR), the `OrStatus` codes of spec 037, and "whoever allocates frees" (every buffer the library hands out has a matching release function).
- **FR-008**: A **C++ wrapper** MUST be provided as a header-only convenience over the C API (RAII for each handle, `std::string_view`/`std::span` inputs, `std::vector`/`std::string` outputs, results as values, callbacks as `std::function`-like adapters, no exception crossing the C boundary and no C++ type crossing it). It MUST add no behaviour the C API lacks, compile as C++20 against the installed headers alone, and not require the library to be built with the same C++ standard library or compiler as the consumer.
- **FR-009**: The API MUST report its capabilities before a caller tries: its version, the object formats it can load (`.rslo`, and `.slo` when built with LLVM), the shader types it can run (surface, displacement, light), whether it was built with LLVM, the batch shapes it accepts and its maximum batch size. A request the build cannot serve MUST fail with `OR_STATUS_UNSUPPORTED` and a diagnostic, never silently fall back to another format.
- **FR-010**: A colour value MUST cross the API as an array of floats with an explicit channel count (3 today), never as `.r/.g/.b` members (D18). The RSL `color` type and every shipped shader's bytes are unchanged.

**What the editor implements: the services table**

- **FR-011**: The library MUST define a **host service table** the editor fills: a function table with a `structSize`, a version and a `void *` user context per call (D7: a C function table plus a C++ convenience header), whose members are the questions only an editor can answer. The first version's members are: attribute, option and renderer-information queries (`getAttribute`'s scopes), coordinate-system lookup (`getMatrix`), and textures (the name-to-file resolver and the image callbacks of FR-015). Shader-to-shader parameter queries (`surface()`, `displacement()`, `lightsource()` and the others, `getMessage`) are answered by the library itself from the bound instances, so they are not a host member. A **ray service is reserved** (O-4): the table keeps room for it, `trace()` and the related calls miss with one diagnostic, and a request for it is `OR_STATUS_UNSUPPORTED` (FR-019). Every member is optional: a member the editor leaves out gets the engine's documented "unavailable" behaviour (US2 scenario 4).
- **FR-012**: The library MUST implement every `CRendererServices` member the host table does not cover with a library-owned adapter: the messages between the bound instances, the 29 standard declared variables in `VARIABLE_*` order (so `.rslo` and `.slo` shaders load), the standard pixel and step filters, global string ids (light categories), shadeop lookup over directories the caller names, shutter, raster and clipping values from the host's preview settings with documented defaults, and "none" for the photon map, the irradiance cache and the 3D textures. The adapter MUST be the only code that implements `CRendererServices` for a facade user and MUST be internal (no installed header names it), so that any later step of `kRendererServicesVersion` (neither this spec nor spec 041 makes one: FR-031, FR-032) is absorbed there and does not change the public API (D22).
- **FR-013**: An answer's pointers MUST obey spec 026's lifetime rule (valid until the end of the evaluation call that asked), the host's callbacks MUST be thread-safe for the threading model of FR-026 and MUST NOT call back into the library; the library MUST apply spec 026's refusal rules unchanged (`TypeMismatch`, `NotFound`, a null object answers not found) and MUST NOT copy an answer that cannot be stored safely in the destination.
- **FR-014**: The host table MUST be able to answer for a coordinate system by name with `from` and `to` matrices in the engine's convention (column-major, `from` taking points of that space into the current space, `to` its inverse) and, optionally, the shutter-close key of a space that moves (`from1`/`to1`, services 2.7.0), so a preview can show motion; the editor never sees the engine's `MatrixRequest`/`MatrixAnswer` types, and the public ones mirror them field for field in meaning (a mirror test, as spec 043's metadata mirror).
- **FR-015**: Textures MUST be supplied in two ways, both read by the engine's own texture system (clarified, option C): (a) a **name-to-file resolver** the editor implements, so a file on disk needs no further code; (b) **image callbacks**, by which the editor supplies the whole level-0 image of a texture it holds in memory, for a name it claims; the engine builds the mip levels (O-3). In 1.0 the memory route serves `texture()` only: environment and shadow maps come from files. A texture name is read once per session, so changed pixels need a new name or a new session. The editor never filters: a lookup MUST reach the engine's filter and wrap rules unchanged, so equal pixels give a result bit-identical to the engine's texture system, and the editor never sees `TextureHandle`/`TextureOpt`. The library therefore links Texturing's sources (compiled privately, as FR-035) and links the image libraries they need (libtiff, libpng and, when present, OpenEXR) **privately**: a consumer needs none of them at configure time, the package config adds no `find_dependency`, and the run-time requirements (the shared libraries the library loads) are listed in `INSTALL.md`.

**Loading, binding and parameters**

- **FR-016**: The library MUST load a compiled shader from a file path and from an in-memory buffer (pointer and length plus a logical name), producing a handle that reports the shader's name, type, format and parameter list. It loads `.rslo` and `.slo` (the latter only in a build with LLVM; otherwise `OR_STATUS_UNSUPPORTED` naming the format, never a silent fallback); an in-memory load MUST NOT create a file the caller did not name: both loaders gain a buffer entry, byte-neutral for the path route (clarified; the `.slo` bitcode reader takes a buffer, so no temporary file is ever needed). A shader loaded from bytes MUST be keyed by its content and the caller's handle, not by its name alone, so that loading changed bytes under a reused name runs the changed code (US1 scenario 3; GitHub #167 stays a known limitation of the renderer's own name cache and is not changed here).
- **FR-017**: The library MUST bind a loaded shader into an **instance** with typed parameter values (a float, an array of floats, a colour or point or vector or normal or matrix as floats with a channel count, a string), refuse an unknown name or a wrong type or length with a diagnostic, and re-run an instance after a parameter change without reloading. Binding uses spec 033's `ShadingSystem` and its `ShaderGroupBuilder` of one layer; it names no backend.
- **FR-018**: The library MUST report a loaded shader's parameters (name, type, storage, array size, output flag, space, default) from the engine's own description of it, not through `libRSLInfo` (FR-003), and the result MUST equal spec 043's compile-time metadata of the same object for the fields both fill (a comparison test, in each format, over the surface, displacement and light shaders among the 138, the types the library loads, as `Compiler_MetadataEqualsReader`).
- **FR-019**: Networks (`Pattern` nodes and `reference` parameters, spec 034) and closures or `Bxdf` (spec 035) are **reserved** in the first version (one shader layer per instance, no closure output); the API is shaped (an options struct, an open feature enumeration, `structSize`) so each can be added as a MINOR step. Whatever the answer, the library MUST NOT claim to run a feature it refuses, and a request for a reserved feature MUST fail with `OR_STATUS_UNSUPPORTED` naming it.

**Evaluation**

- **FR-020**: The library MUST evaluate a batch of shading points: the caller describes it (a grid of `gridU x gridV` points, u fastest, or a set of independent points; per-point positions, normals, `u`, `v`, derivative steps, tangents, incident vector, time and optional sample keys, with the engine's presence rules and units: camera space unless a field says otherwise), the library runs the shader, and the caller reads the outputs the shader type defines: `Ci` and `Oi` for a surface; the displaced position and normal for a displacement; `L`, `Cl` and `Ol` for a light (a light shader alone runs through a probe surface embedded in the library as `.rslo`, over a one-light scene, O-5); and any output parameter by name. The first version runs surface, displacement and light shaders on a grid or a point set; volume, imager and transformation shaders are reserved.
- **FR-021**: The library MUST NOT change the engine's numeric behaviour: for the same shader bytes, batch, parameters and answers, an evaluation through the facade MUST be bit-identical to the engine's own result, in each format the library runs, which the tests compare against the standalone-context harness of spec 029 as the oracle. It MUST add no builtin, no global and no change to a shader's meaning; RISpec 3.2's shading-language semantics and coordinate systems keep their meaning (the library defines no behaviour of its own for them).
- **FR-022**: An evaluation MUST be a function of its inputs, including a caller-supplied seed for the sampled builtins, and MUST give the same result at any thread count and on every call (the property of spec 039 and spec 040), so that an editor's preview is repeatable.
- **FR-023**: Lights in a preview scene MUST be expressible as light-shader instances (loaded and bound as a surface's) with a transform and parameters, added to a scene handle that an evaluation names; with no light the `illuminance` body does not run. The public form MUST NOT expose how the engine runs a light (the classic `illuminate`/`solar` path today, spec 041's service tomorrow): it names a light instance and its transform and nothing more, so that spec 041 changes the adapter and not the API (clarified). A bound area light (`AreaLightSource`, spec 057) is not in the first version.

**Behaviour as a library**

- **FR-024**: Failure MUST be a value (the principle of spec 043 FR-019): every path that ends the process, aborts or reaches stderr in the engine's load, bind and run paths used by the facade MUST become a failure status with diagnostics, and no exception reaches the C API. A fatal error inside LLVM itself (`report_fatal_error`) stays the one documented limit, as in spec 043. The library MUST NOT write to stdout or stderr and MUST read no environment variable or configuration file; paths the caller gives are the only file-system reach. The engine's own two developer switches stay (O-6): `ORENDER_INSTR_LEVEL` (with `ORENDER_INSTR_OUTPUT`), which the engine's first bind in a process reads, and `OPENRENDER_DUMP_JIT_IR`, which the JIT engine reads when it is created; both do nothing unless a developer sets them, and the guide documents them.
- **FR-025**: Every diagnostic MUST be delivered as a record (severity, category, the shader or call it concerns, the engine's message text), through a per-session callback and a result list, capped like spec 043's (the callback sees all, the list stores a documented maximum with a count of the dropped). The engine's messages reach the records through `libRIBCommon`'s sink; a sink installed by the host program is restored when the call returns. The engine's warn-once flags stay process-wide, so a once-only warning reaches the first session of a process only (O-10); the guide says so.
- **FR-026**: The library MUST state its concurrency contract and the tests MUST pin it (clarified, option B): a session and its loaded shaders are shared read-only between threads, an instance is not shared, independent sessions run concurrently, and host callbacks MUST be thread-safe. The contract states which handles are shared between threads, whether independent sessions run concurrently, and how the process-wide engine state (the default services, the diagnostic sink, `globalArena`, the shader description cache) is scoped so that two sessions with different services never see each other's answers (US5 scenario 2). Process-wide state the facade must install MUST be installed and removed by the library, never by the caller. The engine changes this needs are one small change in Shading (a thread-scoped services override) and one in Infra (`globalArenaMutex()` in `libRIBCommon` and a reference-counted `CArena::init`/`tini`, O-2), both image-neutral (FR-031).
- **FR-027**: Session, shader and instance lifetimes MUST be stated and tested: what survives the destruction of what, that a released handle is never reused for another object, and that the library holds no pointer into caller memory beyond the call that received it (except a host user context, whose lifetime the caller states).

**Packaging and release**

- **FR-028**: The library MUST be installed in both layouts (self-contained, FHS), exported through the package's targets, `find_package(openRender CONFIG ...)`-able and documented in the package's component list, with imported targets that carry the layout's include directory (spec 043 FR-027's pattern); the image libraries are private to the shared library, so the package config adds no `find_dependency` and the run-time requirements are listed in `INSTALL.md`. Shared only: no static archive is offered (clarified).
- **FR-029**: An **out-of-tree consumer** MUST be part of the tests: a separate CMake project in the test tree, configured against a scratch install made with `DESTDIR` (never `--prefix`: GitHub #23; the install step never writes outside the scratch prefix), built as C and as C++, that compiles an in-memory shader with the compiler library, runs it with the runtime library with its own matrices, attributes and a texture, and checks the result against the in-tree reference; the tree's own layout runs every day, the other layout in an opt-in label (O-12), as spec 043's `Compiler_PackageConsumer` and `Compiler_PackageConsumerFHS`.
- **FR-030**: Documentation MUST be updated with the change: a developer guide for the C API and the wrapper (the header's version-history table is the single source, the guide quotes it and a doc-path check compares them, as `Compiler_DocPaths`), the Hugo site page (Principle VII; no test reads the site, and the guide does not point at it), `NEWS.md`, `ChangeLog.md`, `INSTALL.md`, `DEVNOTES.md`, `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md` (a DB-023 note; DB-024 is unchanged: the consumer uses the public headers only) and a draft of the project `CLAUDE.md` changes for the maintainer to apply (library names, a gotcha), as earlier specs did.

**Packaging of Graphics State and Texturing sources (clarified)**

- **FR-034**: The Graphics State sources the binding needs (`attributes.cpp`, `xform.cpp`, `options.cpp`, `pl.cpp`, `channelRegistry.cpp`, `displayChannel.cpp`, `variableLookup.cpp`, `shaderParameterHooks.cpp` and, found at plan, `declarations.cpp`) MUST be compiled **privately** into `libRSLShade`, hidden visibility, with an export list (`exports.txt` on macOS, `OR_RSLS_API` elsewhere) that exposes only the `orRsls*` functions (the spec 043 pattern). The renderer, `libRSLRuntime` and `libRIBRender` are not re-packaged, and a program that links both `libRSLShade` and the renderer MUST work (a test pins that the two copies do not interpose; compare `Common_StateOwnership`). In 1.0 the two share a process **only serially** (O-11): **every library session MUST be destroyed, with every handle of it released, before `RiBegin`**, on any thread and in every build, so none exists between `RiBegin` and `RiEnd`. The rule is the host program's to keep (the library cannot detect a breach); the C header, the developer guide and the co-link test state it. `libRSLRuntime` leaves no State or Texturing symbol undefined; the standalone contract test needs `state_only_sources` only because it constructs `CAttributes` and `CXform` itself (research R1).
- **FR-035**: The Texturing sources the texture system needs are compiled privately into `libRSLShade` the same way (DB-023: they are not a target of their own); no allowlist line and no renderer-core include is added for them.
- **FR-037 (limits, O-9)**: A session's `maxGridSize` MUST default to 256 points, with a range of 128 to 100,000 (the renderer's own figures); a batch larger than it MUST be refused, never split. A session MUST run up to 8 evaluations at once by default, with a range of 1 to 256; a caller beyond that waits.
- **FR-036 (Principle IV)**: The library adds no function the existing command-line tools cannot reach (`oshader` compiles, `orender` renders and runs shaders in scenes). By the maintainer's ruling no command-line tool is required by this spec, and none is specified; the consumer is test code.

**Behaviour that must not change**

- **FR-031**: With the library built but unused, every image, data file, hash and shader byte MUST be identical to the starting tree on macOS and on Linux; `Shaders_BytesUnchanged`, `ShaderCompilerImmutability`, the visual, parity and determinism suites and `ctest -L architecture` MUST pass unchanged; no reference changes, no threshold widens, no test is disabled. The renderer's services (`CRendererServicesImpl`), `kRendererServicesVersion` (stays `{2, 9, 0}`), `ITracer`, `ShaderGlobals`, the object formats and the plug-in ABIs are untouched, and the tests and build steps of this spec call no `git` (tarball builds have no `.git`).
- **FR-032 (services version, wording shared with spec 041)**: Spec 052 adds no member to `CRendererServices` or `ITracer` and steps no `kRendererServicesVersion`; it stays 2.9.0. Spec 041 reaches the context through a Shading-owned object a hider installs and does not step it for that either; if 041 or a later spec does step it, the adapter absorbs it.
- **FR-032a**: Spec 052 MUST NOT depend on spec 041. The public API MUST be implementable, and its tests green, on master as it is and again after spec 041 lands without a MAJOR step (FR-012, FR-023); where the two meet (lights, new members of the services), the adapter is the only place that changes.
- **FR-033**: No requirement, task or test of this spec depends on the merge (no post-merge step, no merge-commit hash). Registry entries move to Resolved with the spec number and the date; issues close through the maintainer's `Closes #NN` line in the merge commit.

### Key Entities

- **Runtime session**: the opaque handle a consumer creates once and reuses; holds the host service table, the preview settings (shutter, raster, clipping), the shadeop directories, the diagnostics callback, and the scoping of the engine's process-wide state. Nothing global is set by the caller.
- **Host service table**: the versioned function table the editor fills (attributes, options, renderer information, coordinate systems, texture files and images; rays reserved), each member optional, each answer valid until the end of the call that asked.
- **Loaded shader**: an object (file or bytes) the engine has loaded: name, type, format, parameters. Immutable once loaded; keyed by content.
- **Instance**: a loaded shader bound with typed parameter values; the unit that is run.
- **Preview scene**: the lights (light instances with transforms) and the settings an evaluation names.
- **Batch**: the points to shade (a grid or a set) with the engine's per-point fields and presence rules, and the seed.
- **Evaluation result**: the outputs of the shader's type, the diagnostics and the counts.
- **Diagnostic record**: severity, category, the object concerned, message text.
- **API version**: the `OR_ABI_VERSION` of the C API, independent of `kRendererServicesVersion`, the closure ABI, the RSL language level and the library's SOVERSION (D22).

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: An out-of-tree consumer configures, builds (as C and as C++) and runs against a `DESTDIR` install of the tree's layout, then once against the other layout; it compiles an in-memory shader with the compiler library, runs it on a 16 x 16 grid with its own matrices, attributes and a texture, and the result is bit-identical to the in-tree reference. Pass: 100% of the consumer's checks, both layouts.
- **SC-002**: For every shipped shader of each type the first version runs (surface, displacement, light; `arealight` excepted, because area lights are reserved) and each format it loads, an evaluation through the facade on a reference grid is bit-identical to the engine's own result for the same bytes, batch and answers: 0 differing values across the corpus, on macOS and Linux (Ubuntu 24.04, GCC 13, `-Werror`).
- **SC-003**: The compile-and-run flow of US1 creates no file: run in an empty scratch directory with the temporary directory pointed at another empty one, both are still empty afterwards.
- **SC-004**: The probe set of US2 shows, for each service family the first version offers, that the editor's answer reached the shader (the probe shaders' values equal the editor's), and, with the family left out, that the documented unavailable behaviour holds: 100% of probes in both formats.
- **SC-005**: A corpus of at least 25 malformed inputs (the list of US5 scenario 1) returns a failure with at least one structured diagnostic each, the process alive, nothing written to stdout or stderr, and the following call correct; a grep of the facade's sources finds no `exit(` or `abort(` and no write to stdout or stderr (a text-matched allow-list, as spec 043's).
- **SC-006**: Two sessions with different services, run one after the other and from two threads, give results equal to each session alone in its own process: 0 of the shipped-shader corpus differ.
- **SC-007**: Loading changed bytes under an unchanged name 1,000 times in one process runs the new code each time and grows resident memory by less than a bound measured in implement Phase 3 (tasks Phase 7) and never raised afterwards (O-7).
- **SC-008**: `ctest -L architecture` passes on both platforms with no line added to `allowlist.txt` and no metric raised; `Link_InfoRuntimeNotCoLinked` passes with the new library among the images it checks, and its new case (the library linked with `libRSLInfo`) is caught; a program that links the compiler, the runtime library and `libRSLRuntime` launches, compiles, loads and runs on both platforms.
- **SC-009**: With the library built and unused, the everyday run (`-LE 'determinism-sweep|gi_determinism_long'`) is green on both platforms with the failing set of master and no new failure; every image, data file, hash and shader byte equals master's (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability` unchanged); no reference changes, no threshold widens, no test is disabled.
- **SC-010**: The API version query returns the value the header's history table states; the header, the developer guide and the installed header agree (a doc-path check); a binary built against it runs against a library reporting a non-breaking MINOR and is refused by one reporting a different MAJOR.
- **SC-011**: The no-JIT configuration builds the library, its tests and the consumer, and the capability query reports no `slo`; the JIT configuration reports it.
- **SC-012**: A preview scene of one surface and two lights gives the engine's `illuminance` result bit for bit (US4 scenario 2), and the same test passes unchanged after spec 041 lands: 0 differences before and after.

## Assumptions

- **A facade, not a rewrite.** The engine's execution, binding and loaders are used as spec 033 left them; this spec adds a public layer, an adapter that implements `CRendererServices` for it, and tests. It adds no member to `CRendererServices` or `ITracer` and no step of their version (FR-031, FR-032).
- **Spec 026's interfaces stay internal C++** (the brief and D25): the public host table is its own, smaller, versioned table; the mapping to `getAttribute`, `getMessage`, `getMatrix` and the texture system is the adapter's.
- **The compiler is spec 043's**: this spec calls `libRSLCompile` only in its consumer and tests; it adds nothing to it. Compile-time metadata equality is spec 043's SC-005; this spec compares the runtime's own parameter list against it (FR-018).
- **Unix-like platforms only** (Principle VI): macOS and Linux; no Windows support.
- **No CLI front end is added** (maintainer's ruling at clarify, FR-036): the consumer is test code, and Principle IV is satisfied because the library adds no function the existing tools (`oshader`, `orender`) cannot reach.
- **Surface, displacement and light are the first shader types** and a grid and a point set the first batch shapes, (clarified); volume, imager and transformation shaders, photon maps, the irradiance cache and 3D textures are not offered in the first version.
- **Depends on specs 026, 033 and 043, all merged.** The versioned services (026), the shading system and loaders (033) and the compiler library (043) are used as they are on master.
- **Linux validation is a stage of the implement phase**, run by the coordinator's usual Linux procedure; this spec fixes the criteria (SC-002, SC-006, SC-008, SC-009).
- **Issues close at merge** through the maintainer's `Closes #NN` (#92 at least); no requirement here depends on that step.

## Dependencies and Risks

- **Spec 041 (light service), in parallel.** It is planned; it adds a light service in Shading, reaches a context through a hider-installed Shading object and refactors `iterateLights` into helpers with the same statements. Overlap risks: (1) FR-023's light instances: if 041 changes how a classic light is registered with the attributes (the list `registerLight` and `CAttributes` hold today) the adapter changes, not the API; (2) new pure virtual members of the services, if any step is ever made, would break the adapter's build and must get defaults in the adapter, not in the public table; (3) `kRendererServicesVersion` may move under other specs (it moved nine times in the earlier specs; 052 itself steps nothing), so no public type may mirror an engine struct by layout, only by meaning (FR-014's mirror test is by field, not by size); (4) both specs edit `shading.h`/`shading.cpp`, `rslo.y` and `sloLoader.cpp`; whichever merges second resolves it (plan.md's overlap table). Neither edits `domain-map.txt`. The public lights API stays as small as FR-023 says to keep these costs at the adapter.
- **Graphics State sources outside the renderer.** Resolved by decision (FR-034): compiled privately into the library. Residual risk: two copies of the State code in a process that links both the library and the renderer (hidden visibility and a test). The `libRSLRuntime` undefined-symbol list holds no State symbol (read on macOS; implement Phase 0 reads it on Linux).
- **Texturing is not a target of its own** (DB-023): FR-015 and FR-035 compile its sources privately into the library, which makes libtiff, libpng and optionally OpenEXR private dependencies of the library.
- **Process-wide engine state** (default services, diagnostic sink, `globalArena`, shader description cache): scoping it per session is the largest part of FR-026. It takes a small change in Shading (a per-call, per-thread installation scope) and one in Infra (the arena lock, O-2), both image-neutral and proven so (FR-031). The shader description cache is name-keyed (GitHub #167): content-keyed in-memory loads (FR-016) use a `ShadingSystem` per loaded shader, and the file route of the renderer is unchanged.
- **In-memory loading** needs the `.rslo` and `.slo` loaders to read a buffer (today they read a path): a change inside Shading's loaders that must be byte-neutral for the file path (clarified: buffer entry, FR-016).
- **A moving target in the public name space.** The names the facade takes (library, header, C prefix, C++ namespace, labels) do not collide with `libRSLRuntime`, `RSLShading.h` or `rslo.h`; they are confirmed (O-8).

## Questions Answered

No question is open. The specify stage's twelve were answered at clarify (Session 2026-12-09) and the plan stage's twelve at plan (Session 2026-12-10).

| Specify question | Answer |
|---|---|
| Q1 formats | `.rslo` and `.slo`, `OR_STATUS_UNSUPPORTED` without the JIT |
| Q2 networks and closures | reserved |
| Q3 textures | option C: the engine's texture system over editor-named files plus editor-supplied level-0 images (O-3); the editor never filters |
| Q4 name, place, form | `libRSLShade`, shared, links `libRSLRuntime`, never `libRSLInfo`, no static archive (O-8) |
| Q5 threading | B, with one small image-neutral change in Shading and one in Infra (O-2) |
| Q6 loading | a buffer entry in both loaders |
| Q7 API version | 1.0.0 |
| Q8 lights | light instances with a transform |
| Q9 types and shapes | surface, displacement and light; grid and point set |
| Q10 the old stub | `RSLShading.h` unchanged |
| Q11 CLI | none (FR-036) |
| Q12 limits | the batch and slot limits of FR-037 (O-9); the memory bound is measured in Phase 3 (tasks Phase 7, O-7) |

## Decisions Recorded at the Specify Stage

Placements chosen from the brief and the decision list, with the reason, so a reviewer can overrule one cheaply. The clarify and plan sessions above decided the rest.

- **D-spec-1: domain Shading** (D30 part 2: "the public compiler/runtime libraries live in Shading, no amendment"). The brief states it; the allowed-dependency table is unchanged.
- **D-spec-2: spec 026's interfaces stay internal and the facade is a curated table, not `CRendererServices` itself (confirmed by the maintainer at clarify).** D25 says the library is "over ShadingSystem + RendererServices", and spec 026's header says its types name `CVariable`, `CTextureSystem`, `CDSO` and so on; a public header cannot name them (FR-004), so "the editor implements the services" is realised as a smaller table plus a library-owned adapter (FR-011, FR-012). This is how D25's wording is read here; the maintainer confirmed this reading at clarify.
- **D-spec-3: the API version is independent** (D22; the brief's "versioned semver from day one"); its start value is 1.0.0 (clarified).
- **D-spec-4: a colour crosses as an array plus a channel count** (D18, which applies to "new interfaces").
- **D-spec-5: no change to `CRendererServices`, `ITracer` or `kRendererServicesVersion`** (the brief: "no new allowlist lines; with the library unused every byte is identical"; spec 041, in parallel, steps the services no more than this spec does).
- **D-spec-6: the acceptance consumer links the compiler and the runtime libraries in one process**, which spec 043's FR-026 made possible; `libRSLInfo` is out of the link (gotcha 42).
