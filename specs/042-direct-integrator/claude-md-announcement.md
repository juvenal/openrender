# Announcement of the CLAUDE.md change of spec 042 (for the other sessions; sent by the coordinator after the phase's commit)

Spec 042 (the direct integrator, branch `042-direct-integrator`, worktree `openrender-worktrees/042-direct-integrator`) edits `CLAUDE.md` in its worktree only (the main checkout is untouched). If you edit
`CLAUDE.md` in another worktree meanwhile, expect a textual conflict in the places below; the "Spec-kit agent rules" section is unchanged, byte for byte.

What changed, and where (the exact text is in `specs/042-direct-integrator/claude-md-addition.md`):

1. **Known gotchas**: a new **gotcha 56** after gotcha 55 (the direct integrator: selection and notices, D20's three pieces, the consumer amendment and the frame slot, the conventions, MIS, the `emissive` Bxdf, the hand-off,
   what is recorded). If your branch also adds a gotcha, take the next free number when you bring this in.
2. **Gotcha 28** (the services history): one sentence appended, `kRendererServicesVersion` 2.10.0 since spec 042 (`IAreaLightSampler::intersectEmitters`, additive with a default body).
3. **Testing**: six new lines after the `-L light_service` line (`-L '^direct$'`, `'^direct_matrix$'`, `'^direct_d20$'`, `'^direct_mis$'`, `'^direct_parity$'`, the opt-in `'^direct-cost$'`), a paragraph noting that `-L direct` also
   selects its sub-labels, and the sweep count: **1064 entries** (36 new, `DeterminismSweep_direct-*`), the default determinism set stays 179. The everyday run count is in the addition.
4. **Architecture**: a sentence at the end of "Hider and integrator registries, the Transport domain" (the direct integrator is a rendering integrator, integrator interface 2.1.0, light ABI 1.1.0) and one at the end of
   "Closure model, the BSDF table, closuremode and Bxdf" (the interim rules are the `classic` cell rules; `wantsOutput`, `emissive`, `closureTreeHasTransparent`).
5. **Repository layout**: one line under `src/ri/` for the new `transport/` files.
6. **Active Technologies**: two lines for 042-direct-integrator after the 041 entry. **Recent Changes**: one entry for 042-direct-integrator at the top.

Nothing else in `CLAUDE.md` moved. New behaviour a session may meet: `Integrator "direct"` now renders on reyes, zbuffer and raytrace (it used to be refused); `Option`/`Attribute "shade" "string surfacefallback"` exists;
the determinism sweep has 36 more entries; `tests/direct/` and `DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md` are new.
