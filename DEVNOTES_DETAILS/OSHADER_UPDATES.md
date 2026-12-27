# oshader Compiler Updates

## Recent Improvements

The `oshader` shading language compiler has undergone a major architectural refactor to move beyond a simple stack-based VM code generator towards a modern, IR-centric compiler infrastructure.

### Intermediate Representation (IR)

The compiler now builds an internal Intermediate Representation (IR) before final code emission. This IR is structured similarly to LLVM's module/function/basicblock hierarchy, allowing for advanced analysis and transformation passes.

- **IRModule:** The top-level container for a compiled shader.
- **IRFunction:** Represents `Init` and `Code` blocks, as well as user-defined functions.
- **IRBasicBlock:** A sequence of instructions with a single entry and exit.
- **IRInstruction:** A decoupled operation that is architecture-neutral.

### Optimization Passes

The move to an IR-based backend has enabled several critical optimization passes:

- **Constant Folding (`CConstFoldPass`):** Evaluates constant expressions at compile time.
- **Common Subexpression Elimination (`CCSEPass`):** Detects and removes redundant calculations by reusing previous results. CSE is applied per-basic-block (intra-block only); cross-block substitution would require dominator analysis that the current IR does not encode.
- **Dead Code Elimination (`CDCEPass`):** Removes instructions that do not affect the final output or state.
- **Uniform Lifting (`CUniformLiftingPass`):** Moves calculations that only depend on uniform variables out of varying execution contexts, significantly improving performance for complex shaders.

#### CSE Pass — Block-Local Scope (Bug Fix)

An early implementation of `CCSEPass` maintained a single shared `exprMap` across **all** IR basic blocks. When a constant load (e.g., `vufloat tmp 0`) appeared inside an `if`-branch block, the CSE would cache it and then replace identical loads in subsequent blocks — even blocks on paths that never executed the branch. This silently corrupted the output `.rslo` for any shader containing if/else branches with constant-zero initializations.

The concrete victim was `windowhighlight.sl`: the y-range ELSE branch cached `"vufloat||0" → yfract`, and the x-range code (a different block) had `vufloat tmp 0` replaced with `moveff tmp yfract`, making the x-range test compare against `yfract` (0 or non-zero depending on the y-branch taken) instead of against the literal `0`.

**Fix** (`src/oshader/passes/passCSE.cpp`, `cseFn()`): `exprMap.clear()` is called at the start of every `IRBlock` iteration, restricting CSE to intra-block scope. The `defsSeen` set remains shared across blocks (it is used only for invalidation bookkeeping, not value propagation).

```cpp
for (IRBlock &blk : fn.blocks) {
    // Local (intra-block) CSE only: cross-block substitution requires
    // dominator analysis that the IR does not currently encode.
    exprMap.clear();
    for (IRInstr &instr : blk.instrs) { …
```

### Shader Built-In Scope Enforcement

The compiler now enforces which shader types each RenderMan built-in variable is valid in. This catches category errors at compile time (e.g., using a light-shader variable inside a surface shader) rather than silently producing an incorrect shader.

**`globalVarScope` map** (`src/oshader/rslo.h`): A new `std::unordered_map<std::string, int> globalVarScope` member on `CScriptContext` stores per-variable scope bitmasks (`SLC_SURFACE`, `SLC_LIGHT`, `SLC_VOLUME`, `SLC_IMAGER`, etc.). Populated by `addGlobalVariable()` — a non-zero `scope` argument records the mask; zero means valid everywhere.

**`getVariable()` restructure** (`src/oshader/rslo.cpp`): Previously the scope check only ran when the variable was found in the `lastFunction` or `globalVariables` lists; variables resolved via the `rootFunction` fallback bypassed it entirely. The function is now structured so the scope check runs unconditionally after *any* successful lookup:

```
lastFunction->getVariable()  ─┐
globalVariables search        ├─ if still nullptr → rootFunction->getVariable()
                               └─ then scope check on whatever was found
```

**Scope table corrections** (`src/oshader/rslo.cpp`):

| Variable | Before | After |
|----------|--------|-------|
| `Ps` | `SLC_SURFACE \| SLC_LIGHT` | `SLC_LIGHT` |
| `Ci` | `SLC_SURFACE \| SLC_VOLUME` | `SLC_SURFACE \| SLC_VOLUME \| SLC_IMAGER` |
| `Oi` | `SLC_SURFACE \| SLC_VOLUME` | `SLC_SURFACE \| SLC_VOLUME \| SLC_IMAGER` |
| `alpha` | `SLC_SURFACE \| SLC_DISPLACEMENT \| SLC_LIGHT \| SLC_VOLUME` | + `SLC_IMAGER` |
| `ncomps` | `SLC_SURFACE \| … \| SLC_VOLUME` | + `SLC_IMAGER` |
| `time` | `SLC_SURFACE \| … \| SLC_VOLUME` | + `SLC_IMAGER` |
| `dtime` | `SLC_SURFACE \| … \| SLC_VOLUME` | + `SLC_IMAGER` |

The corrections for imager variables prevent false rejections — `Ci`, `Oi`, `alpha` are primary outputs of imager shaders and must remain accessible in that context.

