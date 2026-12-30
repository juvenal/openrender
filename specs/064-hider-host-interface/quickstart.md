# Quickstart: Validating the Hider Host Interface

Every command that builds or tests runs through `~/.claude/bin/cpujob <label> <command>` (at most `-j4`, the sweep `-j2`); an agent asks the coordinator
before the first. Run from the spec's worktree. Paths are relative to the repository root. Details are in [contracts/tests.md](contracts/tests.md).

## 0. Prerequisites

- Specs 063 and 042 merged (they are). GitHub #289 item 1 on master if the `rendererStatics.cpp` row is to leave the residual list (Phase 7 checks).
- A configured and built tree: `cpujob b064 cmake --build build --config Release -j4`.
- The starting tree's records (Phase 1): `oracle/base-*.txt`, `oracle/timing-base.json`, the fixtures of `tests/hider_host/fixtures/`.

## 1. The registry and the guard

```bash
cpujob a064 ctest --test-dir build -L architecture --output-on-failure
```

Expected: `Architecture_DomainBoundaries` passes with the allowlist empty; `HiderHost_MovedNames` and its fixture pass (the fixture run must fail on every seeded
violation); `SceneInterface_RibVectorResidual` passes with the row narrowed or removed; `HiderHost_SlotWriters` passes.

## 2. The host and the film contract tests

```bash
cpujob h064 ctest --test-dir build -L 'hider_host|hider_film' -j4 --output-on-failure
```

Expected: the four hiders are driven by the double with the statics of the moved clusters poisoned (all 23 from Phase 6) and finish; the stochastic hider's deep-shadow tile is driven through a double's begin and end; the work and commit sequences equal the recorded ones; the
socketpair bytes equal the recorded ones; the layout, filter and the integrator's frame layout agree; the deep tile test shows begin, buffer, end.

## 3. No renderer symbol in a hider

`HiderHost_NoCoreSymbols` (part of step 2) reads the undefined symbols of each hider object: expected none that starts `_ZN9CRenderer` or `_ZN16CRendererContext`.

## 4. Byte identity

```bash
cpujob o064 python3 -I tools/oracle.py --spec specs/064-hider-host-interface --build build --case t1 --check base
cpujob o064 python3 -I tools/oracle.py --spec specs/064-hider-host-interface --build build --case t4 --check base
cpujob o064 python3 -I tools/oracle.py --spec specs/064-hider-host-interface --build build --case p2 --check base
```

Expected: zero differences from the `base` record of Phase 1 (recorded on the starting tree with `--build build-base --record base --twice`) (`tsm-mixed.rib` at `-t:4` is left out, GitHub #413); the deep shadow file of the `-t:1` scene has
the recorded sha256. Run once at the end of converge on macOS and on the Linux validation host.

## 5. Cost

```bash
cpujob t064 python3 -I specs/064-hider-host-interface/tools/timing.py build-base build --repeat 3 --out specs/064-hider-host-interface/oracle/timing-final.json
```

Alone, on an idle machine. Expected: each scene's median is within the base's three runs, at `-t:1` and `-t:4`; the deep shadow scene's peak RSS is reported.

## 6. The whole

```bash
cpujob s064 ctest --test-dir build -LE 'determinism-sweep|gi_determinism_long' -j4
cpujob d064 ctest --test-dir build -L '^determinism-sweep$' -j2
```

Expected: the failing set equals the starting tree's on both platforms. The nightly-only tests (`tests/ci/nightly-only.txt`) run once at the end.
