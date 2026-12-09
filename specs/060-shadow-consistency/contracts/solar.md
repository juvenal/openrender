# Contract: `L` inside `solar` and the `solar` cone (spec 060; FR-008 to FR-011, #274)

RISpec 3.2 section 13.3 (and the PRMan 13.5 edition): `solar()` casts light "from all points at infinity"; `solar(axis, angle)` "from only
directions inside a cone"; the angle-0 example gives parallel rays. No length of `L` is defined inside `solar`. What follows is openRender's
definition where RISpec leaves it open (approved by the maintainer, Q1, 2026-12-03); the documents mark it as such.

## Inside the light's block

| Form | `L`'s direction | `L`'s length |
|---|---|---|
| `solar(axis, 0)` | `axis` | at least `D_w`; equal to today's `|axis| * D_w^2` whenever that already is at least `D_w` |
| `solar(axis, angle)`, `angle > 0`; `solar()` and a zero-length `axis` are `angle` PI with the placeholder axis `(0, 0, 1)` | `u`, by the precedence below | `D_w` |

Precedence for `u` (`a = normalize(axis)`, `t = -normalize(Ns)` for a non-zero `Ns`, `Ns` the receiver's `illuminance` axis; the same in research R4 and data-model.md section 3):

1. `angle <= 0`: `u = a`.
2. `Ns` is exactly `(0, 0, 0)` (a volume step, spec 059): `u = a`, for every angle.
3. The receiver's `illuminance` cone is the whole sphere and `angle < PI`: `u = a`.
4. `angle >= PI` (`solar()` included): `u = t`; under the axis-less `illuminance(P)` that is `(0, 0, -1)`.
5. `0 < angle < PI`: `u = t` when `t` is inside the cone around `a`, else `a` turned toward `t` by `angle` on their great circle (`u = a` when `t = -a`).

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