### Filename Convention and Subsystem Rename (.rslo)

To align with modern RenderMan standards (RISpec 3.2+) and prepare for Open Shading Language (OSL) integration, the compiled shader extension has been changed from `.sdr` to `.rslo` (RenderMan Shading Language Object). 

Following this extension change, a major architectural refactor renamed the entire shader compiler and info subsystem from the `sdr` naming convention to `rslo`:
- **Directory Structure**: `src/sdr/` was renamed to `src/rslo/`, and `src/sdrinfo/` became `src/rsloinfo/`.
- **Tooling**: The compiled shader inspection tool is now `rsloinfo` (formerly `sdrinfo`).
- **Internal Symbols**: All internal identifiers, types, and files (e.g., `sdrEmitter.cpp` → `rsloEmitter.cpp`, `sl.y` → `rslo.y`) have been updated to the `rslo` convention.

The renderer maintains backward compatibility by attempting to load `.rslo` first, followed by `.sdr`. The `oshader` compiler also supports a `--legacy-sdr` flag for workflows requiring the old format.

### Supertexmap Shader

The new `supertexmap` surface shader (`supertexmap.sl`) provides a high-performance, multi-channel texture mapping solution.

- **Per-Channel Mapping**: Supports independent texture maps for color (`Cs`), opacity (`Os`), specular (`Ks`), and displacement.
- **Float Texture Support**: Leverages updated SLH helpers (`GetFloatTextureAndAlpha`) for high-precision scalar channels.
- **Projection Modes**: Includes built-in support for multiple projection types: `st`, `planar`, `perspective`, `spherical`, and `cylindrical`.
- **Utilities**: Integrated with `math_utilities.slh` for advanced matrix-based coordinate transformations.

---

## LLVM JIT Shading Engine

`oshader` can now compile RSL shaders to LLVM bitcode (`.slo`) using the `--jit` flag.
The JIT runtime in `libRSLRuntime` (formerly `libshader_shading`, renamed by spec 033) loads `.slo` files at render time and executes
them natively via LLVM LLJIT, sharing the same `op_*`/`rsl_*` C-linkage runtime ABI used
by the `.rslo` interpreter.

### Library structure (`src/libshader/`)

| Directory | Contents |
|-----------|----------|
| `compiler/` | Shader compiler (moved from `src/oshader/`) |
| `runtime/` | the `.rslo` inspection parser (`rsloGet`/`rsloDelete`, moved from `src/rslo/`), an object library inside `libRSLInfo`; **not** the loader |
| `metadata/` | the shader-metadata API (`ShaderMetadata.h`) and its readers; builds `libRSLInfo` (formerly `libshader_runtime`, spec 033) |
| `shading/` | the shading engine and both shader loaders (`parseShader`, `parseSloShader`), JIT-callable `op_*` / `rsl_*` ops, builtins, coordinate transforms, `ShadingSystem` (spec 033); builds `libRSLRuntime` (formerly `libshader_shading`) |
| `include/openrender/` | API headers: `RSLShading.h`, `RSLShadingState.h`, and the internal `ShaderMetadata.h` (not installed) |

### Compiler output: `oshader --jit`

Produces a `.slo` file alongside the `.sl` source. The file is LLVM bitcode (magic bytes
`0x42 0x43`). Embedded metadata includes: shader name, shader type, `usedParameters`
bitmask (bit-encoded list of RSL global variables the shader reads), and parameter default
values for each declared parameter.

The runtime reads the metadata at load time (`parseSloShader()`, called by the JIT backend, `sloBackend.cpp`) and populates the
`CShader` description in the same way the `.rslo` parser does (`CShader` is backend-neutral since spec 033; the JIT entries live in its `CSloPayload`). JIT entry points:
- `initFn(int n, void*** stuff, int* tags)` — runs parameter defaults at shader-bind time
- `codeFn(int n, void*** stuff, int* tags)` — runs per-shading-context at render time

`stuff[0]` = constants, `stuff[1]` = globals, `stuff[2]` = locals (RSL variables).

### CLLVMEmitter phases (`src/libshader/compiler/llvmEmitter.cpp`, moved from `src/oshader/llvmEmitter.cpp` — see `libshader Phase A extraction` below)

| Phase | Opcodes added |
|-------|--------------|
| A | literals, vufloat/vuvector, moveff/movevv, arithmetic, math builtins (noise, smoothstep, clamp, pow, mix, sqrt, abs, sign, mod, floor, ceil, round, step, max, min) |
| B | control flow: ifbegin/ifend/elsebegin/elseend, forbegin/for/forend |
| C | lighting model: diffuse, specular, ambient; illuminate/solar prologue/epilogue; 6 C-linkage light dispatch wrappers; faceforward, normalize, cross, dot, length, reflect, fresnel |
| D | illuminance loop: illuminance_begin/next/end, lightsource; coordinate transforms (pfrom, ptransform, vtransform, ntransform); spline, area, calculatenormal, depth |
| G | cellnoise: 8 batch variants (`rsl_cellnoise_f_f`, `_f_p`, `_v_f`, `_v_p`, `_f_ff`, `_f_pf`, `_v_ff`, `_v_pf`) |
| H | `specs/011-jit-opcode-parity`: explicit-colorspace color/matrix constructors (`cfrom`, `mfrom`) and fixed `ctransform`'s misrouting into the point-transform (`pfrom`) family; matrix arithmetic/constructor opcodes; comparison/logic opcodes (`veql`, `vneql`, `meql`, `not`, `xor`, ...); array move opcodes; `gather()`/`gatherElse`/`gatherEnd` (new loop/CFG scaffolding, modeled on the Phase D `illuminance` loop lowering) |

