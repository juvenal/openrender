# Contract: L, Cl and Ol at run time, both backends (spec 059)

Covers FR-007 to FR-013, FR-019 and US1, US3, US4, US5. The labels RT1 to RT7 are this contract's own (research.md's R1 to R13 are a different list). The interface is what a shader observes. Every rule holds identically for a
`.rslo` (interpreter) and a `.slo` (JIT) shader, for a light and a surface of different formats in one scene, at any thread count, and on
the reyes, zbuffer and raytrace hiders.

## RT1. A light starts opaque

Before each light run (a classic light in `iterateLights`, each sample run of an `AreaLightSource`-bound light, each ambient light in
the three ambient runners: the interpreter's `ambient()`, the JIT's `ambient()` and its prepare step), the light sees `L = 0`,
`Cl = 0` and **`Ol = (1, 1, 1)`** (RISpec 3.2 §12.2). A light that never writes `Ol` leaves it at 1.

## RT2. Each light's `Ol` is visible in its `illuminance` pass

Inside a surface's (or volume's) `illuminance`, on the pass of light k, `Ol` is the value light k had at the end of its `illuminate` or
`solar` block, for the points it ran on, exactly as `L` and `Cl` (RISpec Table 12.1). It does not change during the pass unless the
shader writes it, and one light's value never appears on another light's pass.

An `AreaLightSource`-bound light contributes n passes (one per sample); each pass's `Ol` is that run's, never scaled by `V / (n p_A)`
(only `Cl` is, spec 057).

## RT3. The light-parameter layout does not move

`lightsource("name", dest)`, `__nondiffuse` and `__nonspecular` read the same per-light parameter slots as before. A `.slo` compiled
before this spec runs unchanged without recompiling.

## RT4. The atmosphere starts clean

An `Atmosphere` shader starts with `L`, `Cl` and `Ol` at 0, whatever the surface's lights left. An `Interior`/`Exterior` step already
does (every global but `P`, `I`, `Ci`, `Oi`, `time` is 0).

## RT5. `illuminance` in a volume shader (extension beyond RISpec 3.2)

- The lights it runs are those of the surface the volume belongs to: the spawning surface of an `Interior`/`Exterior` step (spec 056),
  the shaded surface of an `Atmosphere` (measured, research M2).
- The cone forms read the state's `N` (ruling Q2, research M3). In an `Interior`/`Exterior` step `N` is 0, so `illuminance(P, N, PI/4)`
  selects no light and `illuminance(P, N, PI/2)` selects every light (the single-precision `PI/2` is slightly above pi/2). In an
  `Atmosphere` `N` is the surface's, and the cone forms work as in the surface. `illuminance(P)` is the recommended form in `Interior`
  and `Exterior` shaders.
- With no light on that surface the body does not run and the colour passes through.

## RT6. Categories

`illuminance(category, P, axis, angle)` runs only the lights whose category list matches (a leading `-` excludes them), under the
interpreter as under the JIT (RISpec §13.3). The other three forms are unchanged.

## RT7. Not changed

- Outside a block, `L`, `Cl` and `Ol` read 0 until the first light runs in the shading call; after a light loop (or `diffuse()`,
  `specular()`, `ambient()`) they hold the last light's values, `Ol` 1 by default. Nothing restores 0 at the loop exit (ruling Q3).
- The photon hider's own light runs (not cleared; no photon path reads `Ol`).
- `kRendererServicesVersion` (2.6.1), the `op_*` entry points, the `.rslo`/`.slo` formats.
