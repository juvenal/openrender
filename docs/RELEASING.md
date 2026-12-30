# Releasing openRender

How a version `vX.Y.Z` is made and published. The branch and pull-request rules are in
[DEVELOPMENT_PROCESS.md](../DEVNOTES_DETAILS/DEVELOPMENT_PROCESS.md); nightlies are described there too.

## Versions

openRender follows Semantic Versioning, and the minor version follows the milestones:

| Version | Milestone (the merge of) | Commit |
|---|---|---|
| 1.0 | spec 022, domain separation | `010ce049` |
| 1.1 | spec 039, Sobol sampling | `9db0491e` |
| 1.2 | spec 030, the hider table and `Integrator "classic"` | `c2e3cce3` |
| 1.3 | spec 054, one shading rate on every hider | `f2239f76` |
| 1.4 | spec 042, `Integrator "direct"` | `14a0f5f6` |
| 1.5 | spec 047, full RSL 2.0 | |
| 1.6 | spec 049, the OSL backend | |
| 1.7 | spec 050, `Integrator "pathtrace"` | |
| 1.8 | spec 051, full runtime plug-in loading | |

1.0 to 1.4 were merged before the release workflows existed; their lines are made by hand ([Past lines](#past-lines)).
From 1.5 on, `cut-release.yml` cuts each line at its milestone's merge ([Next lines](#next-lines)). Within a major
version everything stays compatible; a change that breaks compatibility needs a new major version.

`master` carries the last milestone it has passed with a prerelease marker: `project(openRender VERSION X.Y.Z)` and
`OPENRENDER_VERSION_PRERELEASE_DEFAULT` (`dev.S.F`) in the root `CMakeLists.txt`. `S` counts the spec merges since the
minor and `F` the fix merges since the last spec: a spec's completion PR raises `S` and sets `F` to 0, a fix PR raises
`F`, and a milestone spec's completion PR moves the minor itself and starts again at `dev.0.0` (1.4.0-dev.S.F until spec
047's PR makes it 1.5.0-dev.0.0). Cutting a line never changes master's version. Nightlies are tagged
`vX.Y.Z-nightly.YYYYMMDD` with master's version.

### Saved files

openRender's version is independent of every interface and file-format version. Saved files and the `-P:N` network
handshake carry versions of their own, and follow the same rule:

- A file or a peer of the same major version and an equal or older minor version is accepted.
- A newer minor version of the same major is accepted with one warning; another major version is refused with a
  message naming both versions.
- A minor version may only append to a format. Reordering or reinterpreting anything needs a new major version.
- The saved-file header has an extension section (#428) that lets a reader name and skip what a newer minor version
  added. It merges before `master` moves to 1.5.

#427 tracks the work that keeps saved files, network peers and unversioned plug-ins compatible within a major version.

## Release lines

Each minor version has a line, `release/X.Y`. A line takes changes only through a pull request that passes
`release-gate` (`.github/workflows/gate-release.yml`): the full suite on macOS and Linux, with the line's own
`tests/ci/skips.txt` and `tests/ci/nightly-only.txt`. A line can't be deleted or force-pushed, and `vX.Y.Z` tags
can't be moved or deleted (`.github/rulesets/`).

### Cutting a line

`cut-release.yml` cuts `release/X.Y` from a master commit, normally the milestone's merge, which must have version
`X.Y.0`. It is started by hand on master, first as a dry run (the default), then for real:

```
gh workflow run cut-release.yml --ref master -f sha=<commit> -f version=1.5
gh workflow run cut-release.yml --ref master -f sha=<commit> -f version=1.5 -f dry-run=false
```

1. It checks that the run was started on master, that the commit is on master and has version `X.Y.0`, and that the
   line doesn't exist yet. A dry run reports a failure of any of them as a warning and goes on, so a rehearsal can test
   any commit of master; a cut refuses.
2. It runs the full suite on the commit. A dry run stops here and creates nothing.
3. It creates `release/X.Y` at the commit. The ruleset lets a new line be created; after that it takes changes only
   through pull requests.
4. It opens a pull request into the line that empties the prerelease marker, so the line builds `X.Y.0`. A pull
   request opened by a workflow starts no workflow, so the run starts its gate itself. Master is left alone: the
   milestone spec's completion PR already set it to `X.Y.0-dev.0.0`.

The maintainer merges it. The commits carry the maintainer's name and GitHub address. A cut that stops after
creating the line is finished by running it again with the same commit: it accepts a line already at that commit and
skips every step already done. Run it again before merging the line's pull request, which moves the line past the
commit; after that, open whatever is missing by hand.

### Past lines

The lines of the versions merged before the workflows existed, 1.0 to 1.4, are made by hand from their milestone's
merge commit; their commits have no CI to run. The first pull request into such a line makes it releasable:

- it sets `project(openRender VERSION X.Y.0)` and leaves the prerelease marker empty;
- it brings the packaging (CPack, the install components, the vcpkg triplets, `scripts/ci/package.sh`) and the CI it
  needs: `test-suite.yml`, `gate-release.yml`, `package.yml`, `publish-release.yml`, `.github/actions/`, `scripts/ci/`.
  A pull request runs `gate-release.yml` from its own tree, so the first PR into a line that has no CI can bring it;
- its skip and nightly-only lists name only the tests that tree registers (the runner fails on an unknown name).

Each starts at its milestone's merge commit, listed in [Versions](#versions).

### Next lines

From 1.5 on, `cut-release.yml` cuts each line at its milestone's merge, first as a dry run. The milestone's merge
carries version `X.Y.0` because the spec's own completion PR moved master's minor; the cut opens no pull request into
master. Spec 047's completion PR moves master to `1.5.0-dev.0.0`, and `release/1.5` is cut at its merge.

## Publishing a version

`publish-release.yml` publishes a version in two runs, both started **on the release line**: by hand, or by the nightly patch job below. GitHub builds and
tests the tip of the branch a run is started on, so the commit to release is the line's tip, and the version, the
packaging and the test lists all come from the line itself.

**No version is published without its changelog.** `ChangeLog.md` on the line must have the version's section
(`## [X.Y.Z]`) before the dry run starts; with no section, start neither the dry run nor the publish run. From
`release/1.5` on the documentation session adds it through its own pull request into the line, once told of the port;
on the lines up to `release/1.4` the port pull requests write it. Nothing checks this for a run started by hand. The
nightly patch job (`vX.Y.N`, from `release/1.5` on, below) waits for the section, so nothing is tested or published
before that pull request merges.

1. **Dry run.** Test and build; publish nothing.

   ```
   gh workflow run publish-release.yml --ref release/1.3 -f sha=<tip of release/1.3> -f version=1.3.0
   ```

   It fails if the line's tip is not that commit. It also checks the following; a dry run reports a failure of any of
   them as a warning and goes on, so a rehearsal can run on any branch, while a publish run refuses:
   - the version matches `CMakeLists.txt`;
   - the prerelease marker is empty;
   - the branch is `release/X.Y`;
   - the tag doesn't exist yet.

   It then runs the full suite and builds and tries the ten packages.

2. **Confirm.** The maintainer confirms the commit and the version's name.

3. **Publish run.** Start it within 7 days of the dry run, while the dry run's packages are kept:

   ```
   gh workflow run publish-release.yml --ref release/1.3 -f sha=<same commit> -f version=1.3.0 \
       -f publish=true -f dry-run-id=<the dry run's run id>
   ```

   It refuses if any of the dry run's checks fails, or if the dry run is not a successful dry run of the same
   commit. If the line moved after the dry run, the commit is no longer its tip: start a new dry run. Otherwise it
   creates the tag `vX.Y.Z` on the commit (a version tag is made only by this run, never by hand) and publishes the
   dry run's packages, `SHA256SUMS` and the list of skipped tests. A version is marked as the latest release only
   when it is the highest one, so publishing an older line later doesn't take that place.

The packages are the nightly's: the self-contained Linux archives (x86_64, arm64), the `.deb` packages for both
architectures, the desktop archives and `.deb` packages, and the macOS arm64 installer and archive.

### Patch versions, every night

`patch-release.yml` takes these steps for the patch versions of the newest line. It runs every night at 05:47 UTC
and can be started by hand. It looks at the tip of the highest `release/X.Y` only. It does nothing when the tip's
version is `X.Y.0`, when the prerelease marker is set, when the version's minor is not the branch's, or when the tag
`vX.Y.Z` exists. It waits while the tip's `ChangeLog.md` has no section `## [X.Y.Z]`: the documentation session's
pull request adds it, and that moves the tip, so no dry run is started before it. Otherwise:

- With no dry run of the tip for that version, or one older than 6 days, it starts one.
- When the dry run passed, it starts the publish run with the dry run's id, from `release/1.5` on. On
  `release/1.4` it stops there: the dry run is a rehearsal, and the maintainer publishes 1.4 patches by hand,
  confirming as above; the rehearsal's run id can be used for that publish run while it is less
  than 7 days old.
- While a dry run or publish run is under way, it waits.
- After a run was cancelled, it waits 12 hours; a run that no runner took counts as cancelled, and
  `rerun-unstarted.yml` starts it again in that time. After that the run is ignored and the next night starts a
  new dry run.
- When a dry run or publish run failed after one of its jobs started, it opens the issue "Patch release failed", or comments
  on it once per run, and starts nothing more until the line's tip moves. The next published version closes the
  issue.

The two limits, `X.Y.N` with `N >= 1` and `release/1.5` and later, are in `scripts/ci/patch-release.sh`, which
tests its own decision table before each run; no input changes them. A line's first version, `X.Y.0`, is always published
by hand.