**Correction (2026-08-21):** this section previously stated "Unrecognised
opcodes emit a once-per-shader-per-opcode warning; the instruction is
skipped." This is false — confirmed by direct inspection of
`emitFunction()`'s dispatch chain, which has no final `else` and no warning
mechanism of any kind. An opcode with no matching case is silently skipped
with **zero** diagnostics: no emitted IR, no log line, no error. This was in
fact the exact root cause of the `cfrom`/`mfrom` silent-drop bugs documented
in `BUGS.md`'s Resolved Bugs — see `specs/011-jit-opcode-parity/` and
`specs/011-jit-opcode-parity/lessons-learned.md` §7. Treat any future
"opcode has no dispatch case" gap as silent by default; the coverage-guard
test (`test_opcode_coverage.cpp`, `ctest -L libshader`) is what actually
catches these now, not a runtime warning.

### Runtime fixes

**lightTags** (`src/ri/shading.cpp`): `callDiffuse` and `callSpecular` now check
`light->lightTags[i]` before accumulating per-vertex contributions. Without this check,
non-illuminated vertices received garbage `L` (uninitialized `savedState[0]`) and stale
`Cl` from adjacent illuminated vertices, causing reddish tint and wrong shadow boundaries.

**jitSetInitXform** (`src/libshader/shading/rslOps.cpp`, `src/ri/init.cpp`): At
shader-bind time `libshader::activeContext()` is null (no render thread is active yet).
A `thread_local` pair of matrix pointers (`s_jit_init_from`, `s_jit_init_to`) is populated
by the shader's bind-time init (`rsloInit.cpp`/`sloBackend.cpp`, moved into Shading by spec 033; it was `CRendererContext::init()`) before calling `jitInitEntry`, allowing `op_pfrom("shader")`
to resolve the shader→world matrix for space-qualified parameter defaults (e.g.,
`point "shader" (0,0,1)` in `somewood.sl`). Cleared to null after `jitInitEntry` returns.

**Transform direction** (2026-07, moved here from the old ChangeLog): `op_vtransform`, `op_ntransform` and
`op_ptransform` picked the from/to matrices the wrong way round for the direction of the space conversion; they now
select them as the interpreter does. The same round of JIT work added the token constants `RI_FILTER`,
`RI_PIXELFILTER`, `RI_MODE`, `RI_CONTINUOUS`, `RI_PRECOMPUTED`, `RI_DEFAULT`, `RI_DEFAULTLIGHT` and `RI_GEOMETRY`
(`src/ri/parse/ri.h`, `src/common/riVocabulary.h`), and `debug_openrender.sh` began forwarding the caller's `OPTS` to the renderer.

**macOS symbol retention:** `op_*` and `rsl_*` functions in the static
`libshader_shading.a` have no C++ call graph references (they're only called
from JIT-generated code), so `ld` is free to dead-strip them on macOS.
`CLLVMJitEngine::addProcessSymbol()` exists as the intended retention
mechanism, but as of `specs/011-jit-opcode-parity` it has zero callers — the
`src/ri/jitSymbolRetain.cpp` file this section previously cited as wiring it
up via a `__attribute__((constructor))` **does not exist** in the repository
(correction, 2026-08-21). In practice, every existing `.slo` test currently
resolves its `op_*`/`rsl_*` symbols at JIT bind time through LLVM's
`DynamicLibrarySearchGenerator::GetForCurrentProcess()` alone, with no
observed dead-stripping failures — CLAUDE.md's macOS JIT symbol
dead-stripping gotcha describes this as the retained/working state, but the
*mechanism* it names should be read as "verify each new `op_*` symbol
resolves at bind time" rather than "a constructor-registration file exists."
If a future `op_*` addition fails to resolve, wire up
`addProcessSymbol()` for real at that point rather than assuming the
described file already does it.

### sloinfo

`sloinfo` (`src/sloinfo/sloinfo.cpp`) is a unified shader inspector that auto-detects file
format from the first bytes:
- `0x42 0x43` (LLVM bitcode magic) → the `.slo` reader of the shader-metadata API
- anything else → the `.rslo` reader of the same API

Since spec 033 `sloinfo` reads shaders through `describeShaderFile()` (`ShaderMetadata.h`) only and links `libRSLInfo`, whose shared
build holds both readers (the `.rslo` inspection parser and the bitcode metadata probe); `libRSLInfo_static` is the `.rslo` half only
(a `.slo` request answers `Unsupported`, as in a JIT-less build). `sloinfo` itself carries no LLVM.

Reports shader name, type, parameters (name, type, storage class, default value).
`rsloinfo` is a compatibility symlink to `sloinfo` for the `.rslo`-only inspector workflow.

