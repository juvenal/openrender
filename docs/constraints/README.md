# Constraints

The facts that tests check against the code, kept apart from the release files.

The release files (`ChangeLog.md`, `NEWS.md`, `README.md`, `INSTALL.md`, `AUTHORS.md`, `COPYING.md`, `LICENSE.md` and
`DEVNOTES.md`, the documents CMake installs) are free text: no test requires them to state anything, so rewording one never breaks the build. The one scan that
reads them, `Docs_NoSiteDependency`, only forbids a link to the site (constitution Principle VII).
When a test needs a document to state a fact (a version, a count, a rule), the fact lives here, and the test compares it
with the header, the contract or the tree. Update a release file from these files by hand; nothing checks that the two
agree.

The developer guides under `DEVNOTES_DETAILS/` are not release files: their own `*_DocPaths` tests still read them.

## Format

One file per subject, named after its spec (`052-shading-runtime-library.txt`). Each line is `key: value`; a line that
starts with `#` is a comment and blank lines are ignored. A key appears once. The first comment names the tests that read
the file.

| File | Read by |
|---|---|
| `037-plugin-abi-semver.txt` | `PluginAbi_RegistryConsistency` (`tests/plugins/checks/check_registry_consistency.cmake`) |
| `044-rsl2-structs-arrays.txt` | `Rsl2_DocPaths` (`tests/rsl2/check_doc_paths.cmake`) |
| `052-shading-runtime-library.txt` | `Shade_DocPaths` (`tests/rslshade/check_doc_paths.cmake`) |
| `064-hider-host-interface.txt` | `HiderHost_DocPaths` (`tests/hider_host/check_doc_paths.cmake`) |

A test that reads a file here fails when the file, or a key it needs, is missing: a check that reads nothing must not
pass. A value that follows the code fails its test when the code moves: a step of `kRendererServicesVersion` updates
`renderer-services-version` in `052-shading-runtime-library.txt`, in the same pull request.
