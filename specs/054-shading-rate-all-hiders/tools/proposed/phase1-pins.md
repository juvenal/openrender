# Phase 1: proposed changes to pinned references (tasks.md T033 and T037; PAUSE: nothing here is applied)

Each is an additive or a deleting change forced by Phase 1's code; no threshold is touched.

## 1. `tests/architecture/allowlist.txt` (T037; FR-060, RQ4, Q18): delete one line

`CReyes::inFrustum` now calls Geometry's `inFrustum(geometryFrame(), ...)` instead of `CRenderer::inFrustrum`, so the edge is gone and `archcheck`
reports `STALE DB-011 link src/ri/hiders/reyes.cpp -> _ZN9CRenderer10inFrustrumEPKfS1_ (edge no longer present; delete the entry)`.

```diff
-DB-011  link     src/ri/hiders/reyes.cpp  ->  _ZN9CRenderer10inFrustrumEPKfS1_   # CRenderer::inFrustrum(float const*, float const*)
```
(167 lines to 166.) No line is added.

## 2. `tests/architecture/metrics-baseline.txt` (T037): lower the Hiders row by one reference

`archcheck` prints `METRIC Hiders refs 485 (baseline 489) distinct 68 (baseline 69)` on this tree (486 on the Phase 0 tree, so this change is -1 reference and
-1 distinct member; the baseline file itself had not been lowered since the merge of specs 032, 030 and 056). Proposed, following the instruction to lower by
the one reference this phase retires:

```diff
-Hiders            489    69
+Hiders            488    68
...
-TOTAL             491    71
+TOTAL             490    70
```
plus one history comment line above the table in the style of the others, for example:
`# Spec 054 phase 1 (2026-11-24): CReyes::inFrustum reads Geometry's frustum planes (CGeometryFrame) instead of CRenderer::inFrustrum: Hiders 489 -> 488 references and 69 -> 68 members, TOTAL 491 -> 490 and 71 -> 70 (archcheck reports 485 and 68 on the tree: the older -3 was never taken).`
If the maintainer prefers the baseline to follow archcheck (485 / 68, TOTAL 487 / 70), say so.

## 3. `tests/unit/scene_interface/reference/declared_set.txt` (T033; pinned reference of `SceneInterface_Services`): one line gains, one number changes

`Option "shadingrate" "camerahits"` is declared in the standard declarations (`declarations.cpp`, one table for the renderer session and for `CRiStandardSession`),
first of all (before `samples`), so that every existing variable keeps its number and the reference gains one line, the last (the precedent: spec 057's `samples`).
Without it `RiOption ... "camerahits"` would be rejected by the RIB parser's "Parameter not declared" check. Today `SceneInterface_Services` fails with
`line 2: expected [variables 124] actual [variables 125]`.

```diff
-variables 124
+variables 125
...
 v 123 samples type=10 container=1 storage=0 entry=- numFloats=1 numItems=1 marker=0x0
+v 124 camerahits type=9 container=1 storage=0 entry=- numFloats=1 numItems=1 marker=0x0
```
(The `type=9 container=1 storage=0 entry=- numFloats=1 numItems=1 marker=0x0` tail is the one of the other string options, `mode` (line 97) and `imageio` (line 125).)
