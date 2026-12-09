# Spec 034: timing note (SC-007, tasks.md T097)

A group of one layer is today's plain instance, so a scene with no `reference` runs no code this spec added on its hot path (the only cost is the reference scan of four statements' parameter lists
at RIB time). The measurements below are one run each, through `cpujob`, on macOS (Apple Silicon, shared with other sessions' jobs), at the tree of this phase. Machine load differs between the runs, so
they are a bound, not a benchmark.

## The everyday visual set

`build/start-tree/visual-times.txt` (the re-baselined starting tree, the slower of two readings: 229.3 s, section 12 of `validation.md`) against `build/p6-everyday.log` (this tree, the everyday command
`ctest -LE 'determinism-sweep|gi_determinism_long' -j4`, 2646 tests, wall time 370 s):

| | Starting tree | This tree |
|---|---|---|
| `Visual_*` tests common to both | 294 | 294 |
| sum of their wall times | 229.3 s | 195.7 s (0.85 of the baseline) |
| tests more than 10 percent and more than 1 s slower than their baseline | | **0** |

No test is slower beyond the rule (T097's 10 percent, which this phase also bounded by 1 s so that a 0.05 s test is not called a regression for 0.01 s), so none was re-run alone and there is no finding.

## The nodes that nothing reads

`Network_Lazy_UnreadNodeNeverRuns`, `Network_Lazy_ReadOnlyByUnreadNever` and `Network_Lazy_ReadNodeRunsOncePerBatch` (`tests/networks/test_lazy.cpp`, the observer `setNetworkRunObserver`): an unread node is run zero times, a
node read only by an unread node is run zero times, and a node that is read runs exactly once per batch (equal to the batch count; a node read by two parameters runs as often as when it is read by one). All three
pass in `build/p6-everyday.log`. A Bxdf network's nodes run once per batch only with a consumer installed and never without one (`NetworkBxdf_NodesRunOncePerBatch`, `NetworkBxdf_NoConsumerIR026Identity`).

## The sweep

The 33 new `DeterminismSweep_network-*` entries run in **2.7 s** wall at `-j2` (`build/p4/p6-sweepnew.log`; about 5 s of test time summed): each is a 64 x 64 scene with one sample per pixel, so the entries add
well under half a percent to the sweep. The whole sweep (948 entries, `ctest -L '^determinism-sweep$' -j2`) took **712 s** (`build/p6-sweep.log`), against 948 s for the 915 entries of the re-baselined starting tree
(section 12): the difference is machine load, not the 33 entries.