**Linking (`libshader_jitmeta`, history: the macOS eager-bind crash)**. Since spec 029 `libshader_shading` imports no renderer symbol (no `-undefined dynamic_lookup`), so the crash below cannot recur; the split stays because `sloinfo` needs neither the LLVM JIT nor a renderer. The story as it was: `sloinfo`/`rsloinfo` deliberately
do not link `libri` or the full `libshader_shading` .dylib. For `.slo` inspection they need
only `CLLVMJitEngine::extractMetadataFromFile()`, a pure LLVM-bitcode metadata probe with no
`ri`/`CRenderer` dependency — but macOS dyld binds *all* data/vtable/RTTI cross-library
references in a loaded image eagerly at load time, regardless of whether the owning code path
ever executes. Linking the whole `libshader_shading` .dylib (whose then-existing `-undefined dynamic_lookup`
symbols like `CRenderer::globalMemory`, `stats`, and RTTI/vtables for `CTraceBundle` et al. are
meant to resolve only once `ri.dylib` loads it) therefore aborted `sloinfo` at startup even
though the metadata probe itself never touched those symbols. Fix: `extractMetadataFromFile`/
`extractMetadataFromModule` were split out of `llvmJit.cpp` into `llvmJitMetadata.cpp`, built
into a new minimal static library `libshader_jitmeta` (LLVM `core`/`bitreader`/`support` only);
`sloinfo` links `libshader_jitmeta` instead of `libshader_shading`. See
[BUGS.md](BUGS.md) for the full crash writeup.

*Since spec 033:* `libshader_shading` is `libRSLRuntime`; `libshader_jitmeta` is the internal static library `libRSLJitMeta`
(the old name stays an `ALIAS` for one release); and `sloinfo` reads shaders through the metadata API only (`ShaderMetadata.h`),
linking `libRSLInfo`, whose shared build holds the `.slo` probe (LLVM sits inside that library, not in `sloinfo`). `libRSLInfo` and
`libRSLRuntime` are never linked into one program (`Link_InfoRuntimeNotCoLinked`): both define the flex/bison `rslo*` globals.

### Shader format selection

Three-tier priority chain (highest first), evaluated in `ShadingSystem::resolvePreference()` (`libshader/shading/shadingSystem.cpp`, spec 033):

| RIB / mechanism | Syntax | Scope |
|-----------------|--------|-------|
| Per-primitive attribute | `Attribute "shade" "shaderformat" ["slo"]` | One primitive block |
| Global scene option | `Option "shaderformat" "default" ["slo"]` | Entire RIB scene |
| Compile-time default | `#define OPENRENDER_DEFAULT_FORMAT "rslo"` in `config-cmake.h.in:37` (a literal, not an environment variable or a CMake cache entry) | Renderer startup |

