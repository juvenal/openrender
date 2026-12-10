# Quickstart: validating the shading runtime library (spec 052)

This is a run guide. What each test checks is in [contracts/checks-and-tests.md](contracts/checks-and-tests.md), and the API is in
[contracts/c-api.md](contracts/c-api.md).

Every build and test goes through `~/.claude/bin/cpujob`, at `-j4` or less. Check `cpujob --status` first. Long runs go in the background with a log file.

## Prerequisites

- The worktree `052-shading-runtime-library`, synced with master (`fc3977b0` or later) by the maintainer.
- A configured `build/`, using vcpkg as the project's `CLAUDE.md` describes. JIT on by default.
- For the no-JIT check: a second tree, `build-nojit`, configured with `-DOPENRENDER_ENABLE_JIT=OFF`.

```bash
~/.claude/bin/cpujob --status
~/.claude/bin/cpujob 052-build cmake --build build --config Release -j4
```

## 1. The engine changes are image-neutral (after Phase 1, again at the close)

```bash
~/.claude/bin/cpujob 052-engine ctest --test-dir build -j4 --output-on-failure \
    -R '^(ShadingServices_ThreadScope|Loader_|Jit_BufferModules|Jit_ReleaseModule|ShadingSystem_Adopt|Common_Arena|TextureSystem_ProvidedImage)'
~/.claude/bin/cpujob 052-bytes ctest --test-dir build -j4 -R '^(Shaders_BytesUnchanged|ShaderCompilerImmutability|Compiler_Bytes137)$'
# Phase 0, before any engine edit: the same command with --record base (it writes oracle/base-macos.json)
~/.claude/bin/cpujob 052-oracle python3 -I specs/052-shading-runtime-library/tools/oracle.py --check base --case A --jobs 2 \
    --resume build/052-oracle.ckpt      # expect 0 differences; run it again if cpujob's time limit ends it (exit 124)
~/.claude/bin/cpujob 052-tmp ctest --test-dir build -R '^TestTmp_NoRawTmp$' --output-on-failure   # no raw temp files in the tests
~/.claude/bin/cpujob 052-sweep ctest --test-dir build -L '^determinism-sweep$' -j2         # 1028 entries, ~13 min on macOS
```

Expected:
- every engine-change test passes;
- the byte guards pass;
- the oracle reports 0 changed images, files, hashes or keys;
- the sweep passes in full.

## 2. The library

```bash
~/.claude/bin/cpujob 052-lib ctest --test-dir build -L rslshade -j4 --output-on-failure
~/.claude/bin/cpujob 052-link ctest --test-dir build -L link -j4 --output-on-failure
~/.claude/bin/cpujob 052-arch ctest --test-dir build -L architecture -j4 --output-on-failure
```

Expected:
- every test passes;
- `Shade_EngineParity` reports 0 differing values per type and format;
- `-L architecture` passes with `tests/architecture/allowlist.txt` unchanged (`git diff --stat` on that file is empty: a manual check, not part of any test).

## 3. The out-of-tree consumer

The everyday form installs the build tree with `DESTDIR` and builds `tests/rslshade/consumer/` against it:

```bash
~/.claude/bin/cpujob 052-pkg ctest --test-dir build -R '^Shade_PackageConsumer$' --output-on-failure
```

The opt-in form uses a scratch second tree with the opposite install layout. It is run once, at validation:

```bash
cmake -B build -DOPENRENDER_RSLSHADE_PACKAGE_TEST=ON
~/.claude/bin/cpujob 052-pkg-fhs ctest --test-dir build -L '^rslshade-package$' --output-on-failure
```

Expected:
- every "Installing" line is under the DESTDIR;
- the consumer builds as C17 and as C++20;
- the loaded libraries come from the DESTDIR;
- the output equals the in-tree reference.

## 4. No JIT

```bash
~/.claude/bin/cpujob 052-nojit cmake --build build-nojit --config Release -j4
~/.claude/bin/cpujob 052-nojit-test ctest --test-dir build-nojit -L 'rslshade|link|architecture' -j4 --output-on-failure
```

Expected:
- `Shade_Capabilities` reports no `slo`;
- a `.slo` load is `OR_STATUS_UNSUPPORTED` naming the format;
- the `.rslo` tests pass.

## 5. The everyday run (closing validation)

```bash
~/.claude/bin/cpujob 052-everyday ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure \
    > build/052-everyday.log 2>&1
```

Expected: the failing set of master at the baseline, and no new failure.

## 6. Linux

The coordinator's procedure runs it, in the per-spec tree `openrender-052` on the Ubuntu 24.04 host, through the remote `cpujob` at `-j2`, one chain at a time. It runs steps 1 to 5 there, and the figures go into `validation.md`.

## A minimal use, for orientation (not a test)

1. `orRslsSessionCreate` with a host table that answers `getAttribute` and `resolveTexture`.
2. `orRslcCompile` (memory to memory), then `orRslsShaderLoadMemory`.
3. `orRslsInstanceCreate(..., OR_RSLS_ROLE_SURFACE, ...)`, then `orRslsInstanceSetFloats(..., "Kd", ...)`.
4. A 16 x 16 `OrRslsBatch`.
5. `orRslsEvaluate`, then read `Ci` and `Oi`.
6. Release in any order. In a program that also renders, release every handle and destroy the session before `RiBegin` (O-11).
