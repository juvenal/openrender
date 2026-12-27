# Quickstart: Validating RSL 2.0 Layer 1

How to show that the feature works once it is built. Contracts: [language](contracts/language.md), [run time](contracts/runtime-ops.md),
[diagnostics](contracts/diagnostics.md), [formats and API](contracts/formats-and-api.md).

## Build

```bash
~/.claude/bin/cpujob 044-build cmake --build build --config Release -j4
```

## 1. Nothing changed for RSL 1

```bash
~/.claude/bin/cpujob 044-bytes ctest --test-dir build -j4 --output-on-failure \
    -R 'Compiler_Bytes137|Shaders_BytesUnchanged|ShaderCompilerImmutability|Sloinfo_Output137|ShaderMetadata_Shipped'
```

Expected: all pass. The one reference that moves is the help text of `oshader` (`src/libshader/tests/reference/macos/oshader_help.txt`, the `-std=` line, FR-020; the re-capture waits for the maintainer at T062); no byte of any of the 138 shaders and no other reference is edited.

## 2. One shader by hand

```c
struct lamp { float power = 0; color tint = 0; }

surface quick() {
    lamp a[2];
    float w[];
    uniform float i;
    a[0] = lamp("power", 0.25, "tint", color(1, 0, 0));
    a[1]->power = 0.5;  a[1]->tint = color(0, 1, 0);
    for (i = 0; i < 2; i += 1) push(w, a[i]->power);
    Ci = w[0]*a[0]->tint + w[1]*a[1]->tint + color(0, 0, arraylength(w)/4);
    Oi = 1;
}
```

```bash
build/src/oshader/oshader quick.sl && build/src/oshader/oshader --jit quick.sl
build/src/sloinfo/sloinfo quick.rslo
```

Expected: two objects; `#!version 2.1.0` and `#!format 2.0` at the head of the `.rslo`; `sloinfo` shows language 2.0; a render of a constant
plane gives `Ci = (0.25, 0.5, 0.5)` in both formats on reyes, zbuffer and raytrace.

The closing `;` of `struct lamp { ... }` is optional (`Rsl2_StructSemicolon_*` compile every row with and without it).

Write `varying lamp a[2];`: one error, a struct variable has no storage of its own. Change the loop counter to `float i;`: one error at the `push` line that says to declare it `uniform`. Read `w[5]`: the render completes, one
"array index" line is printed, and the read is 0.

## 3. The suites

```bash
~/.claude/bin/cpujob 044-rsl2  ctest --test-dir build -L '^rsl2$' -j4 --output-on-failure
~/.claude/bin/cpujob 044-comp  ctest --test-dir build -L '^(rslcompile|libshader|rslshade)$' -j4 --output-on-failure
~/.claude/bin/cpujob 044-arch  ctest --test-dir build -L architecture -j4 --output-on-failure
```

## 4. Refusals

```bash
build/src/oshader/oshader tests/rslcompile/fixtures/rsl2/class.sl; echo $?
```

Expected: exit 3, no object, "not supported by this library version yet: a class shader (planned for spec 045)" with file and line.

## 5. End of converge, macOS and Linux

```bash
~/.claude/bin/cpujob 044-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure
```

and the byte oracle (`specs/044-rsl2-structs-arrays/tools/oracle.py`) against the merge base, and the tests named in
`tests/ci/nightly-only.txt`. Expected: every sweep entry passes, the oracle reports 0 differences.