`Attribute "shade" "shaderformat"` sets the format for the current attribute block only.
`Option "shaderformat" "default"` sets the scene-wide default before `WorldBegin`; it is
overridden by any `Attribute` within the scene. `OPENRENDER_DEFAULT_FORMAT` acts as the
fallback when neither is specified. The preferred format is tried first, then the other registered formats by priority; a format
this build cannot offer (a `slo` preference in a JIT-less build) warns once and the next format loads the shader. The loaded-shader cache is keyed by name and format
([#167](https://github.com/juvenal/openrender/issues/167), fixed): one name asked for in two formats in one scene is two shaders, each object
getting the format its own preference resolves to (`ShaderFormat_Precedence` and `ShadingSystem_CacheFormat` pin it).

### Structured logging environment variables

| Variable | Values | Effect |
|----------|--------|--------|
| `ORENDER_INSTR_LEVEL` | `debug`, `info`, `warn`, `error` | Minimum log level |
| `ORENDER_INSTR_OUTPUT` | `stderr`, `stdout`, or file path | Log destination |
| `OPENRENDER_DUMP_JIT_IR` | any non-empty value | Print IR after each pass to stderr |

### Visual regression tests

87 scenes registered under the `visual` CTest label (threshold 20/255 block-average;
up from 43 following `specs/011-jit-opcode-parity`'s opcode-coverage sweep and
`specs/010-full-subdivision-support`'s cross-hider parity suite). Includes `.slo` JIT
variants for all material shaders (matte, wood, blue_marble, brushedmetal, somewood,
full-metal) plus per-construct `.slo` probes added by spec 011 (array-ops, matrix-ops,
comparison/logic, gather) compared against their `.rslo` reference images. New somewood
reference TIFs: `examples/rib/tests/references/teapot-somewood-reyes.tif`,
`teapot-somewood-raytrace.tif`.

**Known performance gap (SC-006, spec 011 not met):** the JIT is at parity-or-slower
than the `.rslo` interpreter (1.05-1.46x wall-clock) for every construct family fixed by
spec 011, tracking uniform-computation density in the shader, not construct identity or
scene scale. Root cause: `execute.cpp`'s opcode macros skip their per-vertex loop
entirely for uniform-classified instructions (`if (code->uniform) { expr; }`, runs
once); `emitFunction()`'s `emitBin`/`emitUn`/`emitTern` dispatch lambdas — the pattern
nearly every JIT opcode uses — have no equivalent and always pass the full `numVerts` to
the wrapped `op_*` call. See `specs/011-jit-opcode-parity/lessons-learned.md` Phase 10
for the full investigation; recorded as a documented residual, planned for its own
follow-up spec.

**Update (`specs/012-jit-parity-followups`, US2): the identified fix was implemented
and verified correct, but did not close the gap.** A `collapseArgs` helper was added to
`llvmEmitter.cpp` that inspects an operand's uniform classification at emission time and,
when uniform, calls the wrapped `op_*` with `n=1, tags=nullptr` instead of the live
`numVerts`/tag pointer — applied across the `emitBin`/`emitUn`/`emitTern` arithmetic
sites plus the `DEFFUNC`/`DEFSHORTFUNC` builtin dispatch sites (23 of 84 call sites
qualified as uniform-classified and were collapsed; the remainder — `ambient`/
`diffuse`/`specular`/`lightsource`/`phong`/`area`/`calculatenormal`/`depth`/a
zero-real-use `DEFSHORTOPCODE` family — were deliberately excluded, each for a
documented reason). Correctness was verified at both the IR level (23/84 sites
correctly collapsed, zero forbidden `n=1`-with-live-`tags` combinations) and the
rendered-output level (a purpose-built discrimination scene flipped from a 32.80
block-avg failure to a 4.92 pass; the full 91-scene visual suite showed zero
regressions). **`ctest -L perf-manual` re-run after the fix still shows 1.06-1.45x
ratios** — statistically indistinguishable from the original 1.048-1.464x above — so
SC-004/SC-005/SC-006 remain unmet. The collapse only reaches uniform-classified
*array-declaration prologue* call sites; the per-vertex *varying-body* cost that
actually dominates shading wall-clock time was never uniform-classified to begin with,
so the collapse has nothing to act on there. See
`specs/012-jit-parity-followups/measurements.md` (US2/T023-T037) for the full data and
`specs/011-jit-opcode-parity/lessons-learned.md`'s Phase 10 addendum for the mirrored
writeup.

### Light-iteration convergence (`specs/012-jit-parity-followups`, US3)

Prior to this spec, `illuminance`'s light-iteration logic existed as two independent
copies: a macro form (`runLightsTemplate` in `execute.cpp`, used by the `.rslo`
interpreter) and a method form (`CShadingContext::runLights`/`runCategoryLights` in
`shading.cpp`, used by five JIT call sites — `callDiffuse`, `callSpecular`,
`prepareDiffuse`, `setupIlluminance`, `jitIlluminanceBegin` — reached from the
`diffuse()`/`specular()`/`ambient()`/`illuminance()` builtin paths, not just
`illuminance()` alone). These were hand-synced rather than genuinely shared, which is
exactly the delegation gap this project's parity constraint (FR-010) exists to close.

Both copies were converged into a single implementation, `CShadingContext::iterateLights`
(`shading.h`, two overloads), reached by both the interpreter's macro wrappers
(`execute.cpp`, now two-line delegations) and all five JIT call sites. Two semantic
divergences between the old copies were resolved by adopting the interpreter's (stricter)
semantics, per FR-011's "interpreter is the reference" rule: the cache-validity predicate,
and whether an uncategorised light is included under `invertCatMatch`. Both divergences
are output-neutral for every JIT-lowered `illuminance` opcode form in current use, since
none of them reach the category operand on the JIT side to begin with (`IlluminationCat2`,
the only form that carries one, discards it in the interpreter too — a separate, deferred
defect, not fixed here).

Two related gaps were found and deliberately left open as spec-013 candidates (each needs
its own empirical repro before a fix): the interpreter's 6-operand `illuminance` form
silently discarding its category argument, and the JIT emitter never lowering the
3-/4-operand `illuminance` forms at all. See
`specs/012-jit-parity-followups/contracts/light-iteration.md` §4.

### Illumination hook and `solar()` under the JIT (`specs/024-shading-services-routing`, US1)

A hider that sets `HIDER_ILLUMINATIONHOOK` (the photon hider) wants every `illuminate()`/`solar()`
construct handed to it through four virtual hooks on `CShadingContext` (`illuminateBegin`,
`illuminateEnd`, `solarBegin`, `solarEnd`). The interpreter always did that; the JIT never read the
flag, and the photon pass crashed in `jitIlluminateBegin` because it read `costheta`, which the photon
hider never sets. Changes:

- **One query for both backends.** `CShadingContext::rendererIlluminationHook()` (backed by
  `CRendererServices::hasIlluminationHook()`) replaces `rendererHiderFlags() & HIDER_ILLUMINATIONHOOK`
  in the six interpreter macros, and the JIT begin and end functions (`jitIlluminateBegin`,
  `jitIlluminate3Begin`, `jitSolarBegin`, `jitIlluminateEnd`, `jitSolarEnd`) check it first. When it is
  on, they only call the hook and touch neither `Ns`, `costheta`, the tags, the counts nor `L`. It is
  evaluated at every begin and end and never cached in compiled code. The contract is
  `specs/024-shading-services-routing/contracts/illumination-hook.md`.
- **`op_solar0_begin`.** `solar()` with no arguments compiles to a `solar` instruction whose only
  operand is its label. The emitter used to find no `Nf`/`thetaf` and silently skip the begin call, so
  `L` was never set (red diff 201.62 on `solar0`). It now emits `op_solar0_begin(tags, n, numActive*,
  numPassive*)` (`rslOps.h`, `CShadingContext::jitSolar0Begin`): with the hook on it calls
  `solarBegin(NULL, NULL)`, otherwise it mirrors `SOLAR1EXPR_PRE` (`L = Ps` for active points, tags
  incremented for tagged ones, no culling). **Corrected 2026-12-06 (spec 060):** `L` is no longer
  `Ps`: a no-argument `solar()` sets `L` through `solarCone.h` (`src/libshader/shading/solarCone.h`),
  a cone of PI around the placeholder axis `(0, 0, 1)`, with `L` the world-bound diagonal long,
  along the direction nearest the receiver's `illuminance` axis; the tags and the absence of culling
  are as before.
- **A hard emitter error.** An `illuminate` with other than 2 or 4 operands, a `solar` with other than 1
  or 3, or operands that do not resolve now fail `oshader --jit` with a diagnostic naming the mnemonic,
  instead of being skipped; `LibShader_IlluminationOperands` drives it with hand-built `IRModule`s.
- **Dead code removed.** The six `rsl_illuminate_begin_1`/`_3`/`rsl_illuminate_end`/
  `rsl_solar_begin_1`/`_2`/`rsl_solar_end` wrappers in `rslBuiltins.{h,cpp}` had no callers (and so did
  the `callIlluminate*`/`callSolar*` helpers they used); they and the unused
  `CRendererServices::hiderFlags()` are gone.
- **Tests.** `Visual_photon-parity` and `-slo` (a photon pass, then a raytrace of the map it wrote; the
  JIT variant matches the interpreter at 0.00 with a 2 009 546-byte map; rendered at `-t:1` because the
  photon hider has a known race, see BUGS.md), `Visual_solar0` and `-slo`, and
  `ShadingParity_IlluminationHook`, which runs the four forms through a probe context with the hook on,
  off and toggled.

### `texture()`, `environment()` and `shadow()` under the JIT (spec 027)

- **ABI.** `op_texture_{f,c}_v3`, `op_texture_full_{f,c}_v3`, `op_environment_{f,c}_v3` and `op_shadow_{f,c}_v3`
  (`rslOps.h`) replace the `_v2` entry points, which are deleted so a `.slo` compiled before fails to bind. After the
  positional operands (the name, the channel operand every form carries, the coordinates or `D`/`Ps` as operand 2) they take
  `n`, `tags`, the call's optional parameter list (`names`, `values`, `steps`, `isVarying`, `numPairs`) and the call site,
  as `op_trace_*_v3` does. The emitter picks the entry point from the instruction's prototype (the destination type and, for
  `texture()`, the number of coordinates), never from the operand count.
- **Run time.** `CShadingContext::jitTexture()`/`jitEnvironment()` bind the list with `jitParameterList<CTextureLookup>()`/
  `<CEnvironmentLookup>()`, build the footprint with the helpers the interpreter's macros share (`libshader::textureCorners`,
  `environmentCorners`, `textureCalls.h`), and run the texture-system sequence; `"raytrace"` and the shader's own name trace.
- **Variable lookup.** A shader's own parameter or local now shadows a built-in variable of the same name (the emitter used to
  let the global win).
