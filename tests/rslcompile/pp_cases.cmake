# The preprocessor-error fixtures' cases (spec 043, tasks.md T018; FR-032, O-21, O-24). Included by run_transcript.cmake with the
# case directory tests/rslcompile/fixtures/pp. One source per kind of preprocessor diagnostic; the capture target
# or043-capture-pp records master's stdout, stderr, exit status and output files for each into
# reference/<platform>/pp_diagnostics.txt.
#
# Compiler_PreprocessErrorsFail (Phase 2) compares the DIAGNOSTIC TEXT of the library's records with this file. The exit status
# and output-file columns record master's behaviour (most kinds exit 0 and write the object today: GitHub #206) and are not
# asserted after Phase 4. The skipped-group fixture's expectation is hand-written (nothing is reported after the O-24 guard).

rslc_case(error-directive ARGS error-directive.sl)
rslc_case(missing-include ARGS missing-include.sl)
rslc_case(invalid-directive ARGS invalid-directive.sl)
rslc_case(unterminated-if ARGS unterminated-if.sl)
rslc_case(invalid-redefinition ARGS invalid-redefinition.sl)
rslc_case(warnings-only ARGS warnings-only.sl)
rslc_case(missing-include-and-parse-error ARGS missing-include-and-parse-error.sl)
rslc_case(error-and-syntax-error ARGS error-and-syntax-error.sl)
rslc_case(error-and-class-shader ARGS error-and-class-shader.sl)
rslc_case(skipped-group ARGS skipped-group.sl)
