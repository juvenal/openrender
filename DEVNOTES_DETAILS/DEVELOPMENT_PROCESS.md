# The development process

How a change reaches `master`, how nightly builds are made and how a version is released.

**Status on 19 December 2026: in progress.** The master gate runs on pull requests into `master` and on every push to it. Since 17 December `master` is protected: a pull request merges only when the gate passes on a branch that contains the latest `master`. The packages are built and tried by a workflow of their own, which publishes nothing. Release branches and version tags are not protected yet, and no nightly build or release has been published. The target is to have all of it working by the end of spec 042. [Rollout](#rollout) shows what is done.

![Map of the branches. A spec or fix branch leaves master and returns through the master gate. Nightly builds come from master. A release branch leaves master through the full test suite and carries version tags.](images/development-process.svg)

Red circles are test gates. The version numbers are examples.

## Branches and tags

| Name | What it is |
|---|---|
| `master` | The main line. Every change starts from it and returns to it through a pull request. |
| `release/X.Y` | One release line, for example `release/1.0`. Created from a `master` commit. |
| `vX.Y.Z` | A tag: one published version, for example `v1.0.0`. |
| `vX.Y.Z-nightly.YYYYMMDD` | A tag: the nightly build of one day, for example `v1.0.0-nightly.20261212`. |

`master` is protected. It accepts only pull requests that pass the master gate, merged with a merge commit; it can't be deleted or force-pushed, and no one can bypass the gate. The release branches are to be protected the same way with their own gate, and the version tags made impossible to move or delete, except the nightly ones; neither is in place yet (see [Rollout](#rollout)).

## How a change reaches master

1. Work on a branch made from `master`, in its own worktree.
2. The branch is pushed and a pull request into `master` is opened. Its description follows the template: what changes and why, a `Closes #NN` line if it closes an issue, then what was tested and which images or test references changed.
3. The branch must contain the latest `master` and pass the master gate. When `master` moves on, the branch is updated and tested again.
4. The maintainer merges it with a merge commit, or turns on auto-merge so that it merges itself when the gate passes. No approval is required.

A spec is validated by CI phase by phase. After its first implement phase the branch is pushed and its pull request opened as a draft; every later phase is pushed to the same pull request, and the next phase starts only when the master gate is green on it. The tests left out of the gate (`tests/ci/nightly-only.txt`), the determinism sweep and the byte oracle run locally on macOS and Linux once, at the end of converge. The final converge commit and the pull request description carry a `Closes #NN` line for every issue the spec closes, the spec's own included, and the pull request is marked ready for review once `master` has been merged into it and the gate is green.

A change that touches only the documentation site doesn't run the renderer's tests. The site is built and its links are checked instead. A change to this document or its diagram gets both, because the site shows them.

Pull requests into `master` or a release branch also get a formatting report: clang-format lists the changed C and C++ files under `src/` and `tests/` that it would change, counting only files that are new or were already formatted. CodeQL scans the C and C++ code and the workflows every night, and can be started by hand. Its results go to the repository's Security tab; it doesn't run on pull requests. Both only report and never block a merge.

Dependabot checks the GitHub Actions used by the workflows and by the shared CI action once a week and opens one pull request with the updates. Its pull requests go through the master gate like any other.

## What each gate tests

| Where | Tests | Must pass on |
|---|---|---|
| Pull request into `master`, or a push to it (the master gate) | Everything except the slow tests | Linux GCC and macOS |
| Nightly build | Full suite | Linux GCC and macOS |
| Pull request into a release branch | Full suite | Linux GCC and macOS |
| Creating or publishing a release | Full suite | Linux GCC and macOS |

- The **full suite** is every test, including the determinism sweep, minus the skipped tests described below.
- The master gate takes about 15 to 19 minutes.
- Suite runs with Linux Clang, in a Debug build and on Linux ARM are planned for the nightly, as reports that don't block it. They are not in its workflow yet.
- A failed test is never retried automatically.
- A job that GitHub cancels because no hosted runner took it (the "not acquired by Runner" annotation, a capacity problem on GitHub's side) is rerun automatically, at most twice per run, unless another job of the run failed. This applies to the master gate, the release gate and the nightly (`.github/workflows/rerun-unstarted.yml`). Such a job never ran any code, so a failed test is still never retried.

Two lists in `tests/ci/` control the selection.

- `nightly-only.txt`: the tests too slow for the master gate.
- `skips.txt`: known bad tests that aren't run. Each line names the test, the platform and an open issue, and is removed when the issue is fixed. Each release shows its skipped tests.

A name that matches no test is an error in either list.

## Nightly builds

No nightly build has been published yet (see [Rollout](#rollout)). This is how they are to work:

1. Every night at 03:17 UTC, if `master` has changed since the last nightly, the full suite runs and the [packages](#packages) are built and tried, side by side.
2. If both succeed, the packages are published as a GitHub prerelease with the tag `vX.Y.Z-nightly.YYYYMMDD`, a `SHA256SUMS` file and the list of skipped tests. The newest 14 are kept.
3. If anything fails, nothing is published, and the issue "Nightly build failed" is opened, or gets a comment if it is already open. The next published nightly closes it.

The maintainer can also start one by hand. By default that is a dry run: it tests and builds, publishes nothing and reports no failure.

## Releases

Creating a release line and publishing a version are separate steps. The maintainer starts each one by hand, and each can be rehearsed without making anything public.

**To create a release line:**

1. The maintainer picks a `master` commit.
2. The full suite runs on it. If it passes, `release/X.Y` is created.
3. A pull request raises the version on `master` to the next minor version. The same pull request resets the version marker to `dev.1`.

**To publish a version:**

1. Changes go into `release/X.Y` through pull requests that pass the full suite.
2. The full suite runs on the branch again.
3. If it passes, the packages are built, the version is tagged `vX.Y.Z` and the release is published.

## Version marker

`orender -v` prints the version with a pre-release marker, `1.0.0-dev.N`, so two commits of `master` can be told apart and ordered. `N` is a whole number kept in the repository: the default of `OPENRENDER_VERSION_PRERELEASE` in the root `CMakeLists.txt`. The build never asks git for it.

- **Who bumps it.** The pull request that the Blender add-on must pin raises `N` by one: a spec merge, or a fix the add-on depends on. The maintainer checks it at merge. A pull request that nothing needs to pin leaves it alone.
- **How it orders.** `1.0.0-dev.3` sorts before `1.0.0-dev.10`, and both before `1.0.0`. The `.deb` and `.rpm` packages carry it as `1.0.0~dev.N`, which sorts the same way.
- **What carries it.** The strings: `orender -v`, `oshader -v`, `orender-wire`, the `##Creator` line of a written RIB, the display host info and the package names. The numbers stay `1.0.0`: `rendererinfo("version")`, file headers, the network protocol, the library SOVERSION and `openRenderConfigVersion.cmake` (a CMake package version cannot hold a pre-release).
- **Overrides.** `-DOPENRENDER_VERSION_PRERELEASE=<label>` on the command line wins, then the environment variable of the same name, then the default. An empty value means no marker, a clean `1.0.0`: a `vX.Y.Z` release build passes one. Any SemVer pre-release is allowed, for example `alpha.1`.
- **Nightly builds.** The date replaces `dev.N`: `1.0.0-nightly.YYYYMMDD`. It sorts after every `1.0.0-dev.N` and before `1.0.0`.
- **At 1.0.0.** The release commit sets the default to empty, and the marker is gone.

## Packages

The `Packages` workflow (`.github/workflows/package.yml`) builds these ten files. It publishes nothing itself: the nightly and release workflows are to call it. It also runs, as a report, on a pull request that touches the packaging.

| Package | Build type | Processors |
|---|---|---|
| Linux `.deb`: `openrender` and `openrender-desktop` | Standard prefix, on the libraries of Ubuntu 24.04, its LLVM 18 included | Intel/AMD and ARM, separately |
| Linux archive (`.tar.gz`): `openrender` and `openrender-desktop` | Self-contained, built with vcpkg; needs glibc 2.39 or newer | Intel/AMD and ARM, separately |
| macOS installer (`.pkg`) and archive (`.tar.gz`) | Self-contained, built with vcpkg; the installer is not signed or notarized | Apple Silicon only |

RPM and Homebrew packages come later.

On Linux `openrender-desktop` is optional. It holds the programs that need a desktop: the framebuffer window and `orender-wire`. Its archive unpacks over the main one and expects GTK 4 on the system. The framebuffer helper keeps its X11, Wayland and libdecor dependencies until [#395](https://github.com/juvenal/openrender/issues/395) ports it to GTK 4 and libadwaita.

There is no Intel macOS package, build or test: Homebrew no longer supports Intel Macs, macOS 27 dropped them and GitHub retires its Intel runners in 2027.

Before anything is published, the packages are tried on a machine other than the one that built them, on Linux a bare Ubuntu 24.04 container. Each `openrender` package for Linux and the macOS installer is installed, renders a scene with `.rslo` and with `.slo` shaders, and compiles a shader in both formats. The Linux desktop programs are only checked for missing libraries, because the machines have no display. The macOS archive holds the same files as the installer and is not tried separately.

## Rollout

| Step | When | Status |
|---|---|---|
| Tests run on pull requests without blocking | Alongside specs 041 and 052 | Done ([#313](https://github.com/juvenal/openrender/pull/313)) |
| Dependabot, templates, CodeQL and formatting reports | Alongside specs 041 and 052 | Done ([#315](https://github.com/juvenal/openrender/pull/315)) |
| `master` protected | After 042 merged | Done (17 December 2026) |
| Release branches and version tags protected | | Planned |
| Packages built and tried, nothing published | | Done ([#399](https://github.com/juvenal/openrender/pull/399)) |
| Nightly builds | | In progress ([#400](https://github.com/juvenal/openrender/pull/400)) |
| Release workflows | During 042 | Planned |
| Release rehearsal, nothing published | Before 042 merges | Planned |

## Still to decide

- The bugfix and hotfix process: where fixes branch from, and how a fix to a release returns to `master`.
- How long each release line is supported.
- Whether publishing a release also publishes the documentation site.

## Keeping this document current

`DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md` is the only copy. The documentation site builds its page about the process from it, so edit only that file. A change to the process updates it in the same pull request, including the status line, the rollout table and, if needed, the diagram in `DEVNOTES_DETAILS/images/`.