- **`textureinfo()`.** The result-type letter is the last one of the prototype once an optional `!` is stripped.

---

## Light shaders under a bound area light (spec 057)

A light made by `AreaLightSource` (a *bound* light) runs once per sample, 0-D, over points on its emitters, under the interpreter and
under the JIT (`CShadingContext::iterateBoundAreaLight`, `shading.cpp`). What a light shader sees:

- **The light-surface globals** `P`, `N`, `Ng`, `dPdu`, `dPdv`, `u`, `v`, `s`, `t` (and `time`) are those of the sampled emitter point,
  in camera space, with the emitter's own orientation and (if it has them) its `st`; `Ps`, `I`, `E` and the rest are the lit point's.
  The lit surface's own `P`, `N` and varyings are not touched while a light runs: the swap is of the varying table the two backends
  read. `Du()` and `Dv()` of these globals are 0 (decision D-8: there is no neighbour sample).
- **What the renderer adds** is exactly `V / (n p_A)` on each pushed `Cl` (the binary visibility, the sample count, the density by
  area). It adds no emitter cosine and no `1 / r^2`: the shipped `arealight.sl` computes `N . normalize(L) / (L . L)` inside
  `illuminate(P, N, PI/2)` and is correct as it stands.
- **No workaround is needed.** Gotcha 10 (`illuminate(P, axis, angle)` only works when `axis` is the global `N`) and gotcha 11 (the sign of
  `L`) describe classic lights written by hand; for a bound light `N` is the emitter's normal and the shipped form is the right one.
