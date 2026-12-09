# Contract: checks, tests and the byte-identity proof

Implements FR-021 to FR-024, SC-001 to SC-008. Research R15 to R18. Names are targets; tasks.md fixes the final list.

## Test shaders (`tests/networks/shaders/`, never `shaders/`, never `tests/shaders/probes/`: O-4, approved 2026-12-03)

Compiled by `tests/networks/CMakeLists.txt` with `CMake/CompileShader.cmake` (`.rslo` always, `.slo` with the JIT) into `${CMAKE_CURRENT_BINARY_DIR}/shaders`,
one target `networks_shaders`. Every test and sweep entry that uses them puts that directory in front of `OPENRENDER_TEST_SHADERPATH`. The 137-shader checks do
not read this directory, so their count and references are unchanged.

| Shader | Kind | Outputs / varying inputs | Use |
|---|---|---|---|
| `nw_s` | node | `output varying float f = s` | chains (A) |
| `nw_square` | node | `output varying float f = s * s` | derivatives |
| `nw_scale` | node | `varying float x`, `uniform float k`; `output varying float f = k * x` | chains (B), uniform-into-varying |
| `nw_two` | node | `output varying float f`, `output varying color c` | two-output node |
| `nw_uniform` | node | `output uniform float f` | broadcast |
| `nw_time` | node | `output varying float f = time` | static-for-shading |
| `nw_globals` | node | writes `Ci`, `Oi`, `N`, `P`, `s`; calls `illuminance`, `diffuse`, `ambient`, `gather`, `occlusion`; `output varying float f` | isolation and the gate |
| `nw_random` | node | `output varying float f = random()` | identity and determinism |
| `nw_color`, `nw_point` | node | `output varying color c` / `output varying point p` | the conversion pair |
| `nw_matrix` | node | `output varying matrix m` | matrix connection |
| `nw_aov` | node | a parameter named like a declared AOV | R4 refusal |
| `nw_light`, `nw_disp`, `nw_atmos`, `nw_imager` | non-surface | | node type refusal (tasks.md T014) |
| `nw_surface_f`, `nw_surface_c` | consumer surface | `varying float Kd` / `varying color Kd`; `Ci = Kd` | probes |
| `nw_surface_deriv` | consumer surface | `varying float Kd`; writes `Du(Kd)`, `Dv(Kd)` and `Deriv(Kd, s)` into `Ci` | derivative probes |
| `nw_surface_m` | consumer surface | `varying matrix M`; the colour of a fixed point transformed by it | matrix connection |
| a point-like consumer | consumer surface | a `varying point` and a `varying normal` parameter | the conversion pair |
| `nw_surface_local` | surface | the same derivative expressions over a local `varying float x = s * s` | the derivative oracle |
| `nw_surface_uniform` | consumer surface | `uniform float Kd` | varying-into-uniform refusal |
| `nw_displace` | consumer displacement | `varying float amount` | displacement networks |
| `nw_displace_local` | displacement | the same displacement over a local expression | the displacement oracle (T056) |
| `nw_*_slo` copies | node | the same bodies under distinct names | mixed-format scenes (GitHub #167: the first format loaded serves a name) |

## Labels and tests

| Label | Tests |
|---|---|
| `networks` | `Pattern_Grammar_*` (RIB, C API, the missing handle, the empty handle, ObjectBegin), `Pattern_Scope_*` (US1.1 to US1.3), `Pattern_RibOutRoundTrip`, `Pattern_Bindings_python`, `Pattern_Bindings_lua`, `Pattern_PreviewIgnores`, `Pattern_NetClient`, `Network_Refusal_*` (each asserting the diagnostic, the unchanged binding and the unchanged key sequence: `Network_Refusal_Declare`, `_Attribute`, `_Option`, `_DisplayChannel`, `_Hider` pin today's "not declared" at the existing call sites and `Network_Refusal_Primitive` the new primitive wording (K-6); `Network_Refusal_Split_*`, rows 1 to 5 of contracts/reference-parameters.md "Split" on all four statements, O-5 included; `Network_Refusal_EmptyHandle`, `Network_Refusal_MissingName`; `Network_Refusal_Resolve_*`, rows 6 to 13 and US1.4, US1.5, US4.1, US4.2; `Network_Refusal_ShaderType_*`, the six statements that take no reference, US4.3), `Network_SitesTakeGroup` (K-1: every site that reads a slot is run with a `CShaderGroup` and no backend receives the group), `NetworkProbe_*` (hand-computed pixels), `Network_Formats_*`, `Network_Lazy_*`, `Network_Isolation_*`, `Network_UsedParameters_Union`, `Network_StaticForShading_Time`, `Network_PrimvarsBindTerminal`, `Network_MessagesReadTerminal`, `Network_NoReferenceIsPlainInstance`, `Network_Identity_*` (one key per node, shared node across objects), `Network_Keys_*` (one key per node, a refused statement takes none whatever refuses it, and `Network_Keys_PreWorldSharesOrdinal`, the inherited key sharing with no `FrameBegin`, pinned), `Network_Scope_*` (including the pre-world, object-block, instance and archive cases), `NetworkBxdf_*`, `Network_DocPaths` |
| `bxdf`, `closures` | `Bxdf_Layout_C17` (1.1.0 offsets), `Bxdf_Registry_*` (the newer-minor case at 1.2.0), `Closure_DocPaths` (reads 1.1.0) |
| `shading_system` | `ShadingSystem_GroupOneLayer` (new expectation, FR-010) |
| `architecture` | unchanged; must pass with no allowlist line added or removed |
| parity | `Parity_network-chain3`, `Parity_network-twooutput`, `Parity_network-deriv` (reyes, zbuffer, raytrace; existing thresholds; `ShadingRate` finer than the pattern) |
| `determinism-sweep` | 33 entries: `network-{chain2,chain3,fanout,twooutput,displace}-{reyes,zbuffer,raytrace}{,-slo}` (30) and `network-mixed-{reyes,zbuffer,raytrace}` (3), scenes generated by `specs/034-pattern-bxdf-networks/tools/gen_scenes.py`, environment block "spec 034" in `tests/visual/determinism-scenes.cmake` |

### Hand-computed probes (SC-002)

Each probe renders a unit `Patch "bilinear"` facing the camera (its `s` and `t` default to its `u` and `v`, 0 to 1 across the square) with `Surface "nw_surface_f"`
(`Ci = Kd`, `Oi = 1`), `PixelFilter "box" 1 1`, one sample per pixel, a `ShadingRate` finer than a pixel and a float display (`Quantize "rgba" 0 0 0 0`, so chain3's `2s` above 1 is not clamped); the expected value at a pixel centre is a closed form
of `s` there (or an equality with a reference render):

| Probe | Network | Expected `Ci` |
|---|---|---|
| chain2 | `nw_s` -> Kd | `s` |
| chain3 | `nw_s` -> `nw_scale(k=2).x` -> Kd | `2s` |
| fanout | `nw_s` -> Kd of two consumers in two objects | `s` in both; one node instance key |
| twooutput | `nw_two.f` -> object 1 Kd, `nw_two.c` -> object 2 Kd (color) | each its own output |
| broadcast | `nw_uniform(f=0.25)` -> varying Kd | 0.25 everywhere |
| deriv | `nw_square` -> Kd; the surface writes `Du(Kd)`, `Dv(Kd)`, `Deriv(Kd, s)` | bit for bit the image of `nw_surface_local`, which computes the same expressions over a local `s * s` (US2.5's oracle: "the same expression over a locally computed varying"), on REYES, zbuffer, raytrace cells and per-hit raytrace (derivative vertices) |
| isolation | `nw_globals` -> Kd | bit for bit chain2's image (no global write and no light escapes the node) |

## The byte-identity proof (SC-001, FR-021)

1. **Oracle**: `python3 -I specs/054-shading-rate-all-hiders/tools/oracle.py --record start-034` in this worktree before its first source edit (the starting tree is master `13f58c75` plus the
   spec artifacts: tasks.md T007; no detached worktree is needed, the tool derives its root from its own path), then, on the finished branch, `--check start-034 --case A --scenes <the
   record's scene list>`: every file of every scene identical. Long: a task run at `--jobs 2` through `cpujob` in the
   background, watched by the coordinator.
2. **Shaders**: `ShaderCompilerImmutability`, `Shaders_BytesUnchanged`, `Compiler_Bytes137` unchanged and green (no compiler change, no shipped shader, no probe added).
3. **Keys**: `LightKey_NoLeakAcrossFailedLight`, `Bxdf_NoKey`, spec 039's key tests green and unchanged; `Network_NoReferenceIsPlainInstance`.
4. **Suites**: the everyday command (`ctest -LE 'determinism-sweep|gi_determinism_long' -j4`) and the full sweep (`-L '^determinism-sweep$' -j2`) green with no
   reference re-captured and no threshold widened, on macOS and on Linux (Ubuntu 24.04, GCC 13 `-Werror`, the spec's own tree over ssh, remote `cpujob -j2`).

## Timing (SC-007)

A group of one layer is today's plain instance, so no code runs on the hot path for scenes without references. `specs/034-pattern-bxdf-networks/perf.md` records the
everyday visual set's wall time before and after on macOS (one run each, through `cpujob`), and the `Network_Lazy_*` observer count (zero runs for an unread node).
