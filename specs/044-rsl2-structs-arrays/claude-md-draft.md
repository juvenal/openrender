# CLAUDE.md addition for spec 044 (RSL 2.0 layer 1: structs and resizable arrays)

A staged draft for the maintainer's review (tasks.md T169), not an edit of `CLAUDE.md`. Seven places. No version marker, merge-commit hash or post-merge step is
written in any of them.

**The gotcha number.** Master's copy of `CLAUDE.md` ends at gotcha 59 (spec 067); the text below is numbered **60**. Check `grep -n '^[0-9]*\. ' CLAUDE.md` in the branch's copy
before pasting: if another spec took 60 first, take the next free number.

## 1. Gotcha 51 (the compiler library): two sentences change

Replace "Spec 044 rewrites the parser and removes the lock." with:

> Spec 044 reworked the front end area by area for RSL 2.0 layer 1 and kept the lock: it did not make the parser or the preprocessor re-entrant, and removing it is a spec of its own.

Replace "RSL 2.0 is **detected, never compiled**: detection runs on the preprocessed text (`api/detect.cpp`: a struct definition, a class shader, a public or private method, a resizable local array) and a refusal is `OR_STATUS_UNSUPPORTED` with
a record of category `language`; a forced `-std=rsl2` gives the same status and the O-23 text; no language stamp is written into an RSL 1 object (`Compiler_Bytes137` pins the 138 shaders' bytes in both formats)." with:

> RSL 2.0 layer 1 (structs and resizable arrays) **compiles** since spec 044 (gotcha 60); detection (`api/detect.cpp`, on the preprocessed text) names every RSL 2.0 construct and a class shader, a method, a struct member function, inheritance, `this`, `::` and a `private` struct member are refused with `OR_STATUS_UNSUPPORTED`, one record of category `language`, text `not supported by this library version yet: <construct> (planned for spec 045)`; no language stamp is written into an RSL 1 object (`Compiler_Bytes137` pins the 138 shaders' bytes in both formats).

## 2. New gotcha 60 (after gotcha 59)

60. **RSL 2.0 layer 1: structs are lowered to leaf variables, a resizable array is a header over per-execution memory, and the layer is recorded by a marker (spec 044, GitHub #83).**
   - *Levels.* `oshader -std=auto` compiles at the RSL 2.0 level when the preprocessed source holds a struct definition or a resizable local; `-std=rsl2` forces it and `-std=rsl1` forces the RSL 1 front end (a layer-1 construct is a parse error there). `struct` is a keyword and `->` a token at the RSL 2.0 level only, `.` is always the dot product, and `s->m` binds tighter than every infix operator. An RSL 1 source gives the bytes it always gave at either level, until it uses a layer-1 statement (`b = a`, `a == b`, `a != b` on arrays, a call of one of the six builtins `arraylength`, `capacity`, `resize`, `reserve`, `push`, `pop`; a user function of that name wins). At the RSL 1 level a whole-array assignment or comparison copies or compares the first element only and the compiler warns (GitHub #405); RSL 1 array indexes stay unchecked (GitHub #406).
   - *Structs.* A struct type is an object beside the `SLC_*` mask, scoped like a variable (a definition may stand wherever a function may, with the usual hiding, an identical repeat ignored). A struct value is lowered to one variable per leaf member, so the IR, the interpreter and the JIT see only basic variables and arrays: `==` needs no instruction (one comparison per leaf, joined with `and`), an array of structs is one array per leaf with the element index combined into the leaf's index (`chkindex`), and a struct formal is bound leaf by leaf with a copy-back for an `output`. A member is uniform unless declared `varying`; a struct has no storage of its own (`uniform S s;` is an error); every member has a constant default and every struct variable starts at its defaults each time its declaration runs. A constructor is `S("m", v, ...)` and must be spelled `S x = S("m", v);` for a local. Not accepted: a struct as a shader parameter or output, in a DSO prototype or as a DSO argument (GitHub #415), as a message value, a resizable struct member, `?:` on structs; layouts are not checked between separately compiled shaders (spec 046).
   - *Resizable arrays.* The slot of a `T a[]` local is a header of at most 32 bytes (`SArrayHeader`: data pointer, length, capacity, allocated, items per element, lanes) that `prepare()` zeroes; the data is a block from the thread's `threadMemory` (`env.memory` of `src/libshader/shading/arrayOps.h`), released when the shader execution ends, so nothing outlives an execution (`Rsl2_Memory_Render`: the peak zone memory after six frames equals that after one). Every instruction (`ra*`, `acopy`, `acmp`, `racmp`, `chk*`; `contracts/runtime-ops.md`) is one function of `arrayOps.cpp` called from the interpreter and from `.slo` code alike. The length is uniform whatever the element storage; a length change in a varying region on an array declared outside it is a compile error (declare the loop counter `uniform`); the lane count is the state's `numVertices`, derivative points included. The limit is `kMaxResizableLength` = 4096 (`src/common/rslArrayLimits.h`; the worst measured peak is a matrix array at the limit under a derivative shade, 215 MB over the 14 MB baseline). Checked accesses report once per shader and kind (`<shader>: array index <i> is outside [0, <n>)`, `pop of an empty array`, `array length <n> is not valid`, `is over the limit of 4096`, `cannot copy an array of length <n> to one of length <m>`) and the render goes on. The draft's guard `i < arraylength(a) && a[i] != 0` evaluates both sides: write a nested `if`.
   - *Formats and the marker.* An object that uses a layer-1 construct is `.rslo` format 2.1.0 (`#!version 2.1.0`, `#!format 2.0`, the storage word `resizable`) or `.slo` format 2.3.0 (the node `openrender.shader.format`); every other object keeps its minor and its bytes. The minor only says that the file may use a newer file feature, and a newer minor of the same major loads with one warning (`formatVersionVerdict`, `src/common/formatVersion.h`); the marker is what refuses an object a renderer cannot run (five refusal texts, `contracts/diagnostics.md` section 5, the same in the `.rslo` loader, the inspection parser, the `.slo` loader and `libRSLShade`). `ShaderMetadata::languageVersion` carries it; `sloinfo` prints it when set. Compiler API 1.1.0: `OrRslcCapabilities::rsl2Layers` (bit 0 = layer 1) and the RSL2 bit of `compilableLanguages` are set because both formats run every construct.
   - *Repaired on the way.* A formal `name[]` followed by a comma (GitHub #421), a varying array initialiser with a binary expression that crashed `oshader` (#422) and a varying array of more than 255 floats per point in the interpreter (#423: `TArgument.numItems` and `varyingStep` are `int` now).
   - *Tests and rules.* `-L '^rsl2$'` (1659 tests). The probes are `tests/rsl2/shaders/*.sl2`, never `.sl` (`Compiler_NoNewShadowWarnings` compiles every `.sl` under `tests/`; the 138-shader counts do not move); `Rsl2_DocPaths` reads `DEVNOTES_DETAILS/RSL2_LAYER1.md` against the code, the contract and `docs/constraints/044-rsl2-structs-arrays.txt`, never a release file. The determinism sweep gains 24 entries (`DeterminismSweep_rsl2-*`: 4 scenes, 3 camera hiders, 2 formats). `-DOPENRENDER_044_RED_TESTS` is a leftover red-first switch of the build that changes no registration in the final tree. Found, filed and not fixed: #405 to #411 and #415. No `src/ri/hiders` file changed, no allowlist, domain-map or metrics line moved, `kRendererServicesVersion` is unchanged. See `DEVNOTES_DETAILS/RSL2_LAYER1.md`.

## 3. The library-names paragraph

After "The shader compiler library is `libRSLCompile` ... `RSLCompile.hpp` (C++20), installed with the other public headers ...", add:

> Compiler API 1.1.0 (spec 044) adds `OrRslcCapabilities::rsl2Layers` and reports RSL 2.0 layer 1 as compilable; an object that uses a layer-1 construct is `.rslo` format 2.1.0 or `.slo` format 2.3.0 and carries the language marker `2.0`.

## 4. Testing: lines to add and two counts to change

Add after the `rslshade` lines:

```bash
ctest --test-dir build -L '^rsl2$' -j4                  # spec 044: RSL 2.0 layer 1 (the front end, the refusals, fixed and resizable arrays, structs, the formats, the probes by value on three hiders and both formats, the malformed corpus, the consumers, Rsl2_DocPaths{,_Mutation}; 1659 tests)
```

Change "(1067 entries, 915 + the 80 of spec 060, the 33 of spec 034, the 36 of spec 042 and the 3 glass-sphere `-slo` entries of GitHub #157" to add "the 24 of spec 044" and "1067" to "1091"; the default determinism set (`-L '^determinism$'`) stays 179. The everyday run (`-LE 'determinism-sweep|gi_determinism_long'`) is 5847 tests on the branch tip (it reads 4030 in the file, a count that predates specs 063 and 067).

## 5. Active Technologies

> - C++20, CMake >=3.19, `-Werror`; no new dependencies: RSL 2.0 layer 1 in `libRSLCompile` and the engine (struct types lowered to leaf variables, `->` and the constructor, resizable arrays as a header over per-execution memory with six builtins and a limit of 4096, checked array accesses, `.rslo` format 2.1.0, `.slo` format 2.3.0, the language marker, compiler API 1.1.0) (044-rsl2-structs-arrays)
> - Storage: N/A; memory only; the probe, sweep and parity scenes are generated files (`specs/044-rsl2-structs-arrays/tools/gen_scenes.py`) (044-rsl2-structs-arrays)

## 6. Recent Changes (first entry)

> - 044-rsl2-structs-arrays: RSL 2.0 layer 1 compiles (GitHub #83, with #421, #422 and #423): struct definitions (members uniform unless `varying`, constant defaults, the constructor `S("m", v)`, `->` at any depth, assignment, `==` and `!=`, formals, returns, arrays of structs) and resizable arrays (`T a[]`, `T a[n]`, `T a[] = {...}`, `arraylength`, `capacity`, `resize`, `reserve`, `push`, `pop`, up to 4096 elements; basic types and structs), under `.rslo` and `.slo`, in every shader type and through `libRSLShade`, with checked array accesses (one message per shader and kind) and whole-array `=`, `==`, `!=` (an extension of RISpec 3.2 section 11.6). Class shaders, methods, struct member functions, inheritance, `this`, `::` and `private` are refused by name (spec 045). `.rslo` format 2.1.0, `.slo` format 2.3.0 and the language marker only in an object that uses the layer, a newer minor loads with a warning, compiler API 1.1.0. Three defects repaired on the way (#421, #422, #423). With no layer-1 construct every image, file, hash and shader byte equals the starting tree (the byte oracle, the 138 shaders and the 1067 base sweep entries); the sweep gains 24 entries; no threshold widened, no reference re-captured, no `src/ri/hiders` file touched, no services step, and no allowlist line. Filed and open: #405 to #411, #415. See `specs/044-rsl2-structs-arrays/` and gotcha 60.

## 7. Layout

No line of the repository layout changes: `src/libshader/shading/` already says it holds the shading engine, and `arrayOps.{h,cpp}` are named in gotcha 60.