- **`quadlight.sl` and `spherelight.sl`** are classic lights (a hand-written sampling loop inside `illuminate(center, N, PI/2)` and
  `illuminate(from)`); they are deprecated by header comments in favour of `AreaLightSource` plus geometry. Their compiled bytes are
  unchanged (`Shaders_BytesUnchanged`, `ShaderCompilerImmutability`).
- **Photon emission** runs the light shader once per photon with the same globals; the photon hider reads each photon's origin and
  normal from them and ignores the hook operands (they hold the first photon's value only, GitHub #68).


## L, Cl and Ol in light blocks (spec 059)

**Construct checks at code generation.** `illuminance` is accepted in surface and volume shaders and refused elsewhere; `illuminate` and `solar` in light shaders only. The check runs when the construct's code is generated into the shader, so a function that
contains one but is never called from the shader does not trip it and leaves the shader's bytes alone. It replaces the old check, which could never fail. Each error names the construct and the shader type. *Volume `illuminance` is an extension beyond RISpec 3.2*
(section 12.3 defines it for surfaces); see CLAUDE.md gotcha 48 for the runtime behaviour, the cone forms and the closuremode observation. Not checked: nesting, and a use of `L`, `Cl` or `Ol` outside a block (legal and silent: the `loc_illum_*.slh` functions read them
through `extern` from inside `illuminance`; GitHub #271 holds a future diagnostic).

**Global scope at inlining.** The shader-type scope of a global read is evaluated when a function that reads it is inlined into the shader, so a displacement shader calling a header function that reads `L` is refused. `L`, `Cl` and `Ol` are visible in surface,
light and volume shaders.

**Builtin shader-type masks** (research R13 as accepted; 0 = no restriction, which `bake3d`, `texture3d`, the DSO operands and the message-passing builtins keep): `Du`, `Dv`, `Deriv` in surface, displacement, volume and light shaders (the light mask is an extension
relaxing master's: section 15.1 states no restriction; the Phase 2 runtime check showed a derivative is not defined in imager, transformation and generic shaders); `ambient`, `diffuse`, `specular`, `phong`, `clearlighting`, `lightsource` in surface and volume shaders (the volume half
is an extension beyond section 15.6; `lightsource()` outside an `illuminance` block stays legal). A call of a builtin outside its mask is one error per call site, at its file and line. Every shipped shader (137) and test shader (337 sources in all) compiles with the checks
(`inventory.sh`, `validation.md` section 5).

**ConstFold.** `illuminance`, `illuminate`, `solar` and their latches and ends, and `gather`, `gatherElse` and `gatherEnd`, are control-flow boundaries: a value known before one is not carried into it for a variable it assigns, and a value assigned inside is not carried out as a
constant. `else` (and `gatherElse`) flushes what the construct assigned and adds nothing to the nesting depth (it used to add one, which made the pass stop folding after every `if`/`else`), so a variable written nowhere inside the construct folds after it, and one written in
a branch never does. A value an instruction writes through an operand is unknown from there on.

**`irOperandOutputs()`** (`src/libshader/compiler/passes/irOutputs.h`) is the one list of the variables an IR instruction writes through an operand (the last operand of the message builtins `surface`, `displacement`, `atmosphere`, `incident`, `opposite`, `attribute`, `option`,
`rendererinfo`, `textureinfo`, `lightsource`; the value operands of `gatherHeader`, `occlusion` and `indirectdiffuse`). ConstFold, CSE, LICM and UniformLifting all ask it, so they agree on what an instruction defines. A literal load is no longer merged into a copy of such a
destination (`textureinfo_probe`).

**LICM** hoists a loop-invariant pure instruction out of a light construct or a `for`/`while` body: pure opcode, not nested in an `if`/`else`, an inner loop or a `gather` inside the body, no operand defined in the loop (an operand output counts as defined), and a result that is a local or temporary,
defined once in the loop and referenced nowhere outside its body (ruling Q7; contract P5).

**The emitter** reports a hard error naming the construct for an `illuminance` whose operands it cannot resolve or with an operand count the construct does not allow, as it did for `illuminate` and `solar`: it no longer skips the instruction and runs the body once, unmasked.

**Shaders whose bytes moved** (49: 27 shipped and 22 test shaders, two of them (`cell_time_light`, `visibility169_light`) written on master after the analysis and the same LICM reorder; `validation.md` section 6 gives each one's cause and its `.rslo` diff; every image is byte-identical): `brushedmetal` and `cel` (folds that are no longer made: `nonspec < 1` and `1 - nonspec` are computed
at run time, so the shaders honour a light's `__nonspecular` and `__nondiffuse`); `textureinfo_probe` (CSE); the rest are LICM reorders of the light block or loop (five of them with one or two constant loads swapped by CSE). The macOS references were re-captured one by one
(27 `tests/shaders/references/*.rslo` and the 54 lines of `shaders.sha256`); `quadlight.sl` is unchanged and `spherelight.sl`'s bytes moved (a LICM reorder), so the statement above that their compiled bytes are unchanged holds for spec 057 only.

---

---

## Imager Shader Support

Full implementation of `RiImager` per RI Spec 3.2. The imager executes per pixel tile in `CRenderer::dispatch()`, after exposure (gain/gamma) has been applied to Ci and Oi and before quantization — exactly matching the RenderMan spec pipeline (Render → Exposure → Imager → Quantize). No display driver or shader compiler changes were required for the core implementation.

- [x] **Option storage** (`src/ri/options.h`): `CShaderInstance *imager` field on `COptions`; destructor and copy-constructor follow the `attach()`/`detach()` pattern used by atmosphere shaders. (Since spec 025 the field is a `ShaderGroupRef` in `src/ri/state/options.h`; the handle does the counting and `RiImagerV` adopts the new instance.)
- [x] **Frame capture** (`src/ri/rendererContext.cpp` `beginFrame()`): `CRenderer::imagerShader` is populated from `options->imager` at WorldBegin; logged at info level.
- [x] **WorldBegin guard** (`src/ri/rendererContext.cpp` `RiImagerV()`): `RiImager` called after WorldBegin emits a warning and is ignored; uses a dedicated `bool inWorld` flag on `CRendererContext` (stack depth is ambiguous across FrameBegin/WorldBegin scopes).
- [x] **Executor** (`src/ri/imager.h` / `imager.cpp`): `CImagerExecutor::execute()` — copies pixel data into the shading context's `CShadingState::varying` arrays (copy-in), runs `prepare()` + `execute()` via the standard shader VM, copies results back (copy-out). Processes in chunks of `maxGridSize`.
- [x] **Dispatch integration** (`src/ri/rendererDisplay.cpp` `dispatch()`): exposure (gain/gamma) is applied to Ci (indices 0–2) and Oi/alpha (index 3) of every pixel first; then `if (imagerShader != nullptr)` executes the imager; then the channel-copy loop feeds display drivers. No display driver interface changes.
- [x] **Thread safety**: Each render thread sets `CRenderer::activeContext` (a `thread_local` pointer) at the start of its `renderingLoop()`. `CImagerExecutor` uses this pointer — not the hardcoded thread-0 context — so every tile runs the imager through its own isolated shading context and thread memory. Sharing thread-0's context across all threads caused a non-deterministic crash (output file written as 8-byte skeleton) that only manifested under multi-threaded production renders, not in single-threaded unit tests.
- [x] **Parameter error warning** (`src/ri/rib.y`): When `parameterListCheck()` fails for an `Imager` statement (e.g., `"bgcolor"` used without a type prefix and without a prior `Declare`), the RIB parser emits a second warning naming the shader and stating it was not loaded. Previously the shader was silently dropped and the render produced a visually normal image with no imager effect and no diagnostic beyond the individual parameter error.
- [x] **RIB parameter syntax**: Shader parameters passed to `Imager` must be typed. Use the inline form (`"color bgcolor"`) or declare them globally with `Declare "bgcolor" "uniform color"` before the `Imager` statement. Both are valid; the inline form is self-contained.
- [x] **Standard variables**: All seven RI Spec 3.2 imager variables bound — `Ci`, `Oi`, `alpha`, `P` (raster-space), `ncomps`, `time`, `dtime`.
- [x] **Tests**: 14 tests (7 imager unit + 7 imager integration); all pass. See `tests/imager/`.

**Key files**: `src/ri/imager.h`, `src/ri/imager.cpp`, `src/ri/rendererDisplay.cpp`, `src/ri/rendererContext.cpp`, `src/ri/renderer.h`, `src/ri/reyes.cpp`, `src/ri/raytracer.cpp`, `src/ri/rib.y`  
**Full spec**: `specs/005-imager-shader-support/` (spec.md, plan.md, research.md, tasks.md)

---

## Compiler library (spec 043)

`oshader` is no longer the compiler: it is a command-line front end over `libRSLCompile` and its public C API
(`RSLCompile.h`, compiler API 1.0.0). The compiler's sources moved behind that API and into the library
(`src/libshader/compiler/`), failure is a value (a fatal error of the preprocessor or of the compiler ends the call, no
longer the process), and the library reads no environment variable: `oshader` itself reads `SHADERS_INCLUDE`, `PPINC`
and `OPENRENDER_DUMP_IR` and passes the result as options. What `oshader` prints, and the objects it writes, are
unchanged for every source with no preprocessor error (the output of 40-odd invocations is characterised by
`Oshader_Transcript`, the bytes of the 138 shaders in each format by `Compiler_Bytes137`).

Changes a user of `oshader` sees:

- `-std=auto|rsl1|rsl2` (default `auto`): a source that uses an RSL 2.0 construct (a `struct` definition, a `class`
  shader, a `public` or `private` method, a resizable local array) is refused with `RSL 2.0 not supported by this
  library version: <construct>` and exit status 3; `-std=rsl1` forces the RSL 1 front end.
- `--diagnostics=json`: one JSON object per diagnostic on stderr (severity, category, source, line, column, message).
- A preprocessor error (`#error`, a missing `#include`, an invalid directive) now fails the compile as RISpec 3.2
  Appendix B.4 asks: no object is written, no "compiled" line is printed, and the exit status is 2. The parser still
  runs, so a source with preprocessor and parse errors reports both and exits 2.
- The preprocessor no longer reads `PPINC` itself (`oshader` does) and its debug traces are gone.

The full account is `DEVNOTES_DETAILS/COMPILER_LIBRARY.md`.
