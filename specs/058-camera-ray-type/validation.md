# Validation: The Camera Ray Type at the Source

Spec 058 (GitHub #267). The implement stage fills this file: every
checkpoint appends its commands, counts and what is still red (tasks
T001, T013, T033, T053, T059, T066, T079, T080). This first version
holds only what the analyze stage asked to record.

## Known coverage limits (analyze stage, kept and closed at T080)

- **-P:N (FR-002, the edge case "A -P:N network server").** No task
  renders a scene under `-P:N`. A server makes its batches with the same
  `CHider` producers as the client, and the label is computed per batch
  from the same inputs (research R8). The oracle and the matrix run
  `-t:1` and `-t:4`; the `-P:N` path carries images and GI records,
  never a batch label. Covered by construction, not by a test.
- **The imager and a bare execution (SC-002, US2 AS4).** Neither builds
  a classified batch: the imager builds no `ShaderGlobals`, and a bare
  execution is the library facade. Their `None` is the default of an
  unclassified batch. It is checked through the classifier's default
  (`ShadingContract_OriginClassification`, invariant 4) and the
  fabricated batches of `case_globals_double.cpp` (rows 12 and 14), not
  through a rendered producer.
