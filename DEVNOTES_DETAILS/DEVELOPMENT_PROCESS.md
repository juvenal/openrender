# The development process

How a change reaches `master`, how nightly builds are made and how a version is released.

**Status on 25 December 2026: in progress.** The master gate runs on pull requests into `master` and on every push to it. Since 17 December `master` is protected: a pull request merges only when the gate passes on it. The packages are built and tried by a workflow of their own, which the nightly calls. The first nightly build was published on 21 December 2026. Since 22 December the release branches and the version tags are protected too, and the workflows that cut a release line and publish a version are in place. The first versions, 1.0.0 and 1.4.0, were published on 24 December 2026. 1.4.15, the first patch version, and 1.1.0, 1.2.0 and 1.3.0 followed on 25 December. [Rollout](#rollout) shows what is done.

![Map of the branches. A spec or fix branch leaves master and returns through the master gate. Nightly builds come from master. A release branch leaves master at a milestone, takes changes through the full test suite and carries version tags.](images/development-process.svg)

Red circles are test gates. The version numbers are examples.

## Branches and tags

| Name | What it is |
|---|---|
| `master` | The main line. Every change starts from it and returns to it through a pull request. |
| `release/X.Y` | One release line, for example `release/1.5`. Cut from the merge commit of a milestone on `master`. |
| `vX.Y.Z` | A tag: one published version, for example `v1.3.0`. |
| `vX.Y.Z-nightly.YYYYMMDD` | A tag: the nightly build of one day, for example `v1.0.0-nightly.20261212`. |

`master` is protected. It accepts only pull requests that pass the master gate, merged with a merge commit; it can't be deleted or force-pushed, and no one can bypass the gate. A pull request's branch need not contain the latest `master`. The release branches are protected with their own gate, `release-gate`, and a stricter rule: a pull request must pass it on a branch that contains the latest tip of the line. They also take only merge commits, with no bypass, no deletion and no force-push. Version tags `v*` can't be moved or deleted, except the nightly ones. The three rulesets are kept in `.github/rulesets/`.

## How a change reaches master

1. Work on a branch made from `master`, in its own worktree.
2. The branch is pushed and a pull request into `master` is opened. Its description follows the template: what changes and why, a `Closes #NN` line if it closes an issue, then what was tested and which images or test references changed.
3. The branch must pass the master gate. When `master` moves on, the branch needs no new run, because the gate also runs on `master` after every merge. A branch that conflicts with `master` merges `master` in, and that push runs the gate again.
4. The maintainer merges it with a merge commit, or turns on auto-merge so that it merges itself when the gate passes. No approval is required.

A spec is validated by CI phase by phase. After its first implement phase the branch is pushed and its pull request opened as a draft; every later phase is pushed to the same pull request, and the next phase starts only when the master gate is green on it. The tests left out of the gate (`tests/ci/nightly-only.txt`), the determinism sweep and the byte oracle run locally on macOS and Linux once, at the end of converge. The final converge commit and the pull request description carry a `Closes #NN` line for every issue the spec closes, the spec's own included, and the pull request is marked ready for review once the gate is green. `master` is merged into a spec branch only when it conflicts, or when a change on `master` affects the spec.

A fix or spec pull request writes its detail in `NEWS.md` and the dev notes (`DEVNOTES.md`, `DEVNOTES_DETAILS/`, `CLAUDE.md`), never in `ChangeLog.md`. `ChangeLog.md` lists each release in plain English, one line per spec or visible fix, and only the documentation session edits it: when a fix, spec or port merges, its author tells that session what merged, and the changelog line follows in a documentation pull request. The rule holds on `master` and on every release line from `release/1.5` on; on the lines up to `release/1.4` the port pull requests keep writing that line's `ChangeLog.md`, as they always have. No test requires a release file to state anything (the documents CMake installs: `ChangeLog.md`, `NEWS.md`, `README.md`, `INSTALL.md`, `AUTHORS.md`, `COPYING.md`, `LICENSE.md` and `DEVNOTES.md`), so rewording one never fails the gate (the one scan that reads them, `Docs_NoSiteDependency`, only forbids a link to the site): a fact a test needs a document to state lives in `docs/constraints/` (see its `README.md`), and the test compares it with the code.

A change that touches only the documentation site doesn't run the renderer's tests. The site is built and its links are checked instead. A change to this document or its diagram gets both, because the site shows them.

Pull requests into `master` or a release branch also get a formatting report: clang-format lists the changed C and C++ files under `src/` and `tests/` that it would change, counting only files that are new or were already formatted. CodeQL scans the C and C++ code and the workflows every night, and can be started by hand. Its results go to the repository's Security tab; it doesn't run on pull requests. Both only report and never block a merge.

Dependabot checks the GitHub Actions used by the workflows and by the shared CI action once a week and opens one pull request with the updates. Its pull requests go through the master gate like any other.

## What each gate tests

| Where | Tests | Must pass on |
|---|---|---|
| Pull request into `master`, or a push to it (the master gate) | Everything except the slow tests | Linux GCC and macOS |
| Nightly build | Full suite | Linux GCC and macOS |
| Pull request into a release branch | Full suite | Linux GCC and macOS |
| Publishing a release | Full suite | Linux GCC and macOS |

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

The nightly builds are published on the repository's [releases page](https://github.com/juvenal/openrender/releases) as prereleases; the first is `v1.0.0-nightly.20261221`, made before `master` moved to 1.4. A nightly carries the version `master` has at the time. This is how they work:

1. Every night, if `master` has changed since the last nightly, the full suite runs and the [packages](#packages) are built and tried, side by side. The run is scheduled for 03:17 UTC, but GitHub can start a scheduled run hours late (the first started at 10:29 UTC), so the publication time is not fixed.
2. If both succeed, the packages are published as a GitHub prerelease with the tag `vX.Y.Z-nightly.YYYYMMDD`, a `SHA256SUMS` file and the list of skipped tests. The newest 14 are kept.
3. If anything fails, nothing is published, and the issue "Nightly build failed" is opened, or gets a comment if it is already open. The next published nightly closes it.

The maintainer can also start one by hand. By default that is a dry run: it tests and builds, publishes nothing and reports no failure.

## Versions

openRender follows Semantic Versioning, and each minor version is the merge of one spec:

| Version | Spec | What it brings |
|---|---|---|
| 1.0 | 022 | Domain separation |
| 1.1 | 039 | Sobol sampling |
| 1.2 | 030 | The hider table and the `classic` integrator |
| 1.3 | 054 | One shading rate on every hider |
| 1.4 | 042 | The `direct` integrator |
| 1.5 | 047 | Full RSL 2.0 |
| 1.6 | 049 | The OSL shading backend |
| 1.7 | 050 | The `pathtrace` integrator |
| 1.8 | 051 | Full runtime plug-in loading |

The release lines `release/1.0` to `release/1.4` exist, and 1.0.0, 1.1.0, 1.2.0, 1.3.0, 1.4.0 and 1.4.15 are published. `master` has passed 1.4 and stays on it until spec 047's completion pull request moves it to 1.5.0; its builds carry a [pre-release marker](#version-marker). Within a major version everything stays compatible; a change that breaks compatibility needs a new major version.

openRender's version is independent of every interface and file-format version. No plug-in ABI, shader format, saved file or network protocol changes with it. Saved files and the `-P:N` network handshake carry versions of their own, and follow the same rule:

- A file or a peer of the same major version and an equal or older minor version is accepted. A newer minor version of the same major is accepted with one warning, and another major version is refused with a message naming both versions.
- A minor version may only append to a format. Reordering or reinterpreting anything needs a new major version.
- The saved-file header gets an extension section ([#428](https://github.com/juvenal/openrender/issues/428)) that lets a reader name and skip what a newer minor version added. It merges before `master` moves to 1.5.

[#427](https://github.com/juvenal/openrender/issues/427) tracks the work that keeps saved files, network peers and unversioned plug-ins compatible within a major version.

## Releases

Each minor version has a release line, `release/X.Y`. Cutting a line and publishing a version are separate steps, and the maintainer starts each workflow by hand. The details, commands included, are in [docs/RELEASING.md](../docs/RELEASING.md).

**To cut a release line** (`cut-release.yml`, from 1.5 on):

1. The maintainer starts the workflow on `master` with the milestone's merge commit, whose version must be `X.Y.0`. A dry run comes first, and is the default.
2. It runs the full suite on the commit. A dry run stops here and creates nothing.
3. A real run creates `release/X.Y` at the commit and opens one pull request, into the line, that empties the pre-release marker, so the line builds `X.Y.0`. The run starts its gate itself. It opens nothing into `master`: the milestone spec's own completion pull request already moved `master` to `X.Y.0-dev.0.0` ([#465](https://github.com/juvenal/openrender/pull/465)).
4. The maintainer merges it. A run that stopped after creating the line is finished by running it again with the same commit, before the line's pull request is merged.

**The lines of 1.0 to 1.4** were merged before the workflow existed. They were prepared by hand from their milestones' merge commits. The first pull request into such a line makes it releasable: it sets the version to `X.Y.0` with an empty pre-release marker, brings the packaging and the CI workflows the line needs, and gives the line its own lists of skipped and nightly-only tests. 1.0.0, 1.1.0, 1.2.0, 1.3.0, 1.4.0 and 1.4.15 are published. No cut moves `master`: spec 047's completion pull request raises it to 1.5.0.

**Patch versions.** A fix merged into `master` is checked on the tip of the newest release line only. If the bug is there, the fix is ported to that line by a pull request that also raises the line's patch version; older lines get nothing. Only the version at a line's tip is tagged: `release/1.4` took fifteen fixes (1.4.1 to 1.4.15) and 1.4.15 alone is published.

**To publish a version:**

1. Changes go into `release/X.Y` through pull requests that pass `release-gate`, the full suite on macOS and Linux.
2. `ChangeLog.md` on the line has the version's section. From `release/1.5` on the documentation session adds it, through a pull request into the line, once a port merges; up to `release/1.4` the port pull request writes it. Nothing is published without it: no dry run and no publish run starts until the section is on the line.
3. A dry run tests the tip of the line and builds and tries the packages, publishing nothing.
4. The maintainer confirms the commit and the version, and a publish run, started within 7 days of the dry run, tags the commit `vX.Y.Z` and publishes the dry run's packages. A version tag is made only by that run, never by hand.

From `release/1.5` on, the patch versions `X.Y.N` (`N >= 1`) of the newest line are published by `patch-release.yml`, which, after the line's `ChangeLog.md` has the version's section, starts the dry run and then the publish run every night, without the maintainer's confirmation; on `release/1.4` it starts the dry run only, as a rehearsal. A line's first version, `X.Y.0`, is always confirmed and published by hand (`docs/RELEASING.md`, "Patch versions, every night").

## Version marker

`orender -v` prints the version with a pre-release marker, `X.Y.Z-dev.S.F`, so two commits of `master` can be told apart and ordered. `X.Y.Z` is the version in `project()` of the root `CMakeLists.txt`: the last milestone `master` has passed, 1.4.0 until spec 047. `S` counts the spec merges since that milestone and `F` the fix merges since the last spec. Both are whole numbers kept in the repository, in the default of `OPENRENDER_VERSION_PRERELEASE` in the same file. The build never asks git for them.

- **Who bumps it.** A spec's completion pull request raises `S` by one and sets `F` to 0. A fix pull request raises `F` by one. A milestone spec's completion pull request moves `X.Y` to the next minor version and starts the marker again at `dev.0.0`. For example, `1.4.0-dev.0.17` is 17 fixes after spec 042, the next spec makes it `1.4.0-dev.1.0`, and spec 047 makes it `1.5.0-dev.0.0`.
- **How it orders.** `S` is compared first, then `F`, both as numbers: `dev.0.17` sorts before `dev.1.0`, and `dev.1.2` before `dev.1.10`. Every `X.Y.Z-dev.S.F` sorts before `X.Y.Z` itself, although it is built after it; this is accepted, because the marker orders the builds of `master` and is never compared with a release. The `.deb` and `.rpm` packages carry it as `X.Y.Z~dev.S.F`, which sorts the same way.
- **What carries it.** The strings: `orender -v`, `oshader -v`, `orender-wire`, the `##Creator` line of a written RIB, the display host info and the package names. The numbers stay `X.Y.Z`: `rendererinfo("version")`, the library SOVERSION and `openRenderConfigVersion.cmake` (a CMake package version cannot hold a pre-release). Saved files and the network protocol carry their own format versions (see [Versions](#versions)), not openRender's.
- **Overrides.** `-DOPENRENDER_VERSION_PRERELEASE=<label>` on the command line wins, then the environment variable of the same name, then the default. An empty value means no marker, a clean `X.Y.Z`. Any SemVer pre-release is allowed, for example `alpha.1`.
- **Nightly builds.** The date replaces `dev.S.F`: `X.Y.Z-nightly.YYYYMMDD`. It sorts after every `X.Y.Z-dev.S.F` and before `X.Y.Z`.
- **On a release line.** The first pull request into `release/X.Y` sets the default to empty, so every build of the line is a clean `X.Y.Z`. For a line cut by `cut-release.yml` that is the cut's own pull request. `publish-release.yml` refuses to publish a version whose marker is not empty.

## Packages

The `Packages` workflow (`.github/workflows/package.yml`) builds these ten files. It publishes nothing itself: the nightly workflow and the release workflow call it. It also runs, as a report, on a pull request that touches the packaging.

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
| Release branches and version tags protected | | Done (22 December 2026) |
| Packages built and tried, nothing published | | Done ([#399](https://github.com/juvenal/openrender/pull/399)) |
| Nightly builds | | Done ([#400](https://github.com/juvenal/openrender/pull/400); first published 21 December 2026) |
| Release workflows: cutting a line, publishing a version | | Done ([#432](https://github.com/juvenal/openrender/pull/432)) |
| `master` no longer has to be up to date to merge | | Done ([#441](https://github.com/juvenal/openrender/pull/441)) |
| First versions published | | Done (1.0.0 and 1.4.0, 24 December 2026; 1.1.0, 1.2.0 and 1.3.0, 25 December 2026) |
| Patch versions from the newest release line | | Done: 1.4.1 to 1.4.15 ported ([#456](https://github.com/juvenal/openrender/pull/456)), 1.4.15 published 25 December 2026 |

## Still to decide

- The bugfix and hotfix process: where fixes branch from, and how a fix to a release returns to `master`.
- How long each release line is supported.
- Whether publishing a release also publishes the documentation site.

## Keeping this document current

`DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md` is the only copy. The documentation site builds its page about the process from it, so edit only that file. A change to the process updates it in the same pull request, including the status line, the rollout table and, if needed, the diagram in `DEVNOTES_DETAILS/images/`.
