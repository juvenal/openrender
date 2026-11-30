# Quickstart: validating spec 043

Every build and test goes through `~/.claude/bin/cpujob` at `-j4` at most (`-j2` for the determinism sweep), from the worktree
`/Volumes/Projects/Development/CLI/openrender-worktrees/043-compiler-library`. Never run a test binary directly.

## Prerequisites

- A configured build tree `build/` (vcpkg as in CLAUDE.md; JIT on) and, for the no-JIT check, `build-nojit/`.
- About 1.5 GB free for the everyday runs (the build tree about 0.9 GB, the DESTDIR install about 0.1 GB) and about 1.2 GB more
  for the opt-in FHS package run.
- The pre-change references captured once (Phase 0): `tests/rslcompile/reference/{macos,linux}/oshader_transcript.txt`.

## Build

```bash
~/.claude/bin/cpujob 043-build cmake --build build --config Release -j4
```

## Byte identity and the guards (US1, SC-001)

```bash
~/.claude/bin/cpujob 043-bytes ctest --test-dir build -R '^(Shaders_BytesUnchanged|ShaderCompilerImmutability|Compiler_Bytes137|Compiler_SameBytesAnyName|Compiler_OrderIndependence)$' --output-on-failure
```

Expected: all pass; `Compiler_Bytes137` reports 137 of 137 per format (+ the probes).

## The library as an embedder sees it (US2, US4, US5)

```bash
~/.claude/bin/cpujob 043-lib ctest --test-dir build -L rslcompile -j4 --output-on-failure
```

Expected: every `Compiler_*`, `Oshader_*` and `Link_Compiler*` test passes, including `Compiler_PackageConsumer` (it installs
under `build/or043-install` and builds `tests/rslcompile/consumer/`).

## Architecture and links (SC-003, SC-011)

```bash
~/.claude/bin/cpujob 043-arch ctest --test-dir build -L architecture -j4 --output-on-failure
~/.claude/bin/cpujob 043-link ctest --test-dir build -L link -j4 --output-on-failure
```

Expected: no `VIOLATION`, no `STALE`, `tests/architecture/allowlist.txt` unchanged; `CONSUMER` lines for `src/oshader` name only
`RSLCompile.h`/`RSLCompile.hpp`; `Link_RenameAliases`, `Link_InfoRuntimeNotCoLinked` (two owners), `Link_CompilerCoLink`,
`Link_CompilerStaticCoLink` pass.

## `oshader` unchanged (US6, SC-007)

```bash
~/.claude/bin/cpujob 043-cli ctest --test-dir build -R '^(Oshader_Transcript|Oshader_PublicApiOnly|LibShader_OshaderCliArgs)$' --output-on-failure
```

By hand, for a look: `build/src/oshader/oshader -std=rsl2 shaders/plastic.sl` prints the refusal on stderr and exits 3 (a
quick command, no lock needed); `build/src/oshader/oshader --help` lists `-std=`.

## The second layout (opt-in, SC-002)

```bash
~/.claude/bin/cpujob 043-pkg-cfg cmake -B build -DOPENRENDER_RSLCOMPILE_PACKAGE_TEST=ON
~/.claude/bin/cpujob 043-pkg ctest --test-dir build -L '^rslcompile-package$' --output-on-failure
```

Expected: the FHS scratch tree builds and installs under the build tree; the consumer passes; the work directory is removed.

## No JIT (SC-010, D-spec-5)

```bash
~/.claude/bin/cpujob 043-nojit-cfg cmake -B build-nojit -S . -DOPENRENDER_ENABLE_JIT=OFF
~/.claude/bin/cpujob 043-nojit cmake --build build-nojit --target libRSLCompile libRSLCompile_static libRSLCompile_internal oshader rslcompile_tests -j4
~/.claude/bin/cpujob 043-nojit-test ctest --test-dir build-nojit -L rslcompile -E 'Compiler_PackageConsumer' -j4 --output-on-failure
```

Expected: warning-free with `-Werror` (`Compiler_PackageConsumer` is excluded: it installs the whole tree; it runs only when the whole JIT-off tree was built); `Compiler_Capabilities` reports no `slo`. The full `cmake --build build-nojit -j4` also succeeds (it is part of the hard gate: #16 and #201 on master; under a written waiver only the listed targets are built and `-E Compiler_PackageConsumer` applies).

## The everyday run and the sweep (SC-012)

```bash
~/.claude/bin/cpujob 043-full ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4 --output-on-failure
~/.claude/bin/cpujob 043-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure
```

Expected: master's failing set (#45 and the known intermittent tests) and nothing new. Then Linux, by the coordinator's
procedure.
