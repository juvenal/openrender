# Draft issue (for the maintainer to file; an agent never files it)

**Title:** A shader instance bound before `WorldBegin` shares its instance key with the world's default surface (correlated `random()` streams)

**Searches before drafting (2026-12-05):** `gh issue list --search "shaderOrdinal" --state all` returned nothing; `--search "instance key" --state all` returned only #293 (RIB-given shader parameters in a named
space are converted at shutter open only), which is a different defect; `--search "pre-world instance key correlated random" --state all` returned nothing. No existing issue duplicates this one.

## Symptom

With no `FrameBegin`, `RiWorldBegin` resets the shader-instance ordinal (`shaderOrdinal`) to 0 and then binds the world's default surface and default light, which take ordinals 0 and 1. A shader instance
made **before** `WorldBegin` (a `Pattern` node, a `Displacement`, a `Surface`, a light) took its ordinal in the earlier numbering, so a pre-world instance and the world's default surface carry the **same
instance key**. The key is part of the sample stream of every draw the shader makes (spec 039), so `random()` and the noise functions of the two shaders are correlated: the same sequence at the same points. The first
user shader of the world takes ordinal 2.

With a `FrameBegin` the ordinals continue through `WorldBegin` (it resets nothing) and the keys differ.

## Evidence

`Network_Keys_PreWorldSharesOrdinal` (`tests/networks/test_keys.cpp`, spec 034 Phase 3, pins the measured behaviour and is green by design):

- no `FrameBegin`: `Pattern "nw_s" "pre"` before `WorldBegin` has `instanceKey == ordinalKey(0)`; after `WorldBegin` the world's default surface has the same key, and the first user `Surface` has `ordinalKey(2)`;
- with `FrameBegin 1`: the pre-world node has `ordinalKey(0)` and the default surface `ordinalKey(1)`.

A pre-world `Displacement` and the default surface share a key today in the same way, on the starting tree of spec 034 (the behaviour is inherited, not introduced by it).

## Why spec 034 does not change it

Changing the numbering moves the key of every shader instance of every scene that has a pre-world shader, and with it every image whose shaders draw random numbers: FR-021 of spec 034 requires every image, file,
key and shader byte of a scene without `Pattern` and `reference` to equal the starting tree's. The inherited rule is pinned by a test so that a change is deliberate.

## Options

1. **Number pre-world instances in a separate ordinal range** (for instance from a high base that `WorldBegin` does not reset), so that no pre-world instance can collide with a world instance. Byte-identity cost: every
   scene with a pre-world shader that draws random numbers changes its image; every key test that pins an ordinal of such a scene moves. The references that would move must be re-rendered and approved one by one.
2. **Stop resetting `shaderOrdinal` at `WorldBegin`** (continue the numbering as `FrameBegin` already does). Byte-identity cost: the first user shader of a world with a pre-world shader takes a later ordinal, and the
   default surface and light take later ones, so their keys move in every scene that has any pre-world shader instance; scenes with none are unaffected if the default surface and light are numbered first as now.
   The same re-capture of the references that move.

Either option needs the maintainer's decision on re-capturing references (CLAUDE.md: no reference is re-captured without a matching approval).
