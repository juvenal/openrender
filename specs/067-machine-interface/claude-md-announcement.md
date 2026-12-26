# CLAUDE.md change of spec 067, for the other sessions

Spec 067 (the machine interface of `orender` and `sloinfo`) edits the project `CLAUDE.md` on its branch `067-machine-interface` (the worktree copy; the main checkout is not edited). The change reaches master with the spec's PR. Four places, all additions or one-line replacements:

1. **Repository layout**: the `src/orender` line now names the machine-interface files (`eventStream`, `capabilityReport`, `cancelSignals`, `exitStatus.h`) and the `rslo/, rsloinfo/, sloinfo/` line says `src/sloinfo/sloinfoJson.{h,cpp}` writes `sloinfo --json`.
2. **Testing**: one new line after the `-L cellshading` line: `ctest --test-dir build -L '^machine_interface$' -j4` (spec 067, 66 tests, the slowest 7.3 s).
3. **Known gotchas**: a new gotcha **59** after gotcha 58 (spec 063): the event stream is written under one lock by `CEventStream` (SIGPIPE, SIGHUP and SIGINFO blocked while it is held); messages and frames reach it through two observers (`ri/parse/diagnosticObserver.h`, `ri/render/frameObserver.h`); `index` counts world blocks including those `-f` skips; the process cancel flag is `common/cancel.h` and the SIGINT/SIGTERM handlers are installed for a render only; the exit-status table is `src/orender/exitStatus.h`; four changes without an option (an unreadable RIB exits 255, a cancelled render exits 130 or 143, a PNG closed early is valid, a deep shadow index has no undefined bytes); `MachineInterface_DocPaths` reads only the man pages, the guide, the schema files and the help.
4. **Recent Changes**: one new first entry, `067-machine-interface`.

What other sessions need to know:
- A session that adds a gotcha takes **60** or later (59 is spec 067's; if a session already took 59, whoever merges second renumbers).
- `orender` has new options (`--events <dest>`, `--capabilities [--json]`) and exit statuses (130, 143, and 255 for an unreadable RIB or a frame whose displays all failed); `orender -h` prints the table. A change to a message that the error handler receives, to the statistics quantities of `-t`, or to an exit status is now covered by `MachineInterface_*` tests and by the schema files in `DEVNOTES_DETAILS/machine-interface/`; the guide is `DEVNOTES_DETAILS/MACHINE_INTERFACE.md`.
- No version number is written in any of the four places.
