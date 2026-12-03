# Contract: `L` inside `solar` and the `solar` cone (spec 060; FR-008 to FR-011, #274)

RISpec 3.2 section 13.3 (and the PRMan 13.5 edition): `solar()` casts light "from all points at infinity"; `solar(axis, angle)` "from only
directions inside a cone"; the angle-0 example gives parallel rays. No length of `L` is defined inside `solar`. What follows is openRender's
definition where RISpec leaves it open (approved by the maintainer, Q1, 2026-12-03); the documents mark it as such.

## Inside the light's block

| Form | `L`'s direction | `L`'s length |
|---|---|---|
| `solar(axis, 0)` | `axis` | at least `D_w`; equal to today's `|axis| * D_w^2` whenever that already is at least `D_w` |
| `solar(axis, angle)`, `0 < angle < PI` | the direction inside the cone of half-angle `angle` around `axis` closest to the receiver's head-on direction `-normalize(Ns)`; `axis` when the receiver's `illuminance` cone is the whole sphere or its axis is zero | `D_w` |
| `solar(axis, angle >= PI)`, `solar()`, zero-length `axis` | `-normalize(Ns)` (the receiver's `illuminance` axis; (0, 0, -1) under the axis-less `illuminance(P)`) | `D_w` |

`D_w` is the length of the frame's world-bound diagonal (1 for an empty bound). `L` points from the light toward the receiver, as everywhere in a
light. A shader must not rely on `L`'s exact length inside `solar`; it may rely on `Ps - L` lying past the world bound.

## On the receiver's `illuminance` pass

Unchanged: the receiver reads `normalize(-L)` (a unit vector toward the light), `Cl`, `Ol`, and the light's saved parameters. The receiver's
`illuminance` cone selects the light by the chosen `L`, as before.

## Expected effect

- `solar(axis, 0)` in a scene where today's vector reached past the bound: bit-identical, light side and receiver side.
- `solar(axis, 0)` where it fell short: only the light's own traced `shadow()` changes (it now reaches the occluder), and the volume segments of
  that ray (spec 056).
- `solar(axis, angle > 0)`: the receivers inside the widened cone are lit (no shipped or test light uses it on the camera path).
- `solar()`: a defined direction instead of `L = Ps` (used only by the photon tests, under the illumination hook, which is unchanged).
- The illumination hook (photon emission) receives the same operands as today.
