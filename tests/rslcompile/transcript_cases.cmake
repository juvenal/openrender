# The oshader transcript's cases (spec 043, tasks.md T017). Included by run_transcript.cmake, which defines rslc_case():
#
#   rslc_case(<label> [JIT] [ARGS <arg>...] [ENV <NAME=value>...])
#
# Every case runs `oshader <args>` from a fresh copy of tests/rslcompile/corpus/ with SHADERS_INCLUDE, PPINC and
# OPENRENDER_DUMP_IR, ORENDER_INSTR_LEVEL and ORENDER_INSTR_OUTPUT unset unless ENV sets them, and LC_ALL=C. JIT marks a case whose expected text depends on whether the build has the JIT
# (without it `--jit` is refused). The corpus covers every option and failure class of the unchanged command line.
#
# Not here, on purpose: `-std=...` and `--diagnostics=json` (the pre-change oshader cannot produce them: Phase 4's
# Oshader_StdOption and Oshader_DiagnosticsJson test them), and the no-argument and `--help` texts (pinned by
# src/libshader/tests/reference/<platform>/oshader_help.txt). `-d debug` and `-x 4` are not here either: they print the
# preprocessor's 26 LOG_DEBUG traces, which O-9 removes (tools/debug_before_<platform>.txt records them before).
# No case other than pp-missing-include and pp-hash-error (FR-032) may print a preprocessor `Error:` line.

rslc_case(version ARGS -v)
rslc_case(plain ARGS clean.sl)
rslc_case(quiet ARGS -q clean.sl)
rslc_case(two-inputs ARGS clean.sl clean2.sl)
rslc_case(wildcard ARGS clean*.sl)

# warnings and errors
rslc_case(warn ARGS warn.sl)
rslc_case(warn-nw ARGS -nw warn.sl)
rslc_case(parse-error ARGS parse.sl)
rslc_case(err ARGS err.sl)
rslc_case(err-nw ARGS -nw err.sl)
rslc_case(err-ne ARGS -ne err.sl)
rslc_case(err-nw-ne ARGS -nw -ne err.sl)
rslc_case(fatal ARGS fatal.sl)
rslc_case(resolution-info ARGS -ri clean.sl)

# include directories and defines
rslc_case(inc-space ARGS -I incl useinc.sl)
rslc_case(inc-attached ARGS -Iincl useinc.sl)
rslc_case(def-space ARGS -D FLAG defd.sl)
rslc_case(def-space-value ARGS -D FLAG=2 defd.sl)
rslc_case(def-attached ARGS -DFLAG defd.sl)
rslc_case(def-attached-value ARGS -DFLAG=3 defd.sl)
rslc_case(env-shaders-include ENV SHADERS_INCLUDE=incl ARGS useinc.sl)
rslc_case(env-ppinc ENV PPINC=incl ARGS useinc.sl)

# output names and formats
rslc_case(out-one ARGS -o out.rslo clean.sl)
rslc_case(out-two-inputs ARGS -o out.rslo clean.sl clean2.sl)
rslc_case(out-unwritable ARGS -o nodir/out.rslo clean.sl)
rslc_case(legacy-sdr ARGS --legacy-sdr clean.sl)
rslc_case(jit JIT ARGS --jit clean.sl)
rslc_case(jit-out JIT ARGS --jit -o x.slo clean.sl)

# log levels
rslc_case(log-warn ARGS -d warn clean.sl)
rslc_case(log-info ARGS -d info clean.sl)
rslc_case(log-bogus ARGS -d bogus clean.sl)
rslc_case(log-x1 ARGS -x 1 clean.sl)
rslc_case(log-x9 ARGS -x 9 clean.sl)

# unknown and incomplete options
rslc_case(unknown-option ARGS -bogus clean.sl)
rslc_case(unknown-option-nw ARGS -nw -bogus clean.sl)
rslc_case(trailing-I ARGS clean.sl -I)
rslc_case(trailing-D ARGS clean.sl -D)
rslc_case(trailing-o ARGS clean.sl -o)

# the hidden input that a later phase moves into the library's options
rslc_case(dump-ir ENV OPENRENDER_DUMP_IR=1 ARGS tiny.sl)

# input failures
rslc_case(no-input ARGS -nw)
rslc_case(missing-input ARGS missing.sl)

# FR-032 (O-21): both exit 0 and write the object today; Phase 4 changes them on purpose (reviewed tasks)
rslc_case(pp-missing-include ARGS missinc.sl)
rslc_case(pp-hash-error ARGS hasherr.sl)
