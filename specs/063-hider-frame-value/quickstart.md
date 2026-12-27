# Quickstart: Validating the Hider Frame Value

Run everything from the worktree root. Every build, test and render goes through `~/.claude/bin/cpujob <label> <command>`. The render
environment (`SHADERS`, `ORENDERHOME`, `DISPLAYS`) is set by the tests and by the oracle script. Details are in
[contracts/tests.md](contracts/tests.md).

## 1. Build and the new tests

```bash
~/.claude/bin/cpujob 063-build cmake --build build --config Release -j4
~/.claude/bin/cpujob 063-frame ctest --test-dir build -L '^hider_frame$' -j4 --output-on-failure
```

Expected: `HiderFrame_Default`, `HiderFrame_EqualsCore` and `HiderFrame_Lifetime` pass.

## 2. The boundary

```bash
~/.claude/bin/cpujob 063-arch ctest --test-dir build -L architecture -j4 --output-on-failure
```

Expected on the finished tree: `Architecture_DomainBoundaries` passes with no stale line, the metrics report Hiders 78 references and 23
members, and `HiderFrame_MovedNames` and its fixture pass.

```bash
grep -c '^DB-011' tests/architecture/allowlist.txt    # 49
```

Show that the scan can fail: put one `CRenderer::clipMax` back in `src/ri/hiders/compositor.cpp`, run `ctest -R
'^HiderFrame_MovedNames$'`, see it fail with the file and line, and undo the edit.

## 3. The generated header

```bash
~/.claude/bin/cpujob 063-precomp ctest --test-dir build -L precomp --output-on-failure
git diff f35d5193 --stat -- tests/precomp/reference    # one file, one line changed
~/.claude/bin/cpujob 063-d20 ctest --test-dir build -R '^D20_HookClassicInert$' --output-on-failure    # the hash fixture (M-1)
```

## 4. Nothing changed in any output

```bash
python3 specs/063-hider-frame-value/tools/oracle.py --help
```

The script's help gives the cases. At converge, run all three (`-t:1`, `-t:4`, `-P:2`) against the base record of the platform.
Expected: no differing byte on macOS or Linux.

Then the runs the gate leaves out, on both platforms:

```bash
~/.claude/bin/cpujob 063-sweep ctest --test-dir build -L '^determinism-sweep$' -j2 --output-on-failure
```

and the tests named in `tests/ci/nightly-only.txt`. Expected: the starting tree's failing set and no other.

## 5. Speed

Time the scenes of "The timing gate" with the start build and the finished build alternately, with nothing else running. Expected: every
median lies within the starting tree's own spread.

## 6. The records agree

Read DB-011 in `DEVNOTES_DETAILS/DOMAIN_BOUNDARIES.md`, the header of the allowlist block, the comment of `metrics-baseline.txt` and
`DEVNOTES_DETAILS/HIDER_FRAME.md`. The four give the same counts, and the hand-off table lists the same 49 lines as the allowlist.
